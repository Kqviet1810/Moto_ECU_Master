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
