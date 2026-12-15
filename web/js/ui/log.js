// log.js - nhật ký: tin của thiết bị và của trang; xuất bản ghi để gửi đi phân tích hoặc phát lại.
import { h, fill, fmtTime, download } from './dom.js';

export const logPage = {
  id: 'log', label: 'Nhật ký', icon: 'list',
  mount(root, ctx) {
    const { store } = ctx;
    const box = h('div', { class: 'card logbox' }), info = h('span', { class: 'hint grow' });
    const stamp = () => new Date().toISOString().slice(0, 19).replace(/[:T]/g, '-');
    root.append(h('div', { class: 'wrap stack' },
      h('div', { class: 'row' }, info,
        h('button', { class: 'btn', onclick: () => download(`moto-${stamp()}.jsonl`, store.exportJsonl(), 'application/x-ndjson') }, 'Xuất .jsonl'),
        h('button', { class: 'btn', onclick: () => download(`moto-${stamp()}.csv`, store.exportCsv(), 'text/csv') }, 'Xuất .csv'),
        h('button', { class: 'btn danger', onclick: () => store.clearRec() }, 'Xóa')),
      box));
    let stick = true;
    box.addEventListener('scroll', () => { stick = box.scrollTop + box.clientHeight >= box.scrollHeight - 8; });
    function render() {
      fill(box, ...store.logs.map((l) => h('div', { class: l.level }, h('span', { class: 't' }, fmtTime(l.at)), l.msg)));
      if (!store.logs.length) box.append(h('div', { class: 'empty' }, 'Chưa có gì'));
      if (stick) box.scrollTop = box.scrollHeight;
      info.textContent = `${store.rec.length} bản ghi trong bộ nhớ`;
    }
    render();
    const off = [store.on('log', render)];
    return () => off.forEach((f) => f());
  },
};
