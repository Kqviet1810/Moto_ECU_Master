// dtc.js - trang Mã lỗi. Chỉ ĐỌC; việc xóa mã lỗi bị chặn từ firmware (SafetyPolicy) nên ở đây không có nút xóa.
// Mô tả từng mã nằm ở knowledge/dtc.json (kho kiến thức, bổ sung dần). Chưa có mô tả thì nói thẳng là chưa có.
import { h, fill } from './dom.js';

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
    const cur = h('div'), sto = h('div'), note = h('div', { class: 'hint' });
    const reread = h('button', { class: 'btn primary', onclick: () => session.command('dtc_read') }, 'Đọc lại');
    root.append(h('div', { class: 'wrap stack' },
      h('div', { class: 'row' }, h('h2', { class: 'h grow', style: 'margin:0' }, 'Mã lỗi (DTC)'), reread),
      h('div', { class: 'dtc-grid' },
        h('div', { class: 'card' }, h('h3', { class: 'h' }, 'Đang có'), cur),
        h('div', { class: 'card' }, h('h3', { class: 'h' }, 'Đã lưu'), sto)),
      note));

    const list = (el, arr, read, bad, codes) => {
      fill(el, );
      if (!read) { el.append(h('div', { class: 'empty' }, 'Chưa đọc')); return; }
      if (!arr.length) { el.append(h('div', { class: 'empty', style: 'color:var(--good)' }, 'Không có mã lỗi')); return; }
      arr.forEach((c) => {
        const info = codes[c];
        el.append(h('div', { class: 'dtc-item' },
          h('span', { class: 'dtc-code', style: `color:var(${bad ? '--bad' : '--warn'})` }, c),
          h('span', { class: 'small muted', style: 'text-align:right' }, info ? info.name : 'Chưa có mô tả trong kho kiến thức')));
      });
    };
    async function render() {
      const d = store.dtc, k = await loadKb();
      const link = store.link, live = link?.state === 'connected';
      reread.disabled = !live;
      list(cur, d?.cur || [], !!d?.read && live, true, k.codes || {});
      list(sto, d?.sto || [], !!d?.read && live, false, k.codes || {});
      note.textContent = live ? 'Mã dạng chính-phụ theo ECU Honda. Chỉ đọc, thiết bị không xóa được mã lỗi.' : 'Kết nối ECU để đọc mã lỗi.';
    }
    render();
    const off = [store.on('dtc', render), store.on('link', render)];
    return () => off.forEach((f) => f());
  },
};
