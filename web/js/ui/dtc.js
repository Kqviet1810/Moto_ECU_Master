// dtc.js - trang Mã lỗi. Chỉ ĐỌC; việc xóa mã lỗi bị chặn từ firmware (SafetyPolicy) nên ở đây không có nút xóa.
// Mô tả từng mã nằm ở knowledge/dtc.json. Chưa có mô tả thì nói thẳng là chưa có.
import { h, fill, badge } from './dom.js';
import { loadKb } from './kb.js';

export const blinkText = (code) => {
  const main = parseInt(code, 10);
  if (!(main > 0)) return '';
  const long = Math.floor(main / 10), short = main % 10;
  return 'Đèn FI nháy: ' + [long && `${long} lần dài`, short && `${short} lần ngắn`].filter(Boolean).join(' và ');
};

export const dtcPage = {
  id: 'dtc', label: 'Mã lỗi', icon: 'warn',
  mount(root, ctx) {
    const { store, session, vehicles } = ctx;
    const summary = h('div', { class: 'card row' }), cur = h('div'), sto = h('div');
    const reread = h('button', { class: 'btn primary', onclick: () => session.command('dtc_read') }, 'Đọc lại');
    const lists = h('div', { class: 'two' },
      h('div', { class: 'card' }, h('h3', { class: 'h' }, 'Đang có'), cur),
      h('div', { class: 'card' }, h('h3', { class: 'h' }, 'Đã lưu'), sto));
    const lookup = h('div', { class: 'card' });
    root.append(h('div', { class: 'wrap stack' }, summary, lists,
      h('div', { class: 'row' }, h('a', { class: 'btn grow', href: '#/report' }, 'Tạo báo cáo cho thợ')),
      lookup,
      h('div', { class: 'hint' }, 'Mã dạng chính-phụ theo ECU Honda. Chỉ đọc, thiết bị không xóa được mã lỗi. Trước khi thay phụ tùng, kiểm tra giắc cắm và dây của cảm biến liên quan.')));

    let kb = { codes: {}, sources: {}, models: {} };
    const item = (c, tone) => {
      const x = kb.codes[c], model = vehicles.active()?.model, extra = kb.models?.[model]?.[c];
      return h('details', { class: 'dtc-item' },
        h('summary', null, badge('warn', tone), h('div', { class: 'grow' }, h('div', { class: 'dtc-code' }, c), h('div', { class: 'hint' }, x?.name || 'Chưa có mô tả trong kho kiến thức'))),
        h('div', { class: 'dtc-more' },
          x?.effect ? h('div', null, h('b', null, 'Biểu hiện: '), x.effect, h('span', { class: 'dim small' }, ' (theo sách dòng Honda khác, để tham khảo)')) : null,
          extra ? h('div', null, extra) : null,
          h('div', null, blinkText(c)),
          x ? h('div', { class: 'srcs' }, h('span', { class: 'dim small' }, 'Nguồn:'), x.src.map((s) => kb.sources[s]
            ? h('a', { class: 'src', href: kb.sources[s].url, target: '_blank', rel: 'noopener noreferrer' }, kb.sources[s].title) : null)) : null));
    };
    const list = (el, arr, tone) => {
      if (!arr.length) { fill(el, h('div', { class: 'row' }, badge('check', 'good'), h('span', { class: 'muted' }, 'Không có mã lỗi'))); return; }
      fill(el, arr.map((c) => item(c, tone)));
    };

    let q = '';
    const results = h('div');
    const paintLookup = () => {
      const keys = Object.keys(kb.codes).filter((c) => !q || c === q || c.startsWith(q + '-') || kb.codes[c].name.toLowerCase().includes(q));
      fill(results, keys.length ? keys.map((c) => item(c, '')) : h('div', { class: 'hint' }, 'Không tìm thấy mã này.'));
    };
    fill(lookup, h('details', { class: 'fold' }, h('summary', null, 'Tra cứu mã lỗi'),
      h('div', { class: 'field' }, h('input', { type: 'search', placeholder: 'Nhập mã (ví dụ 8) hoặc tên cảm biến', 'aria-label': 'Tra cứu mã lỗi', oninput: (e) => { q = e.target.value.trim().toLowerCase(); paintLookup(); } })),
      results));

    function render() {
      const d = store.dtc, live = store.link?.state === 'connected', read = !!d?.read && live;
      reread.disabled = !live;
      const n = read ? d.cur.length : 0;
      fill(summary, badge(!read ? 'chip' : n ? 'warn' : 'check', !read ? '' : n ? 'bad' : 'good'),
        h('div', { class: 'grow' }, h('b', null, !read ? 'Chưa đọc mã lỗi' : n ? `${n} mã lỗi đang có` : 'Không có lỗi đang hoạt động'),
          h('div', { class: 'hint' }, !live ? 'Kết nối ECU để đọc.' : read ? `${d.sto.length} mã đã lưu trong ECU` : 'Bấm Đọc lại.')), reread);
      lists.hidden = !read;
      if (read) { list(cur, d.cur, 'bad'); list(sto, d.sto, 'warn'); }
    }
    render();
    let alive = true;
    loadKb('dtc').then((x) => { kb = x; if (alive) { render(); paintLookup(); } }).catch(() => { });
    const off = [store.on('dtc', render), store.on('link', render), vehicles.on('change', render)];
    return () => { alive = false; off.forEach((f) => f()); };
  },
};
