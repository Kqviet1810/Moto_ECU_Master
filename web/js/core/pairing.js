// pairing.js - mã QR ghép nối và danh sách "thiết bị của tôi" (chỉ lưu trong trình duyệt này).
// Địa chỉ ghép nối:  <trang>#/pair/n=<tên>&k=<mã>[&s=<WiFi thiết bị>&p=<mật khẩu>]
// Phần sau dấu # không bao giờ được trình duyệt gửi lên máy chủ, nên mã không rời khỏi điện thoại.
export const PUBLIC_URL = 'https://kqviet1810.github.io/Moto_ECU_Master/';
const KEY = 'moto.devices';

const FIELDS = { n: 'name', k: 'key', s: 'apSsid', p: 'apPass', h: 'host' };
const LIMITS = { name: /^MotoECU[\w-]{0,16}$/, key: /^[A-Za-z0-9]{4,20}$/, apSsid: /^[\w-]{1,32}$/, apPass: /^[\x21-\x7e]{8,63}$/, host: /^[a-z0-9-]{1,40}\.local$|^(\d{1,3}\.){3}\d{1,3}$/i };

// Nhận địa chỉ đầy đủ hoặc chỉ phần tham số. Trả null nếu không phải mã ghép nối của thiết bị.
export function parsePairing(text) {
  let s = String(text || '').trim();
  const at = s.indexOf('#/pair/');
  if (at >= 0) s = s.slice(at + 7);
  else if (!s.startsWith('n=')) return null;
  const q = new URLSearchParams(s), out = {};
  for (const [short, long] of Object.entries(FIELDS)) {
    const v = q.get(short);
    if (v && LIMITS[long].test(v)) out[long] = v;
  }
  return out.name ? out : null;
}

export function pairingUrl(info, base = PUBLIC_URL) {
  const q = new URLSearchParams();
  for (const [short, long] of Object.entries(FIELDS)) if (info[long]) q.set(short, info[long]);
  return `${base}#/pair/${q}`;
}

// Chuỗi để máy ảnh điện thoại tự vào WiFi của thiết bị.
export function wifiQrText(ssid, pass) {
  const e = (s) => String(s).replace(/([\\;,":])/g, '\\$1');
  return `WIFI:T:WPA;S:${e(ssid)};P:${e(pass)};;`;
}

export function savedDevices(storage = globalThis.localStorage) {
  try { return JSON.parse(storage.getItem(KEY) || '[]').filter((d) => d && d.name); } catch { return []; }
}
export const deviceByName = (name, storage) => savedDevices(storage).find((d) => d.name === name) || null;
export function saveDevice(info, storage = globalThis.localStorage) {
  if (!info?.name) return null;
  const list = savedDevices(storage), old = list.find((d) => d.name === info.name);
  const next = { ...old, ...Object.fromEntries(Object.entries(info).filter(([, v]) => v)), at: Date.now() };
  try { storage.setItem(KEY, JSON.stringify([next, ...list.filter((d) => d.name !== info.name)].slice(0, 12))); } catch { }
  return next;
}
export function forgetDevice(name, storage = globalThis.localStorage) {
  try { storage.setItem(KEY, JSON.stringify(savedDevices(storage).filter((d) => d.name !== name))); } catch { }
}
