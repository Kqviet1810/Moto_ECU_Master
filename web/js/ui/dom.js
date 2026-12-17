// dom.js - tạo phần tử gọn: h('div', {class:'x', onclick:fn}, 'chữ', con...) và bộ biểu tượng nét.
export function h(tag, attrs, ...kids) {
  const el = document.createElement(tag);
  if (attrs) {
    for (const [k, v] of Object.entries(attrs)) {
      if (v == null || v === false) continue;
      if (k.startsWith('on') && typeof v === 'function') el.addEventListener(k.slice(2), v);
      else if (k === 'class') el.className = v;
      else if (k === 'text') el.textContent = v;
      else if (v === true) el.setAttribute(k, '');
      else el.setAttribute(k, v);
    }
  }
  for (const c of kids.flat()) { if (c == null || c === false) continue; el.append(c.nodeType ? c : document.createTextNode(String(c))); }
  return el;
}
export function clear(el) { while (el.firstChild) el.removeChild(el.firstChild); return el; }
// Xóa hết con rồi thêm con mới (bỏ qua null/false, khác với replaceChildren vốn in chữ "null").
export function fill(el, ...kids) { clear(el); for (const c of kids.flat()) { if (c == null || c === false) continue; el.append(c.nodeType ? c : document.createTextNode(String(c))); } return el; }
export function fmtTime(ms) {
  const d = new Date(ms), p = (n) => String(n).padStart(2, '0');
  return `${p(d.getHours())}:${p(d.getMinutes())}:${p(d.getSeconds())}`;
}
export function download(name, text, type = 'text/plain') {
  const a = h('a', { href: URL.createObjectURL(new Blob([text], { type })), download: name });
  document.body.append(a); a.click(); setTimeout(() => { URL.revokeObjectURL(a.href); a.remove(); }, 500);
}
export function downloadBytes(name, bytes, type = 'application/octet-stream') {
  const a = h('a', { href: URL.createObjectURL(new Blob([bytes], { type })), download: name });
  document.body.append(a); a.click(); setTimeout(() => { URL.revokeObjectURL(a.href); a.remove(); }, 500);
}
const NS = 'http://www.w3.org/2000/svg';
export function svg(tag, attrs, ...kids) {
  const el = document.createElementNS(NS, tag);
  for (const [k, v] of Object.entries(attrs || {})) el.setAttribute(k, v);
  for (const c of kids.flat()) el.append(c);
  return el;
}
export const ICONS = {
  gauge: ['M4.5 18a9 9 0 1 1 15 0', 'M12 14l4-4.5', 'M12 14h.01'],
  chart: ['M4 4v14a2 2 0 0 0 2 2h14', 'M8 15l3.5-4.5 3 2.5L20 6'],
  warn: ['M10.3 4.5 2.8 17.5A2 2 0 0 0 4.5 20.5h15a2 2 0 0 0 1.7-3L13.7 4.5a2 2 0 0 0-3.4 0z', 'M12 9.5v4', 'M12 17h.01'],
  chip: ['M7 7h10v10H7z', 'M10 3.5V7M14 3.5V7M10 17v3.5M14 17v3.5M3.5 10H7M3.5 14H7M17 10h3.5M17 14h3.5'],
  list: ['M9 6h11M9 12h11M9 18h11', 'M4.5 6h.01M4.5 12h.01M4.5 18h.01'],
  gear: ['M4 8h9M17 8h3M4 16h3M11 16h9', 'M15 6v4M9 14v4'],
  thermo: ['M14 14.8V5a2 2 0 0 0-4 0v9.8a4 4 0 1 0 4 0z', 'M12 9v8'],
  wind: ['M3 8h11a2.5 2.5 0 1 0-2.5-2.5', 'M3 12h16a2.5 2.5 0 1 1-2.5 2.5', 'M3 16h8'],
  throttle: ['M12 3.5a8.5 8.5 0 1 0 .01 0z', 'M6.5 16l11-8'],
  pressure: ['M12 4a8 8 0 1 0 .01 0z', 'M12 12l3.5-3', 'M8 16h8'],
  wave: ['M3 12c2-6 4-6 6 0s4 6 6 0 4-6 6 0'],
  battery: ['M4 8h16v11H4z', 'M7 8V5.5h3V8M14 8V5.5h3V8', 'M7 13.5h3M14 13.5h3M15.5 12v3'],
  drop: ['M12 3.5s6 6.7 6 11a6 6 0 0 1-12 0c0-4.3 6-11 6-11z'],
  bolt: ['M13 3 5 13.5h6L10 21l8-10.5h-6z'],
  usb: ['M12 20V4', 'M9 7l3-3 3 3', 'M12 15l-4-3V9.5', 'M12 13l4-2.5V8'],
  bluetooth: ['M7 7.5 17 16.5 12 20.5v-17L17 7.5 7 16.5'],
  wifi: ['M2.5 9a14 14 0 0 1 19 0', 'M6 12.7a9 9 0 0 1 12 0', 'M9.5 16.2a4 4 0 0 1 5 0', 'M12 19.5h.01'],
  play: ['M7 4.5 19 12 7 19.5z'],
  file: ['M6 3h8l4 4v14H6z', 'M14 3v4h4', 'M9 13h6M9 17h6'],
  check: ['M5 12.5 10 17.5 19 7'],
  link: ['M10 14a4 4 0 0 0 6 .4l3-3a4 4 0 0 0-5.7-5.7l-1.7 1.7', 'M14 10a4 4 0 0 0-6-.4l-3 3a4 4 0 0 0 5.7 5.7l1.7-1.7'],
  card: ['M7 3h8l4 4v14H7z', 'M10 3v4M13 3v4', 'M10 12h6M10 16h6'],
  download: ['M12 4v11', 'M7.5 11 12 15.5 16.5 11', 'M5 20h14'],
};
export function icon(name) {
  const s = svg('svg', { viewBox: '0 0 24 24', 'aria-hidden': 'true', class: 'ic' });
  for (const d of ICONS[name] || []) s.append(svg('path', { d }));
  return s;
}
export function badge(name, tone = '') { return h('span', { class: 'badge-ic ' + tone }, icon(name)); }
