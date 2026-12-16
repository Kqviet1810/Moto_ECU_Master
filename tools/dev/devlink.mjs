#!/usr/bin/env node
// devlink.mjs - nạp firmware, đọc và gõ console của ESP32 qua WiFi (DevLink, xem docs/13_devlink.md).
// Chỉ cần Node 18+, không cài thêm gì. Mã bí mật lưu ở ~/.motoecu-dev.json (ngoài repo).
//
//   node tools/dev/devlink.mjs config --host motoecu-1a2b.local --token <32 ký tự hex lấy bằng lệnh :dev>
//   node tools/dev/devlink.mjs info
//   node tools/dev/devlink.mjs log [--new] [--seconds 10]
//   node tools/dev/devlink.mjs run ":info"  [--until "[XONG]"] [--seconds 5]
//   node tools/dev/devlink.mjs send "d"
//   node tools/dev/devlink.mjs flash <firmware.bin> [--force] [--no-reboot]
//   node tools/dev/devlink.mjs flash --env esp32s3 [--build]        (tự tìm firmware.bin; Windows: build trong WSL)
//   node tools/dev/devlink.mjs reboot
import { execFileSync } from 'node:child_process';
import crypto from 'node:crypto';
import fs from 'node:fs';
import net from 'node:net';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

export const M = {
  HELLO: 0x01, AUTH: 0x02, AUTH_OK: 0x03, ERR: 0x04, INFO_REQ: 0x10, INFO: 0x11, INPUT: 0x20, LOG_SUB: 0x21, LOG: 0x22,
  FLASH_BEGIN: 0x30, FLASH_DATA: 0x31, FLASH_END: 0x32, ACK: 0x33, FLASH_OK: 0x34, REBOOT: 0x40,
};
const CHUNK = 4096;
const WINDOW = 131072;
export const MARKER = 'MOTO-DEVLINK-CAPABLE';

const u32 = (v) => { const b = Buffer.alloc(4); b.writeUInt32LE(v >>> 0); return b; };
const hmac = (token, ...parts) => {
  const h = crypto.createHmac('sha256', Buffer.from(token, 'ascii'));
  for (const p of parts) h.update(p);
  return h.digest();
};

export class DevLink {
  constructor({ host, port = 3333, token }) {
    Object.assign(this, { host, port, token });
    this.buf = Buffer.alloc(0);
    this.queue = [];
    this.waiters = [];
    this.onLog = null;
    this.closed = null;
  }

  _fail(why) {
    if (this.closed) return;
    this.closed = why;
    for (const w of this.waiters.splice(0)) w.reject(new Error(why));
  }

  _data(d) {
    this.buf = Buffer.concat([this.buf, d]);
    while (this.buf.length >= 5) {
      const len = this.buf.readUInt32LE(1);
      if (len > 1 << 20) { this._fail('Dữ liệu trả về không đúng định dạng'); this.sock.destroy(); return; }
      if (this.buf.length < 5 + len) break;
      const frame = { type: this.buf[0], data: this.buf.subarray(5, 5 + len) };
      this.buf = this.buf.subarray(5 + len);
      if (frame.type === M.LOG) { this.onLog?.(frame.data); continue; }
      const w = this.waiters.shift();
      if (w) w.resolve(frame); else this.queue.push(frame);
    }
  }

  next(ms = 15000) {
    if (this.queue.length) return Promise.resolve(this.queue.shift());
    if (this.closed) return Promise.reject(new Error(this.closed));
    return new Promise((resolve, reject) => {
      const w = { resolve: (v) => { clearTimeout(t); resolve(v); }, reject: (e) => { clearTimeout(t); reject(e); } };
      const t = setTimeout(() => { this.waiters.splice(this.waiters.indexOf(w), 1); reject(new Error('Thiết bị không trả lời')); }, ms);
      this.waiters.push(w);
    });
  }

  async expect(type, ms) {
    const f = await this.next(ms);
    if (f.type === M.ERR) throw new Error('Thiết bị báo lỗi: ' + f.data.toString('utf8'));
    if (f.type !== type) throw new Error(`Thiết bị trả loại gói lạ ${f.type} (chờ ${type})`);
    return f.data;
  }

  send(type, data = Buffer.alloc(0)) {
    if (this.closed) throw new Error(this.closed);
    return this.sock.write(Buffer.concat([Buffer.from([type]), u32(data.length), data]));
  }

  async connect(timeout = 6000) {
    await new Promise((resolve, reject) => {
      const sock = net.connect({ host: this.host, port: this.port });
      const t = setTimeout(() => { sock.destroy(); reject(new Error(`Không nối được ${this.host}:${this.port} (hết giờ)`)); }, timeout);
      sock.once('connect', () => { clearTimeout(t); resolve(); });
      sock.once('error', (e) => { clearTimeout(t); reject(new Error(`Không nối được ${this.host}:${this.port}: ${e.code || e.message}`)); });
      sock.on('data', (d) => this._data(d));
      sock.on('close', () => this._fail('Thiết bị đã đóng kết nối'));
      sock.on('error', () => { });
      this.sock = sock;
    });
    this.sock.setNoDelay(true);
    const hello = await this.expect(M.HELLO);
    if (hello.length !== 17 || hello[16] !== 1) throw new Error('Phiên bản DevLink không khớp');
    this.nonce = Buffer.from(hello.subarray(0, 16));
    this.cnonce = crypto.randomBytes(16);
    this.send(M.AUTH, Buffer.concat([this.cnonce, hmac(this.token, 'devlink-auth', this.nonce, this.cnonce)]));
    const ok = await this.expect(M.AUTH_OK);
    const want = hmac(this.token, 'devlink-ok', this.cnonce, this.nonce);
    if (ok.length !== 32 || !crypto.timingSafeEqual(ok, want)) throw new Error('Thiết bị không chứng minh được mã bí mật');
    return this;
  }

  async info() {
    this.send(M.INFO_REQ);
    return JSON.parse((await this.expect(M.INFO)).toString('utf8'));
  }

  input(text) { this.send(M.INPUT, Buffer.from(text, 'utf8')); }

  // Đăng ký nhận console; trả sau khi phần log cũ đã chảy hết (im 250 ms).
  async subscribe(handler, { skipOld = false } = {}) {
    let last = Date.now();
    this.onLog = (d) => { last = Date.now(); if (!skipOld) handler(d); };
    this.send(M.LOG_SUB);
    const t0 = Date.now();
    while (Date.now() - last < 250 && Date.now() - t0 < 3000 && !this.closed) await sleep(50);
    this.onLog = handler;
  }

  async flash(image, progress = () => { }) {
    const sha = crypto.createHash('sha256').update(image).digest();
    const head = Buffer.concat([u32(image.length), sha]);
    this.send(M.FLASH_BEGIN, Buffer.concat([head, hmac(this.token, 'devlink-fw', this.nonce, this.cnonce, head)]));
    await this.expect(M.ACK, 30000);
    let sent = 0, acked = 0;
    while (acked < image.length) {
      while (sent < image.length && sent - acked < WINDOW) {
        const c = image.subarray(sent, sent + CHUNK);
        if (!this.send(M.FLASH_DATA, c)) await new Promise((r) => this.sock.once('drain', r));
        sent += c.length;
      }
      acked = (await this.expect(M.ACK, 30000)).readUInt32LE(0);
      progress(acked, image.length);
    }
    this.send(M.FLASH_END);
    await this.expect(M.FLASH_OK, 30000);
  }

  reboot() { this.send(M.REBOOT); }
  close() { this.sock?.end(); }
}

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const CONFIG = process.env.MOTOECU_DEV_CONFIG || path.join(os.homedir(), '.motoecu-dev.json');

function loadConfig() {
  let c = {};
  try { c = JSON.parse(fs.readFileSync(CONFIG, 'utf8')); } catch { /* chưa cấu hình */ }
  if (process.env.MOTOECU_HOST) c.host = process.env.MOTOECU_HOST;
  if (process.env.MOTOECU_PORT) c.port = +process.env.MOTOECU_PORT;
  if (process.env.MOTOECU_TOKEN) c.token = process.env.MOTOECU_TOKEN;
  return c;
}

function parseArgs(argv) {
  const pos = [], opt = {};
  for (let i = 0; i < argv.length; i++) {
    const a = argv[i];
    if (!a.startsWith('--')) { pos.push(a); continue; }
    const k = a.slice(2);
    if (['new', 'force', 'no-reboot', 'build'].includes(k)) opt[k] = true;
    else opt[k] = argv[++i];
  }
  return { cmd: pos.shift(), pos, opt };
}

async function open() {
  const c = loadConfig();
  if (!c.host || !c.token) throw new Error('Chưa cấu hình. Chạy: devlink.mjs config --host <tên.local hoặc IP> --token <mã từ lệnh :dev>');
  return new DevLink(c).connect();
}

// Đọc bản firmware và chặn những tệp sẽ làm mất đường không dây hoặc không phải ảnh ứng dụng.
export function checkImage(image, force = false) {
  if (image.length < 1024 || image[0] !== 0xE9) throw new Error('Không phải ảnh ứng dụng ESP32 (byte đầu phải là 0xE9). Dùng firmware.bin, không dùng ảnh gộp.');
  if (image.length > 0x8000 && image.subarray(0x8000, 0x8002).equals(Buffer.from([0xAA, 0x50]))) throw new Error('Đây là ảnh gộp (có bảng phân vùng). Dùng firmware.bin.');
  if (!force && !image.includes(MARKER)) throw new Error('Bản này không có DevLink: nạp xong sẽ mất kết nối không dây. Thêm --force nếu cố ý.');
}

// firmware.bin của một env. Windows build trong WSL (Smart App Control) theo cùng thư mục như tools/board/flash.sh.
function firmwarePath(env, build) {
  if (!/^[a-z0-9_-]+$/i.test(env)) throw new Error('Tên env không hợp lệ');
  const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
  const out = '"${PLATFORMIO_BUILD_DIR:-$HOME/.cache/pio-build/moto}"';
  const script = (dir) => `cd '${dir}' && export PLATFORMIO_BUILD_DIR=${out} && $HOME/.platformio/penv/bin/pio run -e ${env}`;
  const win = process.platform === 'win32';
  const sh = (cmd, stdio) => win
    ? execFileSync('wsl', ['-d', process.env.WSL_DISTRO || 'Ubuntu-24.04', '--exec', 'bash', '-lc', cmd], { stdio })
    : execFileSync('bash', ['-lc', cmd], { stdio });
  if (build) sh(script(win ? root.replace(/\\/g, '/').replace(/^([A-Za-z]):/, (_, d) => '/mnt/' + d.toLowerCase()) : root), 'inherit');
  const file = `${out.slice(0, -1)}/${env}/firmware.bin"`;
  return sh(win ? `wslpath -w ${file}` : `echo ${file}`, ['ignore', 'pipe', 'inherit']).toString().trim();
}

async function main(argv) {
  const { cmd, pos, opt } = parseArgs(argv);
  if (cmd === 'config') {
    const c = loadConfig();
    if (opt.host) c.host = opt.host;
    if (opt.port) c.port = +opt.port;
    if (opt.token) c.token = opt.token.trim().toLowerCase();
    if (c.token && !/^[0-9a-f]{32}$/.test(c.token)) throw new Error('Mã phải là 32 ký tự hex (in ra bằng lệnh :dev trên Serial)');
    fs.writeFileSync(CONFIG, JSON.stringify(c, null, 2) + '\n', { mode: 0o600 });
    console.log(`Đã lưu vào ${CONFIG}: host=${c.host || '(chưa có)'}, mã ${c.token ? 'đã có' : 'chưa có'}`);
    return;
  }
  if (cmd === 'info') {
    const d = await open();
    console.log(JSON.stringify(await d.info(), null, 2));
    d.close();
    return;
  }
  if (cmd === 'log') {
    const d = await open();
    await d.subscribe((b) => process.stdout.write(b), { skipOld: !!opt.new });
    if (opt.seconds) { await sleep(+opt.seconds * 1000); d.close(); return; }
    while (!d.closed) await sleep(200);
    console.error('\n' + d.closed);
    return;
  }
  if (cmd === 'send' || cmd === 'run') {
    const text = pos.join(' ');
    if (!text) throw new Error('Thiếu nội dung cần gõ');
    const d = await open();
    const until = opt.until;
    let out = '', done = false, last = Date.now();
    await d.subscribe((b) => {
      process.stdout.write(b);
      last = Date.now();
      out += b.toString('utf8');
      if (until && out.includes(until)) done = true;
    }, { skipOld: true });
    d.input(text + '\n');
    const limit = (opt.seconds ? +opt.seconds : cmd === 'send' ? 1 : until ? 60 : 5) * 1000;
    const t0 = Date.now();
    // Không có --until: dừng khi console im 1,5 s sau khi đã có chữ trả về.
    while (!done && !d.closed && Date.now() - t0 < limit && !(cmd === 'run' && !until && out && Date.now() - last > 1500)) await sleep(50);
    d.close();
    if (until && !done) throw new Error(`Không thấy "${until}" trong thời gian chờ`);
    return;
  }
  if (cmd === 'flash') {
    const file = pos[0] || (opt.env && firmwarePath(opt.env, !!opt.build));
    if (!file) throw new Error('Thiếu đường dẫn firmware.bin (hoặc --env <tên>)');
    const image = fs.readFileSync(file);
    checkImage(image, !!opt.force);
    const d = await open();
    const before = await d.info();
    console.log(`Thiết bị ${before.name} (${before.fw}, khe ${before.partition}). Nạp ${(image.length / 1024).toFixed(0)} KB...`);
    const t0 = Date.now();
    let shown = -1;
    await d.flash(image, (n, all) => {
      const p = Math.floor(n * 10 / all);
      if (p !== shown) { shown = p; process.stdout.write(`  ${p * 10}%\n`); }
    });
    const s = (Date.now() - t0) / 1000;
    console.log(`Đã ghi và kiểm SHA-256 xong trong ${s.toFixed(1)} s (${(image.length / 1024 / s).toFixed(0)} KB/s).`);
    if (opt['no-reboot']) { d.close(); return; }
    d.reboot();
    await sleep(2000);
    for (let i = 0; i < 40; i++) {
      try {
        const n = await open();
        const after = await n.info();
        n.close();
        if (after.partition === before.partition && before.slot_bytes) throw new Error('rollback');
        console.log(`Đã khởi động lại: ${after.name} ${after.fw}, khe ${after.partition}, build ${after.built}.`);
        return;
      } catch (e) {
        if (e.message === 'rollback') throw new Error('Thiết bị đã quay về bản cũ (bản mới khởi động lỗi).');
        await sleep(1500);
      }
    }
    throw new Error('Không thấy thiết bị trở lại sau 60 s. Kiểm tra bằng cáp USB.');
  }
  if (cmd === 'reboot') {
    const d = await open();
    d.reboot();
    await sleep(200);
    d.close();
    console.log('Đã gửi lệnh khởi động lại.');
    return;
  }
  console.log('Lệnh: config | info | log | run | send | flash | reboot   (xem docs/13_devlink.md)');
  process.exitCode = 2;
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  main(process.argv.slice(2)).catch((e) => { console.error('Lỗi: ' + e.message); process.exitCode = 1; });
}
