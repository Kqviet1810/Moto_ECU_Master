// log.js - nhật ký: tin của thiết bị và của trang; lọc; xuất bản ghi để gửi đi phân tích hoặc phát lại.
import { h, fill, icon, fmtTime, download } from './dom.js';

const FILTERS = [['all', 'Tất cả'], ['dev', 'Thiết bị'], ['err', 'Lỗi']];

export const logPage = {
  id: 'log', label: 'Nhật ký', icon: 'list',
  mount(root, ctx) {
    const { store } = ctx;
    let filter = 'all';
    const box = h('div', { class: 'card logbox' }), info = h('div', { class: 'hint' });
    const stamp = () => new Date().toISOString().slice(0, 19).replace(/[:T]/g, '-');
    const seg = h('div', { class: 'seg' }, FILTERS.map(([k, name]) => h('button', { type: 'button', 'aria-pressed': String(k === filter),
      onclick: () => { filter = k; [...seg.children].forEach((b, i) => b.setAttribute('aria-pressed', String(FILTERS[i][0] === k))); render(); } }, name)));
    root.append(h('div', { class: 'wrap stack' },
      h('div', { class: 'row' }, seg, h('div', { class: 'grow' }), h('button', { class: 'btn danger', onclick: () => store.clearRec() }, 'Xóa')),
      box, info,
      h('div', { class: 'row' },
        h('button', { class: 'btn grow', onclick: () => download(`moto-${stamp()}.jsonl`, store.exportJsonl(), 'application/x-ndjson') }, icon('download'), 'Bản ghi .jsonl'),
        h('button', { class: 'btn grow', onclick: () => download(`moto-${stamp()}.csv`, store.exportCsv(), 'text/csv') }, icon('download'), 'Bảng .csv'))));
    let stick = true;
    box.addEventListener('scroll', () => { stick = box.scrollTop + box.clientHeight >= box.scrollHeight - 8; });
    function render() {
      const items = store.logs.filter((l) => filter === 'all' || (filter === 'dev' ? l.level === 'dev' : l.level === 'err' || l.level === 'warn'));
      fill(box, items.length ? items.map((l) => h('div', { class: 'logline ' + l.level }, h('time', null, fmtTime(l.at)), h('span', null, l.msg)))
        : h('div', { class: 'empty muted' }, 'Chưa có gì'));
      if (stick) box.scrollTop = box.scrollHeight;
      info.textContent = `${store.rec.length} bản ghi dữ liệu đang giữ trong bộ nhớ`;
    }
    render();
    const off = [store.on('log', render)];
    return () => off.forEach((f) => f());
  },
};
