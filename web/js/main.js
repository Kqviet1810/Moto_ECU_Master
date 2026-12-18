// main.js - khởi động: dựng phiên, kho, bộ định tuyến theo #hash, thanh trạng thái, giữ sáng màn hình.
import { Session } from './core/session.js';
import { Store } from './store/store.js';
import { h, icon, clear } from './ui/dom.js';
import { livePage, STATE } from './ui/live.js';
import { chartPage } from './ui/chart.js';
import { dtcPage } from './ui/dtc.js';
import { ecuPage } from './ui/ecu.js';
import { historyPage } from './ui/history.js';
import { bigPage } from './ui/big.js';
import { reportPage } from './ui/report.js';
import { connectPage } from './ui/connect.js';
import { pairPage, DEVICE_HOSTED } from './ui/pair.js';
import { devicePage } from './ui/device.js';
import { lagPage } from './ui/lag.js';
import { storagePage } from './ui/storage.js';
import { openSheet, closeSheet, onSheetClose } from './ui/sheet.js';
import { parsePairing, saveDevice } from './core/pairing.js';
import { isSimData } from './core/protocol.js';
import { WebSocketTransport } from './transports/websocket.js';
import { settingsPage } from './ui/settings.js';
import { transportById } from './transports/index.js';
import { Recorder } from './store/sessions.js';
import { openBackend } from './store/idb.js';
import { Vehicles } from './store/vehicles.js';
import { AlarmMonitor } from './core/alarm.js';
import { level } from './core/metrics.js';
import { unlockSound, beep, buzz } from './ui/sound.js';
import './ui/install.js';

const session = new Session();
const store = new Store();
store.attach(session);
const vehicles = new Vehicles();
const recorder = new Recorder(await openBackend());
recorder.enabled = store.settings.autoSave;
recorder.attach(session, { vehicle: () => vehicles.active() });
recorder.on('error', (e) => store.log('err', 'Không lưu được phiên đo: ' + (e?.message || e)));
store.on('settings', (k, v) => { if (k === 'autoSave') { if (!v) recorder.end(); recorder.enabled = v; } });
window.addEventListener('pagehide', () => recorder.flush());
document.addEventListener('visibilitychange', () => { if (document.visibilityState === 'hidden') recorder.flush(); });

// ---- báo động khi vượt ngưỡng ----
const alarm = new AlarmMonitor();
window.addEventListener('pointerdown', () => { if (store.settings.sound) unlockSound(); }, { capture: true });
session.on('link', (x) => { if (x.state !== 'connected') alarm.reset(); });
session.on('state', (s) => { if (s !== 'ready') alarm.reset(); });
store.on('live', (f) => {
  if (session.transportId === 'replay') return;
  const levels = {};
  for (const [id, x] of Object.entries(f.values)) if (id !== 'dtc') levels[id] = x.ok ? level(id, x.v) : 'none';
  const ev = alarm.update(levels, performance.now());
  if (!ev) return;
  if (store.settings.sound) beep(ev.level);
  if (store.settings.vibrate) buzz(ev.level);
});

// Trang hiện trên thanh tab theo thứ tự; trang hidden chỉ vào bằng liên kết. Thêm trang mới = thêm vào mảng này.
const pages = [livePage, chartPage, dtcPage, ecuPage, historyPage, connectPage, settingsPage, bigPage, reportPage, pairPage, devicePage, lagPage, storagePage];
// Đọc mã ghép nối trên địa chỉ (quét QR) trước khi trang Ghép nối xóa nó khỏi thanh địa chỉ.
const scanned = parsePairing(location.href);
if (scanned) saveDevice(scanned);
const view = document.getElementById('view');
const tabs = document.getElementById('tabs');

const ctx = {
  session, store, vehicles, recorder, args: [],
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
  applyTheme() { document.documentElement.dataset.theme = store.settings.theme; document.querySelector('meta[name=theme-color]').content = store.settings.theme === 'dark' ? '#07090d' : '#eef2f6'; },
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
  const parts = location.hash.replace(/^#\/?/, '').split('/').filter(Boolean);
  const id = parts[0] || (session.state === 'ready' ? 'live' : 'connect');
  const page = pages.find((p) => p.id === id) || livePage;
  const key = [page.id, ...parts.slice(1)].join('/');
  if (current === key) return;
  if (unmount) { try { unmount(); } catch (e) { console.error(e); } }
  clear(view); view.scrollTop = 0;
  current = key;
  ctx.args = parts.slice(1).map((x) => { try { return decodeURIComponent(x); } catch { return x; } });
  unmount = page.mount(view, ctx);
  tabs.querySelectorAll('.tab').forEach((x) => { if (x.dataset.id === page.id) x.setAttribute('aria-current', 'page'); else x.removeAttribute('aria-current'); });
}
window.addEventListener('hashchange', route);

// ---- thanh trạng thái ----
const chipLink = document.getElementById('chip-link'), chipEcu = document.getElementById('chip-ecu'), banner = document.getElementById('banner');
chipLink.onclick = () => ctx.go('connect');
chipEcu.onclick = () => ctx.go('ecu');
const SHORT = { serial: 'USB', webusb: 'USB', ble: 'BLE', ws: 'WiFi', midi: 'MIDI', sim: 'Mô phỏng', replay: 'Phát lại' };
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
  // Banner: dữ liệu phát lại hay mô phỏng luôn phải nói rõ; mất tín hiệu cũng vậy.
  if (session.transportId === 'replay' && on) { banner.hidden = false; banner.className = ''; banner.textContent = store.hello?.sim ? 'Đang phát lại dữ liệu mô phỏng' : 'Đang phát lại dữ liệu đã lưu, không phải số trực tiếp'; }
  else if (isSimData(store.hello, store.link) && on) { banner.hidden = false; banner.className = ''; banner.textContent = store.hello?.sim ? 'Dữ liệu mô phỏng, không phải xe thật' : 'ECU mô phỏng trong thiết bị, không phải xe thật'; }
  else if (s === 'stalled') { banner.hidden = false; banner.className = 'bad'; banner.textContent = 'Không nhận được dữ liệu từ thiết bị. Số liệu đang hiển thị là số cũ.'; }
  else if (session.retrying) { banner.hidden = false; banner.className = 'bad'; banner.textContent = 'Đã mất kết nối, đang tự nối lại...'; }
  else if (s === 'closed') { banner.hidden = false; banner.className = 'bad'; banner.textContent = 'Đã mất kết nối với thiết bị. Chạm vào góc phải trên để nối lại.'; }
  else banner.hidden = true;
}
session.on('state', paintStatus); session.on('rtt', paintStatus); store.on('link', paintStatus); store.on('hello', paintStatus);

// Bấm Kết nối xong (đã chọn thiết bị) là sang trang ECU để xem cả quá trình: nối thiết bị → dò ECU → số liệu.
const fromConnect = () => !location.hash || location.hash === '#/connect' || location.hash.startsWith('#/pair');
session.on('state', (s) => { if ((s === 'connecting' || s === 'handshake') && fromConnect()) ctx.go('ecu'); });
session.on('hello', () => { if (fromConnect()) ctx.go('ecu'); });
session.on('retry', (n) => { if (n === 0) ctx.toast('Không nối lại được. Chạm góc phải trên để chọn lại.', true); paintStatus(); });

// Thiết bị đòi mã ghép nối (chưa quét QR trên máy này, hoặc mã đã đổi).
let asking = false;
session.on('needkey', (bad) => {
  if (asking) return;
  asking = true;
  const input = h('input', { type: 'text', autocapitalize: 'characters', autocomplete: 'off', spellcheck: 'false', maxlength: '20', placeholder: '8 ký tự' });
  const ok = () => { const v = input.value.trim().toUpperCase(); if (v) { session.enterKey(v); closeSheet(); } };
  input.addEventListener('keydown', (e) => { if (e.key === 'Enter') ok(); });
  openSheet('Mã ghép nối',
    h('div', { class: 'hint' }, bad ? 'Mã vừa dùng không đúng. Xem mã trên màn hình thiết bị (nhấn nhanh nút nguồn) hoặc dòng [PAIR] trên Serial.' : 'Nhập mã in dưới mã QR trên màn hình thiết bị để điều khiển ECU. Chưa nhập thì vẫn xem được số liệu.'),
    h('label', { class: 'field', style: 'margin-top:12px' }, h('span', { class: 'dim small' }, 'Mã'), input),
    h('button', { class: 'btn primary block', style: 'margin-top:12px', onclick: ok }, 'Xác nhận'));
  onSheetClose(() => { asking = false; });
  input.focus();
});
session.on('closed', (why) => { if (session.transportId === 'replay') ctx.toast('Đã phát lại hết'); else ctx.toast('Mất kết nối' + (why ? ': ' + why : ''), true); });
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
// Trang do chính thiết bị phát: nối luôn, không phải bấm gì.
if (DEVICE_HOSTED && !new URLSearchParams(location.search).has('demo')) {
  ctx.connect(WebSocketTransport, { url: WebSocketTransport.defaultUrl(), key: scanned?.key });
}
window.moto = { session, store, ctx, vehicles, recorder, transportById };   // tiện gỡ lỗi trong console

// ---- chế độ demo: mở trang với ?demo (hoặc ?demo=fault|overheat) để tự nối thiết bị ảo và ECU ảo, không cần board ----
const demo = new URLSearchParams(location.search).get('demo');
if (demo !== null) {
  const T = transportById('sim');
  session.on('hello', () => session.command('ecu_connect', { backend: 'sim' }));
  ctx.connect(T, { scenario: demo || 'normal' });
}
