// qrview.js - hiện một mã QR (luôn đen trên nền trắng để máy quét đọc được cả khi giao diện tối).
import { h, svg } from './dom.js';
import { qrPath } from '../core/qr.js';

export function qrFigure(text, title, sub) {
  const { d, box } = qrPath(text);
  const code = svg('svg', { class: 'qrcode', viewBox: `0 0 ${box} ${box}`, role: 'img', 'aria-label': title || 'Mã QR', 'shape-rendering': 'crispEdges' },
    svg('rect', { width: box, height: box, fill: '#fff' }), svg('path', { d, fill: '#000' }));
  return h('figure', { class: 'qrfig' }, code, title ? h('figcaption', null, h('b', null, title), sub ? h('span', { class: 'hint' }, sub) : null) : null);
}
