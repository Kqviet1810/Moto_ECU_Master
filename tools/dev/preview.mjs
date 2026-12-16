#!/usr/bin/env node
// preview.mjs - máy chủ xem trước trang web (chỉ nghe trên máy này), tự tải lại trang khi tệp trong web/ đổi.
//   node tools/dev/preview.mjs [cổng]      rồi mở http://127.0.0.1:8080/?demo (VS Code: "Simple Browser: Show")
// Mở bằng 127.0.0.1 (không dùng 'localhost') để trang không đăng ký service worker khi đang sửa.
import fs from 'node:fs';
import http from 'node:http';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..', 'web');
const port = +process.argv[2] || 8080;
const types = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript', '.css': 'text/css', '.json': 'application/json', '.svg': 'image/svg+xml', '.png': 'image/png', '.webmanifest': 'application/manifest+json' };
const clients = new Set();
let timer = null;
fs.watch(root, { recursive: true }, () => { clearTimeout(timer); timer = setTimeout(() => clients.forEach((r) => r.write('data: reload\n\n')), 400); });
const RELOAD = '<script>new EventSource("/__reload").onmessage = () => location.reload();</script>';

http.createServer((q, r) => {
  const url = q.url.split('?')[0];
  if (url === '/__reload') {
    r.writeHead(200, { 'content-type': 'text/event-stream', 'cache-control': 'no-store' });
    r.write(':ok\n\n');
    clients.add(r);
    q.on('close', () => clients.delete(r));
    return;
  }
  let p = path.join(root, decodeURIComponent(url));
  if (p !== root && !p.startsWith(root + path.sep)) { r.writeHead(403); return r.end(); }
  if (!path.extname(p)) p = path.join(p, 'index.html');
  fs.readFile(p, (e, d) => {
    if (e) { r.writeHead(404); return r.end('404'); }
    if (p.endsWith('index.html')) d = d.toString().replace('</body>', RELOAD + '</body>');
    r.writeHead(200, { 'content-type': types[path.extname(p)] || 'application/octet-stream', 'cache-control': 'no-store' });
    r.end(d);
  });
}).listen(port, '127.0.0.1', () => console.log(`http://127.0.0.1:${port}/?demo`));
