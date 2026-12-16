// settings.js - cài đặt người dùng (lưu trong trình duyệt) và phần thông tin phiên bản.
import { h } from './dom.js';

export const settingsPage = {
  id: 'settings', label: 'Cài đặt', hidden: true,
  mount(root, ctx) {
    const { store, session } = ctx;
    const seg = (key, opts) => {
      const el = h('div', { class: 'seg' }, opts.map(([val, label]) => h('button', { type: 'button', 'aria-pressed': String(store.settings[key] === val),
        onclick: () => { store.set(key, val); [...el.children].forEach((b, i) => b.setAttribute('aria-pressed', String(opts[i][0] === store.settings[key]))); if (key === 'hz') session.setRate(val); if (key === 'theme') ctx.applyTheme(); } }, label)));
      return el;
    };
    const rowOf = (title, sub, control) => h('div', { class: 'set-row' },
      h('div', null, h('div', { style: 'font-weight:600' }, title), sub ? h('div', { class: 'hint' }, sub) : null), control);
    const wl = h('input', { type: 'checkbox', class: 'switch', 'aria-label': 'Giữ màn hình sáng', checked: store.settings.wakeLock,
      onchange: (e) => { store.set('wakeLock', e.target.checked); ctx.updateWakeLock(); } });
    root.append(h('div', { class: 'wrap two' },
      h('div', { class: 'card' }, h('h2', { class: 'h' }, 'Hiển thị'),
        rowOf('Giao diện', 'Sáng dễ đọc ngoài nắng', seg('theme', [['light', 'Sáng'], ['dark', 'Tối']])),
        rowOf('Đơn vị nhiệt độ', null, seg('fahrenheit', [[false, '°C'], [true, '°F']])),
        rowOf('Giữ màn hình sáng', 'Khi đang nối thiết bị', wl)),
      h('div', { class: 'stack' },
        h('div', { class: 'card' }, h('h2', { class: 'h' }, 'Truyền dữ liệu'),
          rowOf('Tần số cập nhật', 'Cao hơn thì mượt hơn, tốn pin hơn', seg('hz', [[5, '5 Hz'], [10, '10 Hz'], [20, '20 Hz']]))),
        h('div', { class: 'card' }, h('h2', { class: 'h' }, 'Phiên bản'),
          h('dl', { class: 'kv' },
            h('dt', null, 'Trang web'), h('dd', null, 'web/0.2'), h('dt', null, 'Giao thức'), h('dd', null, 'v1 (JSON theo dòng)'),
            h('dt', null, 'Thiết bị'), h('dd', null, store.hello ? `${store.hello.dev} ${store.hello.fw}` : '-'),
            h('dt', null, 'Đường truyền'), h('dd', null, session.name || '-'))),
        h('div', { class: 'hint' }, 'Dữ liệu chỉ nằm trên máy này. Chưa có chức năng gửi lên máy chủ.'))));
    return () => { };
  },
};
