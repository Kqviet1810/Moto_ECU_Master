// scan.js - quét mã QR ghép nối ngay trong trang: dùng bộ quét sẵn của trình duyệt nếu có, không thì tải jsQR.
// Cách nhanh nhất vẫn là máy ảnh của điện thoại: mã trên thiết bị là một đường dẫn, quét là mở trang.
import { h } from './dom.js';
import { openSheet, closeSheet, onSheetClose } from './sheet.js';

export const canUseCamera = () => !!(globalThis.isSecureContext && navigator.mediaDevices?.getUserMedia);

let jsqrLoading = null;
function loadJsQr() {
  if (globalThis.jsQR) return Promise.resolve(globalThis.jsQR);
  jsqrLoading ||= new Promise((resolve, reject) => {
    const s = document.createElement('script');
    s.src = new URL('../../vendor/jsqr.js', import.meta.url).href;
    s.onload = () => (globalThis.jsQR ? resolve(globalThis.jsQR) : reject(new Error('Không nạp được bộ quét')));
    s.onerror = () => { jsqrLoading = null; reject(new Error('Không tải được bộ quét (cần mạng lần đầu)')); };
    document.head.append(s);
  });
  return jsqrLoading;
}

// Trả một hàm: nguồn ảnh (video hoặc ImageBitmap) → chuỗi đọc được hoặc null.
async function makeReader() {
  if ('BarcodeDetector' in globalThis) {
    try {
      if ((await BarcodeDetector.getSupportedFormats()).includes('qr_code')) {
        const det = new BarcodeDetector({ formats: ['qr_code'] });
        return async (src) => (await det.detect(src))[0]?.rawValue || null;
      }
    } catch { /* dùng jsQR */ }
  }
  const jsQR = await loadJsQr();
  const canvas = document.createElement('canvas'), g = canvas.getContext('2d', { willReadFrequently: true });
  return async (src) => {
    const w = src.videoWidth || src.width, hh = src.videoHeight || src.height;
    if (!w) return null;
    const k = Math.min(1, 800 / Math.max(w, hh));
    canvas.width = Math.round(w * k); canvas.height = Math.round(hh * k);
    g.drawImage(src, 0, 0, canvas.width, canvas.height);
    return jsQR(g.getImageData(0, 0, canvas.width, canvas.height).data, canvas.width, canvas.height)?.data || null;
  };
}

// onText(chuỗi) được gọi một lần khi đọc được mã.
export function openScanner(onText) {
  const video = h('video', { class: 'scan-video', playsinline: true, muted: true, autoplay: true });
  const status = h('div', { class: 'hint', role: 'status' }, canUseCamera() ? 'Đang mở camera...' : 'Trình duyệt không cho dùng camera ở trang này. Hãy chọn ảnh chụp mã.');
  let stream = null, stopped = false, done = false;
  const stop = () => { stopped = true; stream?.getTracks().forEach((t) => t.stop()); stream = null; };
  const found = (text) => { if (done) return; done = true; closeSheet(); onText(text); };

  const file = h('input', { type: 'file', accept: 'image/*', onchange: async (e) => {
    const f = e.target.files[0]; if (!f) return;
    try {
      const read = await makeReader(), text = await read(await createImageBitmap(f));
      if (text) found(text); else status.textContent = 'Không thấy mã QR trong ảnh này.';
    } catch (err) { status.textContent = err.message || 'Không đọc được ảnh'; }
  } });

  openSheet('Quét mã ghép nối', canUseCamera() ? video : null, status,
    h('div', { class: 'field' }, h('label', null, 'Hoặc chọn ảnh chụp mã'), file));
  onSheetClose(stop);
  if (!canUseCamera()) return;

  (async () => {
    try {
      const s = await navigator.mediaDevices.getUserMedia({ video: { facingMode: 'environment' }, audio: false });
      if (stopped) { s.getTracks().forEach((t) => t.stop()); return; }
      stream = s; video.srcObject = s; await video.play();
      const read = await makeReader();
      status.textContent = 'Đưa mã QR trên màn hình thiết bị vào khung.';
      const tick = async () => {
        if (stopped) return;
        try { const text = await read(video); if (text && !stopped) { found(text); return; } } catch { /* khung hỏng: thử tiếp */ }
        setTimeout(tick, 120);
      };
      tick();
    } catch (e) {
      status.textContent = e?.name === 'NotAllowedError' ? 'Bạn chưa cho phép dùng camera. Có thể chọn ảnh chụp mã.' : 'Không mở được camera: ' + (e?.message || e);
    }
  })();
}
