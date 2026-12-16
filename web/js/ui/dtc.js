// dtc.js - trang Mã lỗi. Chỉ ĐỌC; việc xóa mã lỗi bị chặn từ firmware (SafetyPolicy) nên ở đây không có nút xóa.
// Mô tả từng mã nằm ở knowledge/dtc.json (kho kiến thức, bổ sung dần). Chưa có mô tả thì nói thẳng là chưa có.
import { h, fill, badge } from './dom.js';

let kb = null;
async function loadKb() {
  if (kb) return kb;
  try { kb = await (await fetch('knowledge/dtc.json', { cache: 'no-cache' })).json(); } catch { kb = { codes: {} }; }
  return kb;
}

export const dtcPage = {
  id: 'dtc', label: 'Mã lỗi', icon: 'warn',
  mount(root, ctx) {
    const { store, session } = ctx;
    const summary = h('div', { class: 'card row' }), cur = h('div'), sto = h('div');
    const reread = h('button', { class: 'btn primary', onclick: () => session.command('dtc_read') }, 'Đọc lại');
    const lists = h('div', { class: 'two' },
      h('div', { class: 'card' }, h('h3', { class: 'h' }, 'Đang có'), cur),
      h('div', { class: 'card' }, h('h3', { class: 'h' }, 'Đã lưu'), sto));
    root.append(h('div', { class: 'wrap stack' }, summary, lists,
      h('div', { class: 'hint' }, 'Mã dạng chính-phụ theo ECU Honda. Chỉ đọc, thiết bị không xóa được mã lỗi.')));

    const list = (el, arr, tone, codes) => {
      if (!arr.length) { fill(el, h('div', { class: 'row' }, badge('check', 'good'), h('span', { class: 'muted' }, 'Không có mã lỗi'))); return; }
      fill(el, arr.map((c) => h('div', { class: 'dtc-item' }, badge('warn', tone),
        h('div', { class: 'grow' }, h('div', { class: 'dtc-code' }, c),
          h('div', { class: 'hint' }, codes[c]?.name || 'Chưa có mô tả trong kho kiến thức')))));
    };
    async function render() {
      const k = await loadKb();
      const d = store.dtc, live = store.link?.state === 'connected', read = !!d?.read && live;
      reread.disabled = !live;
      const n = read ? d.cur.length : 0;
      fill(summary, badge(!read ? 'chip' : n ? 'warn' : 'check', !read ? '' : n ? 'bad' : 'good'),
        h('div', { class: 'grow' }, h('b', null, !read ? 'Chưa đọc mã lỗi' : n ? `${n} mã lỗi đang có` : 'Không có lỗi đang hoạt động'),
          h('div', { class: 'hint' }, !live ? 'Kết nối ECU để đọc.' : read ? `${d.sto.length} mã đã lưu trong ECU` : 'Bấm Đọc lại.')), reread);
      lists.hidden = !read;
      if (read) { list(cur, d.cur, 'bad', k.codes || {}); list(sto, d.sto, 'warn', k.codes || {}); }
    }
    render();
    const off = [store.on('dtc', render), store.on('link', render)];
    return () => off.forEach((f) => f());
  },
};
