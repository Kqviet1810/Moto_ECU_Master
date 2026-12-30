#!/usr/bin/env node
// serve.mjs - máy chủ demo màn hình cảm ứng: chạy bản mô phỏng (sim_stream, mã giao diện THẬT của firmware) và đưa hình ảnh
// sang trang web trong tools/ui_preview/web/ qua WebSocket. Chỉ nghe trên 127.0.0.1.
//
//   1) dựng bản mô phỏng:  Windows: bash tools/ui_preview/build_sim_windows.sh   |   WSL/Linux: bash tools/ui_preview/build_sim.sh native
//   2) node tools/ui_preview/serve.mjs [cổng]          rồi mở http://127.0.0.1:8090/  (VS Code: "Simple Browser: Show")
//
// Windows: chạy sim_stream trong WSL (tên bản phân phối: biến WSL_DISTRO, mặc định Ubuntu-24.04).
// Linux/macOS: chạy thẳng; đường dẫn tệp thực thi: biến SIM_BIN (mặc định ~/.cache/ui_sim/native/sim_stream).
import { spawn } from 'node:child_process';
import crypto from 'node:crypto';
import fs from 'node:fs';
import http from 'node:http';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const here = path.dirname(fileURLToPath(import.meta.url));
const webRoot = path.join(here, 'web');
const port = +process.argv[2] || 8090;
const types = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript', '.css': 'text/css', '.svg': 'image/svg+xml', '.png': 'image/png' };
const SW = 480, SH = 320;

function startSim() {
  if (process.platform === 'win32') {
    // Ưu tiên bản dựng thẳng cho Windows (bash tools/ui_preview/build_sim_windows.sh) — không cần WSL.
    const exe = process.env.SIM_BIN || path.join(os.homedir(), '.cache/ui_sim/win/sim_stream.exe');
    if (fs.existsSync(exe)) return spawn(exe, [], { stdio: ['pipe', 'pipe', 'inherit'] });
    const distro = process.env.WSL_DISTRO || 'Ubuntu-24.04';
    return spawn('wsl.exe', ['-d', distro, '--exec', 'bash', '-lc', 'exec ~/.cache/ui_sim/native/sim_stream'], { stdio: ['pipe', 'pipe', 'inherit'] });
  }
  const bin = process.env.SIM_BIN || path.join(os.homedir(), '.cache/ui_sim/native/sim_stream');
  return spawn(bin, [], { stdio: ['pipe', 'pipe', 'inherit'] });
}

const server = http.createServer((q, r) => {
  let p = path.join(webRoot, decodeURIComponent(q.url.split('?')[0]));
  if (p !== webRoot && !p.startsWith(webRoot + path.sep)) { r.writeHead(403); return r.end(); }
  if (!path.extname(p)) p = path.join(p, 'index.html');
  fs.readFile(p, (e, d) => {
    if (e) { r.writeHead(404); return r.end('404'); }
    r.writeHead(200, { 'content-type': types[path.extname(p)] || 'application/octet-stream', 'cache-control': 'no-store' });
    r.end(d);
  });
});

function wsSend(sock, data) {
  const n = data.length;
  let head;
  if (n < 126) head = Buffer.from([0x82, n]);
  else if (n < 65536) head = Buffer.from([0x82, 126, n >> 8, n & 255]);
  else { head = Buffer.alloc(10); head[0] = 0x82; head[1] = 127; head.writeUInt32BE(n, 6); }
  if (!sock.destroyed) sock.write(Buffer.concat([head, data]));
}

// Lệnh hợp lệ từ trang → mô phỏng (kích thước cố định theo loại)
const CMD_LEN = { D: 5, U: 1, O: 7, F: 2, R: 1, B: 2 };

server.on('upgrade', (req, sock) => {
  if (req.url !== '/ws' || !req.headers['sec-websocket-key']) { sock.destroy(); return; }
  const accept = crypto.createHash('sha1').update(req.headers['sec-websocket-key'] + '258EAFA5-E914-47DA-95CA-C5AB0DC85B11').digest('base64');
  sock.write('HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ' + accept + '\r\n\r\n');
  const sim = startSim();
  let alive = true;
  const stop = () => { if (alive) { alive = false; try { sim.stdin.write(Buffer.from('Q')); } catch { } sim.kill(); sock.destroy(); } };
  sock.on('close', stop); sock.on('error', stop);
  sim.on('error', (e) => { console.error('không chạy được sim_stream:', e.message); stop(); });
  sim.on('exit', () => { if (alive) { alive = false; sock.destroy(); } });
  sim.stdin.on('error', () => { });

  // sim → trang: tách luồng thành từng thông điệp 'F' (khung hình) / 'S' (trạng thái)
  let buf = Buffer.alloc(0);
  sim.stdout.on('data', (d) => {
    buf = Buffer.concat([buf, d]);
    for (;;) {
      if (!buf.length) break;
      let len = 0;
      if (buf[0] === 0x53) len = 8;                                   // 'S'
      else if (buf[0] === 0x46) {                                     // 'F'
        if (buf.length < 3) break;
        const n = buf.readUInt16LE(1);
        let at = 3;
        for (let i = 0; i < n; i++) {
          if (buf.length < at + 8) { at = -1; break; }
          at += 8 + buf.readUInt16LE(at + 4) * buf.readUInt16LE(at + 6) * 3;
        }
        if (at < 0 || buf.length < at) break;
        len = at;
      } else { buf = Buffer.alloc(0); break; }                        // lệch khung: bỏ
      if (buf.length < len) break;
      wsSend(sock, buf.subarray(0, len));
      buf = buf.subarray(len);
    }
  });

  // trang → sim: giải mã khung WebSocket (có mặt nạ), chỉ chuyển lệnh hợp lệ
  let ib = Buffer.alloc(0);
  sock.on('data', (d) => {
    ib = Buffer.concat([ib, d]);
    while (ib.length >= 6) {
      let len = ib[1] & 127, at = 2;
      if (len === 126) { len = ib.readUInt16BE(2); at = 4; } else if (len === 127) { stop(); return; }
      if (ib.length < at + 4 + len) break;
      const mask = ib.subarray(at, at + 4), body = Buffer.from(ib.subarray(at + 4, at + 4 + len));
      for (let i = 0; i < body.length; i++) body[i] ^= mask[i & 3];
      const op = ib[0] & 15;
      ib = ib.subarray(at + 4 + len);
      if (op === 8) { stop(); return; }
      if (op === 9) { sock.write(Buffer.from([0x8a, 0])); continue; }   // ping → pong
      if (op === 2 && body.length && CMD_LEN[String.fromCharCode(body[0])] === body.length) {
        try { sim.stdin.write(body); } catch { }
      }
    }
  });
});

server.listen(port, '127.0.0.1', () => console.log(`http://127.0.0.1:${port}/   (Ctrl+C để dừng)`));
