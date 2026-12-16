#!/usr/bin/env node
// fakedev.mjs - "thiết bị giả" để thử trang-do-thiết-bị-phát khi không có board: phát web/ (kèm dấu moto-device)
// và WebSocket /ws nối vào mã C++ của firmware chạy trên PC.
// Dựng trước (trong Linux/WSL):  make -C tools/pc_tests build/device_native
//   node tools/dev/fakedev.mjs [cổng] [--trusted]      mã ghép nối của thiết bị giả: TEST2345
//   --trusted = như vào bằng WiFi do thiết bị phát (không cần mã); bỏ đi = như vào qua WiFi nhà.
import crypto from 'node:crypto';
import fs from 'node:fs';
import http from 'node:http';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { available, startDevice } from '../web_tests/native.mjs';

const web = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..', 'web');
const port = +process.argv[2] || 8099;
const trusted = process.argv.includes('--trusted');
const types = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript', '.css': 'text/css', '.json': 'application/json', '.svg': 'image/svg+xml', '.png': 'image/png', '.webmanifest': 'application/manifest+json' };
if (!available()) { console.error('Chưa có device_native: chạy  make -C tools/pc_tests build/device_native  (trong WSL)'); process.exit(1); }

const server = http.createServer((q, r) => {
  let p = path.join(web, decodeURIComponent(q.url.split('?')[0]));
  if (p !== web && !p.startsWith(web + path.sep)) { r.writeHead(403); return r.end(); }
  if (!path.extname(p)) p = path.join(p, 'index.html');
  fs.readFile(p, (e, d) => {
    if (e) { r.writeHead(404); return r.end(); }
    if (p.endsWith('index.html')) d = d.toString().replace('<meta charset="utf-8">', '<meta charset="utf-8">\n<meta name="moto-device" content="1">');
    r.writeHead(200, { 'content-type': types[path.extname(p)] || 'application/octet-stream', 'cache-control': 'no-store' });
    r.end(d);
  });
});

function wsFrame(data) {
  const n = data.length;
  const head = n < 126 ? Buffer.from([0x82, n]) : Buffer.from([0x82, 126, n >> 8, n & 255]);
  return Buffer.concat([head, data]);
}

server.on('upgrade', (req, sock) => {
  const accept = crypto.createHash('sha1').update(req.headers['sec-websocket-key'] + '258EAFA5-E914-47DA-95CA-C5AB0DC85B11').digest('base64');
  sock.write('HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ' + accept + '\r\n\r\n');
  const dev = startDevice(trusted ? ['link', '--trusted'] : ['link']);
  dev.stdout.on('data', (d) => { for (let i = 0; i < d.length; i += 60000) sock.write(wsFrame(d.subarray(i, i + 60000))); });
  let buf = Buffer.alloc(0);
  sock.on('data', (d) => {
    buf = Buffer.concat([buf, d]);
    while (buf.length >= 6) {
      let len = buf[1] & 127, at = 2;
      if (len === 126) { len = buf.readUInt16BE(2); at = 4; }
      if (buf.length < at + 4 + len) break;
      const mask = buf.subarray(at, at + 4), body = Buffer.from(buf.subarray(at + 4, at + 4 + len));
      for (let i = 0; i < body.length; i++) body[i] ^= mask[i & 3];
      if ((buf[0] & 15) === 8) { sock.end(); dev.kill(); return; }
      dev.stdin.write(body);
      buf = buf.subarray(at + 4 + len);
    }
  });
  const stop = () => dev.kill();
  sock.on('close', stop);
  sock.on('error', stop);
  dev.stdin.on('error', () => { });
});

server.listen(port, '127.0.0.1', () => console.log(`http://127.0.0.1:${port}/   (${trusted ? 'tin cậy' : 'cần mã TEST2345'})`));
