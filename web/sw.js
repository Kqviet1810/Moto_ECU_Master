// sw.js - mở được khi không có mạng. Ưu tiên tải bản mới; quá 2,5 giây hoặc mất mạng thì dùng bản đã lưu.
const VERSION = 'moto-web-v7';
const FILES = [
  './',
  'index.html',
  'manifest.webmanifest',
  'css/app.css',
  'js/core/alarm.js',
  'js/core/emitter.js',
  'js/core/latency.js',
  'js/core/layout.js',
  'js/core/library.js',
  'js/core/metrics.js',
  'js/core/pairing.js',
  'js/core/protocol.js',
  'js/core/qr.js',
  'js/core/report.js',
  'js/core/session.js',
  'js/core/zip.js',
  'js/main.js',
  'js/store/idb.js',
  'js/store/sessions.js',
  'js/store/store.js',
  'js/store/vehicles.js',
  'js/transports/base.js',
  'js/transports/index.js',
  'js/transports/midi.js',
  'js/transports/replay.js',
  'js/transports/sim.js',
  'js/transports/sim_store.js',
  'js/transports/webbluetooth.js',
  'js/transports/webserial.js',
  'js/transports/websocket.js',
  'js/transports/webusb.js',
  'js/ui/big.js',
  'js/ui/chart.js',
  'js/ui/chartdraw.js',
  'js/ui/connect.js',
  'js/ui/device.js',
  'js/ui/dom.js',
  'js/ui/dtc.js',
  'js/ui/ecu.js',
  'js/ui/history.js',
  'js/ui/install.js',
  'js/ui/kb.js',
  'js/ui/lag.js',
  'js/ui/library.js',
  'js/ui/live.js',
  'js/ui/log.js',
  'js/ui/pair.js',
  'js/ui/qrview.js',
  'js/ui/report.js',
  'js/ui/scan.js',
  'js/ui/settings.js',
  'js/ui/sheet.js',
  'js/ui/storage.js',
  'js/ui/sound.js',
  'js/ui/vehicle.js',
  'knowledge/dtc.json',
  'knowledge/metrics.json',
  'knowledge/vehicles.json',
  'icons/apple-touch-icon.png',
  'icons/icon-192.png',
  'icons/icon-512.png',
  'icons/icon-maskable-512.png',
  'icons/brand-m-w.svg',
  'icons/brand-m-c.svg',
  'icons/brand-word-w.svg',
  'icons/brand-word-c.svg',
  'icons/qr.svg',
  'vendor/jsqr.js',
];
self.addEventListener('install', (e) => { self.skipWaiting(); e.waitUntil(caches.open(VERSION).then((c) => c.addAll(FILES).catch(() => { }))); });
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
