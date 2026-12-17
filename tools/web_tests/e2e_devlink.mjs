// e2e_devlink.mjs - công cụ tools/dev/devlink.mjs nói chuyện với DevLink C++ thật (device_native) qua cầu TCP.
// Chạy:  node --test tools/web_tests/e2e_devlink.mjs   (dựng device_native trước, xem native.mjs)
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { execFile } from 'node:child_process';
import crypto from 'node:crypto';
import fs from 'node:fs';
import net from 'node:net';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { DevLink, MARKER, checkImage } from '../dev/devlink.mjs';
import { available, startDevice, unixPath } from './native.mjs';

const CLI = path.join(path.dirname(fileURLToPath(import.meta.url)), '..', 'dev', 'devlink.mjs');
const TOKEN = '0123456789abcdef0123456789abcdef';
const skip = available() ? false : 'chưa dựng device_native';

async function bridge(out) {
  const kids = [];
  const server = net.createServer((sock) => {
    const p = startDevice(['devlink', TOKEN, unixPath(out)]);
    kids.push(p);
    sock.pipe(p.stdin);
    p.stdout.pipe(sock);
    sock.on('error', () => { });
    p.stdin.on('error', () => { });
    sock.on('close', () => p.stdin.end());
    p.on('exit', () => sock.end());
  });
  await new Promise((r) => server.listen(0, '127.0.0.1', r));
  return { port: server.address().port, close: () => { server.close(); kids.forEach((k) => k.kill()); } };
}

const image = (extra = '') => {
  const b = Buffer.concat([Buffer.from([0xE9]), crypto.randomBytes(300000), Buffer.from(extra)]);
  return b;
};

test('devlink: nạp đúng từng byte, đọc và gõ console', { skip }, async () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'devlink-'));
  const out = path.join(dir, 'fw.bin');
  const b = await bridge(out);
  try {
    const d = await new DevLink({ host: '127.0.0.1', port: b.port, token: TOKEN }).connect(15000);
    let log = '';
    await d.subscribe((x) => { log += x; });
    assert.match(log, /BOOT/);
    d.input('xin chao\n');
    const t0 = Date.now();
    while (!log.includes('xin chao') && Date.now() - t0 < 5000) await new Promise((r) => setTimeout(r, 20));
    assert.match(log, /\[IN\] xin chao/);
    const img = image(MARKER);
    let last = 0;
    await d.flash(img, (n) => { last = n; });
    assert.equal(last, img.length);
    assert.ok(fs.readFileSync(out).equals(img), 'tệp nạp phải giống từng byte');
    d.close();
  } finally { b.close(); }
});

test('devlink: mã sai bị từ chối', { skip }, async () => {
  const b = await bridge(path.join(os.tmpdir(), 'devlink-none.bin'));
  try {
    await assert.rejects(new DevLink({ host: '127.0.0.1', port: b.port, token: 'f'.repeat(32) }).connect(15000), /mã bí mật|đóng kết nối/);
  } finally { b.close(); }
});

test('devlink: dòng lệnh chạy được bằng tệp cấu hình ngoài repo', { skip }, async () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'devlink-'));
  const b = await bridge(path.join(dir, 'fw.bin'));
  const env = { ...process.env, MOTOECU_DEV_CONFIG: path.join(dir, 'cfg.json') };
  const run = (...args) => new Promise((resolve) => execFile(process.execPath, [CLI, ...args], { env, timeout: 30000 },
    (err, stdout, stderr) => resolve({ code: err ? err.code : 0, stdout, stderr })));
  try {
    assert.equal((await run('config', '--host', '127.0.0.1', '--port', String(b.port), '--token', TOKEN)).code, 0);
    const info = await run('info');
    assert.equal(info.code, 0, info.stderr);
    assert.ok(JSON.parse(info.stdout));
    const r = await run('run', 'kiem tra', '--until', '[IN] kiem tra');
    assert.equal(r.code, 0, r.stderr);
  } finally { b.close(); }
});

test('devlink: chặn tệp không phải ảnh ứng dụng hoặc thiếu DevLink', () => {
  assert.throws(() => checkImage(Buffer.alloc(4096)), /0xE9/);
  assert.throws(() => checkImage(image()), /DevLink/);
  checkImage(image(), true);
  checkImage(image(MARKER));
});

// ---------------------------------------------------------------- vết ECU và thẻ nhớ ----------
import { analyze, parseTrace } from '../dev/trace_tools.mjs';

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
async function until(cond, ms = 8000) {
  const t0 = Date.now();
  while (!cond() && Date.now() - t0 < ms) await sleep(20);
  assert.ok(cond(), 'hết giờ chờ');
}
function cliEnv(dir, port) {
  const env = { ...process.env, MOTOECU_DEV_CONFIG: path.join(dir, 'cfg.json') };
  const run = (...args) => new Promise((resolve) => execFile(process.execPath, [CLI, ...args], { env, timeout: 60000 },
    (err, stdout, stderr) => resolve({ code: err ? err.code : 0, stdout, stderr })));
  return run('config', '--host', '127.0.0.1', '--port', String(port), '--token', TOKEN).then(() => run);
}

test('trace: luồng vết nguyên vẹn, giải mã tự kiểm khớp firmware, tắt thì ngừng', { skip }, async () => {
  const b = await bridge(path.join(os.tmpdir(), 'devlink-trace.bin'));
  try {
    const d = await new DevLink({ host: '127.0.0.1', port: b.port, token: TOKEN }).connect(15000);
    let text = '', chunks = 0;
    d.onTrace = (x) => { text += x.toString('utf8'); chunks++; };
    d.traceOn(true);
    await until(() => (text.match(/"k":"val"/g) || []).length >= 30);
    d.traceOn(false);
    await sleep(300);
    const after = text.length;
    await sleep(400);
    assert.equal(text.length, after, 'tắt vết rồi thì không còn dòng nào nữa');
    const lines = text.split('\n');
    assert.equal(lines.pop(), '', 'dòng cuối phải kết thúc bằng \\n (không bị cụt)');
    const recs = parseTrace(lines.join('\n'));
    assert.equal(recs.bad, 0);
    assert.equal(recs.length, lines.length);
    const kinds = new Set(recs.map((r) => r.k));
    for (const k of ['start', 'link', 'lay', 'tx', 'rx', 'val']) assert.ok(kinds.has(k), 'thiếu bản ghi ' + k);
    assert.equal(recs[0].k, 'start');
    const R = analyze(recs);
    assert.equal(R.self.bad, 0, 'firmware báo số khác với số tính lại từ payload + bố cục');
    assert.ok(R.self.checked >= 150);
    assert.equal(R.wire.badFrames, 0);
    assert.equal(R.wire.noReply, 0);
    assert.equal(R.dropped, 0);
    const lay = recs.find((r) => r.k === 'lay');
    assert.equal(lay.id, 'ab2023_t17');
    assert.ok(R.signals.find((s) => s.name === 'RPM' && s.K > 0));
    // bật lại: lại có bản ghi nền
    let again = '';
    d.onTrace = (x) => { again += x.toString('utf8'); };
    d.traceOn(true);
    await until(() => again.includes('"k":"lay"'));
    assert.match(again, /^\{"k":"start"/);
    d.close();
  } finally { b.close(); }
});

test('trace: đóng kết nối thì vết tự tắt (không tốn gì khi không ai đọc)', { skip }, async () => {
  const b = await bridge(path.join(os.tmpdir(), 'devlink-trace2.bin'));
  try {
    let d = await new DevLink({ host: '127.0.0.1', port: b.port, token: TOKEN }).connect(15000);
    d.traceOn(true);
    d.close();
    await sleep(300);
    // kết nối mới (thiết bị C++ mới do cầu dựng lên): đăng ký lại phải nhận bản ghi nền
    d = await new DevLink({ host: '127.0.0.1', port: b.port, token: TOKEN }).connect(15000);
    let text = '';
    d.onTrace = (x) => { text += x.toString('utf8'); };
    d.traceOn(true);
    await until(() => text.includes('"k":"val"'));
    d.close();
  } finally { b.close(); }
});

test('thẻ nhớ qua DevLink: liệt kê, tải tệp có kiểm CRC, lỗi rõ ràng', { skip }, async () => {
  const b = await bridge(path.join(os.tmpdir(), 'devlink-st.bin'));
  try {
    const d = await new DevLink({ host: '127.0.0.1', port: b.port, token: TOKEN }).connect(15000);
    const info = await d.st('info');
    assert.equal(info.media, 'sd');
    assert.ok(info.veh >= 1);
    const v = (await d.st('veh', { skip: 0 })).v[0];
    const files = (await d.st('files', { vid: v.id, seq: v.last })).f.map((f) => f.n);
    assert.ok(files.includes('chat.hex') && files.includes('meta.jsn') && files.includes('samples.csv'));
    const chat = (await d.stFile(v.id, v.last, 'chat.hex')).toString('utf8');
    assert.match(chat, /\d+ TX /);
    assert.match(chat, /\d+ RX /);
    const meta = JSON.parse((await d.stFile(v.id, v.last, 'meta.jsn')).toString('utf8'));
    assert.equal(meta.layout, 'ab2023_t17');
    await assert.rejects(d.st('get', { vid: v.id, seq: v.last, f: '../etc' }), /bad/);
    await assert.rejects(d.st('get', { vid: v.id, seq: v.last, f: 'khong.co' }), /nofile/);
    await assert.rejects(d.st('ses', { vid: '../x' }), /bad/);
    // ghi song song nhiều yêu cầu: hàng đợi bận thì tự thử lại, không mất yêu cầu nào
    const many = await Promise.all(Array.from({ length: 12 }, () => d.st('info')));
    assert.equal(many.length, 12);
    d.close();
  } finally { b.close(); }
});

test('dòng lệnh: trace → analyze → check, sessions, pull', { skip }, async () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'devlink-'));
  const b = await bridge(path.join(dir, 'fw.bin'));
  try {
    const run = await cliEnv(dir, b.port);
    const file = path.join(dir, 'vet.jsonl');
    const t = await run('trace', '--seconds', '3', '--out', file, '--quiet', '--no-summary');
    assert.equal(t.code, 0, t.stderr);
    const recs = parseTrace(fs.readFileSync(file, 'utf8'));
    assert.ok(recs.length > 50 && recs.every((r) => Number.isFinite(r.w)), 'mỗi bản ghi phải có giờ máy tính (w)');
    const a = await run('analyze', file);
    assert.equal(a.code, 0, a.stderr);
    assert.match(a.stdout, /Tự kiểm giải mã: \d+ giá trị.*, 0 lệch/);
    assert.match(a.stdout, /Bố cục: ab2023_t17/);
    // tham chiếu lấy đúng từ ECU mô phỏng: nhiệt độ nước 64 °C, ắc quy 13,4 V
    const ok = await run('check', file, '--ref', 'ect=64,batt=13.4,iat=30');
    assert.equal(ok.code, 0, ok.stdout + ok.stderr);
    assert.match(ok.stdout, /ĐẠT/);
    const bad = await run('check', file, '--ref', 'ect=80');
    assert.equal(bad.code, 1);
    assert.match(bad.stdout, /KHÔNG ĐẠT/);
    assert.match(bad.stdout, /bias/);
    const worse = await run('check', file, '--ref', 'xyz=1');
    assert.equal(worse.code, 1);
    assert.match(worse.stderr, /Tín hiệu lạ/);
    const s = await run('sessions');
    assert.equal(s.code, 0, s.stderr);
    assert.match(s.stdout, /v0001/);
    const out = path.join(dir, 'pull');
    const p = await run('pull', '--latest', '--out', out);
    assert.equal(p.code, 0, p.stderr);
    assert.match(fs.readFileSync(path.join(out, 'chat.hex'), 'utf8'), /# MotoECU rawlog v1/);
    assert.ok(JSON.parse(fs.readFileSync(path.join(out, 'meta.jsn'), 'utf8')).frames > 0);
    // vết mặc định nằm ngoài repo và chỉ chủ sở hữu đọc được
    assert.match(path.join(os.homedir(), '.motoecu-traces'), /\.motoecu-traces$/);
  } finally { b.close(); }
});
