// sw.js - mở được khi không có mạng. Ưu tiên tải bản mới; quá 2,5 giây hoặc mất mạng thì dùng bản đã lưu.
const VERSION = 'moto-web-v2';
self.addEventListener('install', (e) => { self.skipWaiting(); e.waitUntil(caches.open(VERSION).then((c) => c.addAll(['./', 'index.html', 'css/app.css', 'js/main.js']).catch(() => { }))); });
self.addEventListener('activate', (e) => {
  e.waitUntil(caches.keys().then((ks) => Promise.all(ks.filter((k) => k !== VERSION).map((k) => caches.delete(k)))).then(() => self.clients.claim()));
});
self.addEventListener('fetch', (e) => {
  const req = e.request;
  if (req.method !== 'GET' || new URL(req.url).origin !== location.origin) return;
  e.respondWith(caches.open(VERSION).then(async (c) => {
    const hit = await c.match(req, { ignoreSearch: true });
    const net = fetch(req, { cache: 'no-cache' }).then((r) => { if (r.ok) c.put(req, r.clone()); return r; });
    if (!hit) return net;
    return Promise.race([net, new Promise((r) => setTimeout(() => r(hit), 2500))]).catch(() => hit);
  }));
});
