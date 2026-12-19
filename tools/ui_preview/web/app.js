'use strict';
// Trang demo màn hình cảm ứng. Hình ảnh đến từ sim_stream (mã giao diện thật của firmware) qua WebSocket /ws.
let W = 480, H = 320;   // đổi chỗ khi màn hình ở chiều dọc
// Kích thước vật lý theo datasheet YT350S006-DRT (mm)
const ACTIVE_W = 73.44, ACTIVE_H = 48.96, GLASS_W = 83.79, GLASS_H = 54.86;

const $ = (id) => document.getElementById(id);
const lcd = $('lcd'), ctx = lcd.getContext('2d', { alpha: false });
ctx.fillStyle = '#000'; ctx.fillRect(0, 0, W, H);

// ---------- hiển thị / cỡ ----------
let zoomMode = 'fit', scale = 2;
const padX = (s) => (GLASS_W - ACTIVE_W) / 2 / ACTIVE_W * W * s;      // viền kính tính theo tỉ lệ thật
const padY = (s) => (GLASS_H - ACTIVE_H) / 2 / ACTIVE_H * H * s;

function applyScale() {
  const st = $('stage');
  if (zoomMode === 'real') scale = (ACTIVE_W / 25.4 * 96) / Math.max(W, H);
  else if (zoomMode === 'fit') {
    const availW = Math.max(300, st.clientWidth - 24), availH = Math.max(240, window.innerHeight - 230);
    const sw = Math.floor(availW / (W + 2 * padX(1))), sh = Math.floor(availH / (H + 2 * padY(1)));
    scale = Math.max(1, Math.min(sw, sh, 4));
  } else scale = +zoomMode;
  lcd.style.width = W * scale + 'px';
  lcd.style.height = H * scale + 'px';
  const b = $('bezel');
  b.style.padding = padY(scale) + 'px ' + padX(scale) + 'px';
  b.style.borderRadius = Math.max(10, 2.2 * scale * 4) + 'px';
  $('glass').style.borderRadius = Math.max(3, 1.2 * scale) + 'px';
  const g = $('pxgrid');
  g.style.display = $('grid').checked && scale >= 3 ? 'block' : 'none';
  g.style.backgroundImage = 'linear-gradient(to right, #0000004d 1px, transparent 1px), linear-gradient(to bottom, #0000004d 1px, transparent 1px)';
  g.style.backgroundSize = scale + 'px ' + scale + 'px';
}
$('zoom').addEventListener('click', (e) => {
  const z = e.target.dataset && e.target.dataset.z;
  if (!z) return;
  zoomMode = z;
  for (const b of $('zoom').children) b.classList.toggle('on', b === e.target);
  applyScale();
});
$('grid').addEventListener('change', applyScale);
window.addEventListener('resize', () => { if (zoomMode === 'fit') applyScale(); });
applyScale();

$('shot').addEventListener('click', () => {
  lcd.toBlob((blob) => {
    const a = document.createElement('a');
    a.href = URL.createObjectURL(blob);
    a.download = 'man-hinh-' + (PAGES[state.page] || 'ui').toLowerCase().replace(/\s+/g, '-') + '.png';
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 2000);
  }, 'image/png');
});

// ---------- trạng thái ----------
const PAGES = ['Màn hình số liệu', 'Cài đặt', 'Chi tiết thông số', 'Kết nối ECU', 'Màn hình chính', 'Chọn xe', 'Thiết bị và kết nối', 'Bàn phím', 'Điều khoản', 'Đóng góp dữ liệu', 'Màn chào', 'Đọc ECU'];
const ECU = ['chưa kết nối', 'đang dò', 'đã kết nối', 'dò không được'];
const REQ = { 1: 'LR_CONNECT', 2: 'LR_CANCEL', 3: 'LR_REFRESH_DTC', 4: 'LR_CAL_START', 5: 'LR_CAL_STOP', 6: 'LR_LOG_SAVE', 7: 'LR_LOG_DUMP', 8: 'LR_DISCONNECT' };
const state = { page: 4, demo: 0, ecu: 0, bl: 255 };
let frames = 0, lastFpsT = performance.now();

function showState() {
  $('s-page').textContent = PAGES[state.page] || '?';
  $('s-src').textContent = state.demo ? 'DEMO – dữ liệu giả tự chạy' : 'ECU mô phỏng – ' + ECU[state.ecu];
  $('s-bl').textContent = Math.round(state.bl / 255 * 100) + ' % (PWM ' + state.bl + '/255) – làm tối gần đúng';
  lcd.style.filter = state.bl >= 250 ? 'none' : 'brightness(' + (0.25 + 0.75 * state.bl / 255).toFixed(2) + ')';
}
function logReq(r) {
  const ol = $('reqs');
  if (ol.firstChild && ol.firstChild.classList.contains('none')) ol.textContent = '';
  const li = document.createElement('li');
  const t = new Date().toLocaleTimeString('vi-VN', { hour12: false });
  li.innerHTML = '<code>' + (REQ[r] || 'LR_' + r) + '</code> <span style="color:var(--mute)">' + t + '</span>';
  ol.insertBefore(li, ol.firstChild);
  while (ol.children.length > 5) ol.removeChild(ol.lastChild);
}

// ---------- kết nối tới mô phỏng ----------
let ws = null, wantF = 0;
function setConn(cls, text) { const c = $('conn'); c.className = 'conn ' + cls; c.lastChild.textContent = text; }

function connect() {
  setConn('', 'Đang nối…');
  ws = new WebSocket((location.protocol === 'https:' ? 'wss://' : 'ws://') + location.host + '/ws');
  ws.binaryType = 'arraybuffer';
  ws.onopen = () => {
    $('lost').hidden = true;
    setConn('ok', 'Đang chạy mã giao diện thật');
    send([0x46, wantF]);
    for (const o of OV) pushOv(o);
    send([0x52]);
  };
  ws.onclose = ws.onerror = () => {
    setConn('bad', 'Mất kết nối');
    $('lost').hidden = false;
  };
  ws.onmessage = (ev) => onMsg(new DataView(ev.data));
}
function send(bytes) { if (ws && ws.readyState === 1) ws.send(new Uint8Array(bytes)); }
$('retry').addEventListener('click', () => location.reload());

function onMsg(v) {
  const t = v.getUint8(0);
  if (t === 0x53) {                                                       // 'S'
    state.page = v.getUint8(1); state.demo = v.getUint8(2); state.ecu = v.getUint8(3); state.bl = v.getUint8(4);
    const req = v.getUint8(5);
    setOrientation(!!v.getUint8(7));
    showState();
    if (req) logReq(req);
  } else if (t === 0x46) {                                                // 'F'
    const n = v.getUint16(1, true);
    let at = 3;
    for (let i = 0; i < n; i++) {
      const x = v.getUint16(at, true), y = v.getUint16(at + 2, true), w = v.getUint16(at + 4, true), h = v.getUint16(at + 6, true);
      at += 8;
      if (w && h) {
        const img = ctx.createImageData(w, h), d = img.data;
        for (let p = 0, q = 0; p < w * h; p++, q += 3) {
          d[p * 4] = v.getUint8(at + q); d[p * 4 + 1] = v.getUint8(at + q + 1); d[p * 4 + 2] = v.getUint8(at + q + 2); d[p * 4 + 3] = 255;
        }
        ctx.putImageData(img, x, y);
      }
      at += w * h * 3;
    }
    frames++;
    const now = performance.now();
    if (now - lastFpsT >= 1000) {
      $('s-fps').textContent = Math.round(frames * 1000 / (now - lastFpsT)) + ' lần/giây';
      frames = 0; lastFpsT = now;
    }
  }
}

// ---------- chiều màn hình ----------
function setOrientation(port) {
  const w = port ? 320 : 480, h = port ? 480 : 320;
  if (w === W && h === H) return;
  W = w; H = h;
  lcd.width = W; lcd.height = H;   // đổi cỡ canvas sẽ xoá hình: xin vẽ lại
  applyScale();
  send([0x52]);
}

// ---------- nút chức năng (SW1): bấm nhanh hoặc giữ 0,7 s; phím cách cũng được ----------
let fnTimer = 0, fnDown = false;
function fnPress() {
  if (fnDown) return;
  fnDown = true;
  $('fn').classList.add('down');
  fnTimer = setTimeout(() => { fnTimer = 0; send([0x42, 1]); }, 700);
}
function fnRelease() {
  if (!fnDown) return;
  fnDown = false;
  $('fn').classList.remove('down');
  if (fnTimer) { clearTimeout(fnTimer); fnTimer = 0; send([0x42, 0]); }
}
$('fn').addEventListener('pointerdown', (e) => { if (e.button > 0) return; $('fn').setPointerCapture(e.pointerId); fnPress(); });
$('fn').addEventListener('pointerup', fnRelease);
$('fn').addEventListener('pointercancel', fnRelease);
window.addEventListener('keydown', (e) => { if (e.code === 'Space' && !e.repeat) { e.preventDefault(); fnPress(); } });
window.addEventListener('keyup', (e) => { if (e.code === 'Space') { e.preventDefault(); fnRelease(); } });

// ---------- cảm ứng ----------
let touching = false;
function pos(e) {
  const r = lcd.getBoundingClientRect();
  const x = Math.min(W - 1, Math.max(0, Math.floor((e.clientX - r.left) * W / r.width)));
  const y = Math.min(H - 1, Math.max(0, Math.floor((e.clientY - r.top) * H / r.height)));
  return [x, y];
}
function sendTouch(x, y) { send([0x44, x & 255, x >> 8, y & 255, y >> 8]); }
lcd.addEventListener('pointerdown', (e) => {
  if (e.button > 0) return;
  lcd.setPointerCapture(e.pointerId);
  touching = true;
  const [x, y] = pos(e);
  $('s-touch').textContent = x + ', ' + y;
  sendTouch(x, y);
});
lcd.addEventListener('pointermove', (e) => {
  const [x, y] = pos(e);
  if (touching) { $('s-touch').textContent = x + ', ' + y; sendTouch(x, y); }
  else $('s-touch').textContent = '(rê chuột) ' + x + ', ' + y;
});
const up = () => { if (touching) { touching = false; send([0x55]); } };
lcd.addEventListener('pointerup', up);
lcd.addEventListener('pointercancel', up);
lcd.addEventListener('pointerleave', () => { if (!touching) $('s-touch').textContent = '–'; });
lcd.addEventListener('contextmenu', (e) => e.preventDefault());

$('redraw').addEventListener('click', () => send([0x52]));
$('failmode').addEventListener('click', (e) => {
  const f = e.target.dataset && e.target.dataset.f;
  if (f === undefined) return;
  wantF = +f;
  for (const b of $('failmode').children) b.classList.toggle('on', b === e.target);
  send([0x46, wantF]);
});

// ---------- ép giá trị (thử cảnh báo) ----------
// metric: thứ tự enum Metric trong ecu_data.h
const OV = [
  { m: 1, label: 'Nhiệt độ động cơ (ECT)', unit: '°C', min: 0, max: 150, step: 1, val: 118 },
  { m: 6, label: 'Điện áp ắc-quy', unit: 'V', min: 8, max: 16, step: 0.1, val: 11.8 },
  { m: 2, label: 'Nhiệt độ khí nạp (IAT)', unit: '°C', min: -10, max: 100, step: 1, val: 85 },
  { m: 0, label: 'Vòng tua', unit: 'rpm', min: 0, max: 12000, step: 50, val: 9150 },
  { m: 10, label: 'Số mã lỗi (DTC)', unit: '', min: 0, max: 10, step: 1, val: 2 },
];
function pushOv(o) {
  const b = new ArrayBuffer(7), dv = new DataView(b);
  dv.setUint8(0, 0x4f); dv.setUint8(1, o.m); dv.setUint8(2, o.on ? 1 : 0); dv.setFloat32(3, o.val, true);
  send(new Uint8Array(b));
}
for (const o of OV) {
  const row = document.createElement('div');
  row.className = 'ovrow';
  const dec = o.step < 1 ? 1 : 0;
  row.innerHTML = '<input type="checkbox" aria-label="Bật"><label>' + o.label + '</label><span class="val"></span>' +
    '<input type="range" min="' + o.min + '" max="' + o.max + '" step="' + o.step + '" value="' + o.val + '">';
  const [cb, , val, rng] = row.children;
  const upd = () => { o.on = cb.checked; o.val = +rng.value; val.textContent = o.val.toFixed(dec) + (o.unit ? ' ' + o.unit : ''); row.classList.toggle('on', o.on); pushOv(o); };
  cb.addEventListener('change', upd);
  rng.addEventListener('input', () => { if (!cb.checked) cb.checked = true; upd(); });
  val.textContent = o.val.toFixed(dec) + (o.unit ? ' ' + o.unit : '');
  $('ov').appendChild(row);
}

showState();
connect();
