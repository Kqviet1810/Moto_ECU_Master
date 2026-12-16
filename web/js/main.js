// main.js - khởi động: dựng phiên, kho, bộ định tuyến theo #hash, thanh trạng thái, giữ sáng màn hình.
import { Session } from './core/session.js';
import { Store } from './store/store.js';
import { h, icon, clear } from './ui/dom.js';
import { livePage, STATE } from './ui/live.js';
import { chartPage } from './ui/chart.js';
import { dtcPage } from './ui/dtc.js';
import { ecuPage } from './ui/ecu.js';
import { logPage } from './ui/log.js';
import { connectPage } from './ui/connect.js';
import { settingsPage } from './ui/settings.js';
import { transportById } from './transports/index.js';

const session = new Session();
const store = new Store();
store.attach(session);

// Trang hiện trên thanh tab theo thứ tự; trang hidden chỉ vào bằng liên kết. Thêm trang mới = thêm vào mảng này.
const pages = [livePage, chartPage, dtcPage, ecuPage, logPage, connectPage, settingsPage];
const view = document.getElementById('view');
const tabs = document.getElementById('tabs');

const ctx = {
  session, store,
  go: (id) => { location.hash = '#/' + id; },
  toast(msg, bad = false) {
    const el = document.getElementById('toast'); el.textContent = msg; el.className = 'show' + (bad ? ' bad' : '');
    clearTimeout(ctx._tt); ctx._tt = setTimeout(() => { el.className = ''; }, 4200);
  },
  async connect(T, opts) {
    try { await session.connect(T, opts); localStorage.setItem('moto.last', T.id); }
    catch (e) {
      if (e?.name === 'NotFoundError' || e?.name === 'AbortError') return;   // người dùng đóng hộp chọn thiết bị
      store.log('err', 'Không nối được: ' + (e?.message || e)); ctx.toast(e?.message || 'Không nối được', true);
    }
  },
  applyTheme() { document.documentElement.dataset.theme = store.settings.theme; document.querySelector('meta[name=theme-color]').content = store.settings.theme === 'dark' ? '#1a2130' : '#eef2f7'; },
  updateWakeLock,
};
ctx.applyTheme();
session.hz = store.settings.hz || 10;

// ---- thanh tab ----
for (const p of pages.filter((x) => !x.hidden)) {
  tabs.append(h('a', { class: 'tab', href: '#/' + p.id, 'data-id': p.id }, h('span', { class: 'pill' }, icon(p.icon)), p.label));
}
document.getElementById('btn-settings').append(icon('gear'));

// ---- định tuyến ----
let current = null, unmount = null;
function route() {
  const id = (location.hash.match(/^#\/([a-z]+)/) || [])[1] || (session.state === 'ready' ? 'live' : 'connect');
  const page = pages.find((p) => p.id === id) || livePage;
  if (current === page) return;
  if (unmount) { try { unmount(); } catch (e) { console.error(e); } }
  clear(view); view.scrollTop = 0;
  current = page;
  unmount = page.mount(view, ctx);
  tabs.querySelectorAll('.tab').forEach((a) => { if (a.dataset.id === page.id) a.setAttribute('aria-current', 'page'); else a.removeAttribute('aria-current'); });
}
window.addEventListener('hashchange', route);

// ---- thanh trạng thái ----
const chipLink = document.getElementById('chip-link'), chipEcu = document.getElementById('chip-ecu'), banner = document.getElementById('banner');
chipLink.onclick = () => ctx.go('connect');
chipEcu.onclick = () => ctx.go('ecu');
const SHORT = { serial: 'USB', webusb: 'USB', ble: 'BLE', ws: 'WiFi', sim: 'Mô phỏng', replay: 'Phát lại' };
function paintStatus() {
  const s = session.state, dot = chipLink.querySelector('.dot'), txt = chipLink.querySelector('.chip-text');
  const map = { idle: ['', 'Chưa nối'], connecting: ['warn blink', 'Đang nối...'], handshake: ['warn blink', 'Bắt tay...'],
    ready: ['good', (SHORT[session.transportId] || 'Đã nối') + (session.rtt != null ? ` · ${session.rtt.toFixed(0)} ms` : '')],
    stalled: ['warn blink', 'Mất tín hiệu'], closed: ['bad', 'Đã ngắt'] };
  const [cls, label] = map[s] || ['', s];
  dot.className = 'dot ' + cls; txt.textContent = label;
  const on = s === 'ready' || s === 'stalled';
  chipEcu.hidden = !on;
  if (on) {
    const st = store.link?.state || 'idle';
    chipEcu.querySelector('.dot').className = 'dot ' + (st === 'connected' ? 'good' : st === 'probing' ? 'warn blink' : st === 'idle' ? '' : 'bad');
    chipEcu.querySelector('.chip-text').textContent = 'ECU';   // chấm màu đã nói trạng thái
  }
  // Banner: nguồn mô phỏng luôn phải nói rõ; mất tín hiệu cũng vậy.
  if (store.hello?.sim && on) { banner.hidden = false; banner.className = ''; banner.textContent = 'Dữ liệu mô phỏng, không phải xe thật'; }
  else if (s === 'stalled') { banner.hidden = false; banner.className = 'bad'; banner.textContent = 'Không nhận được dữ liệu từ thiết bị. Số liệu đang hiển thị là số cũ.'; }
  else if (s === 'closed') { banner.hidden = false; banner.className = 'bad'; banner.textContent = 'Đã mất kết nối với thiết bị. Chạm vào góc phải trên để nối lại.'; }
  else banner.hidden = true;
}
session.on('state', paintStatus); session.on('rtt', paintStatus); store.on('link', paintStatus); store.on('hello', paintStatus);

session.on('hello', () => { if (!location.hash || location.hash === '#/connect') ctx.go('live'); });
session.on('closed', (why) => { ctx.toast('Mất kết nối' + (why ? ': ' + why : ''), true); });
session.on('warn', (w) => ctx.toast(w, true));

// ---- giữ sáng màn hình khi đang nối ----
let lock = null;
async function updateWakeLock() {
  const want = store.settings.wakeLock && (session.state === 'ready' || session.state === 'stalled');
  try {
    if (want && !lock && 'wakeLock' in navigator) { lock = await navigator.wakeLock.request('screen'); lock.addEventListener('release', () => { lock = null; }); }
    else if (!want && lock) { await lock.release(); lock = null; }
  } catch { /* trình duyệt từ chối: bỏ qua */ }
}
session.on('state', updateWakeLock);
document.addEventListener('visibilitychange', () => { if (document.visibilityState === 'visible') updateWakeLock(); });

// ---- PWA: lưu bộ nhớ đệm để chạy offline cạnh xe ----
if ('serviceWorker' in navigator && (location.protocol === 'https:' || location.hostname === 'localhost')) {
  navigator.serviceWorker.register('sw.js').catch(() => { });
}

route(); paintStatus();
window.moto = { session, store, ctx, transportById };   // tiện gỡ lỗi trong console

// ---- chế độ demo: mở trang với ?demo (hoặc ?demo=fault|overheat) để tự nối thiết bị ảo và ECU ảo, không cần board ----
const demo = new URLSearchParams(location.search).get('demo');
if (demo !== null) {
  const T = transportById('sim');
  session.on('hello', () => session.command('ecu_connect', { backend: 'sim' }));
  ctx.connect(T, { scenario: demo || 'normal' });
}
