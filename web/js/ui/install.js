// install.js - cài trang lên màn hình chính như một ứng dụng.
let deferred = null;
const listeners = new Set();
const changed = () => listeners.forEach((f) => f());

window.addEventListener('beforeinstallprompt', (e) => { e.preventDefault(); deferred = e; changed(); });
window.addEventListener('appinstalled', () => { deferred = null; changed(); });

export const onInstallChange = (f) => { listeners.add(f); return () => listeners.delete(f); };
export const canPrompt = () => !!deferred;
export const installed = () => window.matchMedia('(display-mode: standalone)').matches || navigator.standalone === true;
export async function promptInstall() {
  if (!deferred) return;
  const e = deferred; deferred = null;
  await e.prompt();
  changed();
}
export function howTo() {
  const ua = navigator.userAgent;
  if (/iPhone|iPad|iPod/.test(ua)) return 'Trên iPhone: mở trang bằng Safari, bấm nút Chia sẻ, chọn "Thêm vào MH chính". Muốn nối Bluetooth thì vẫn cần mở bằng trình duyệt Bluefy.';
  if (/Android/.test(ua)) return 'Trên Android: mở menu của Chrome, chọn "Cài đặt ứng dụng" hoặc "Thêm vào màn hình chính".';
  return 'Trên máy tính: dùng Chrome hoặc Edge, bấm biểu tượng cài đặt ở cuối thanh địa chỉ.';
}
