// settings.js - cài đặt người dùng (lưu trong trình duyệt) và phần "Giới thiệu".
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
    const rowOf = (title, sub, control) => h('div', { class: 'row', style: 'padding:10px 0;border-top:1px solid var(--border)' },
      h('div', { class: 'grow' }, h('div', null, title), sub ? h('div', { class: 'hint' }, sub) : null), control);
    const wl = h('input', { type: 'checkbox', checked: store.settings.wakeLock, onchange: (e) => { store.set('wakeLock', e.target.checked); ctx.updateWakeLock(); } });
    root.append(h('div', { class: 'wrap stack' },
      h('div', { class: 'card' }, h('h2', { class: 'h' }, 'Hiển thị'),
        rowOf('Đơn vị nhiệt độ', null, seg('fahrenheit', [[false, '°C'], [true, '°F']])),
        rowOf('Giao diện', 'Sáng dễ đọc hơn ngoài nắng', seg('theme', [['dark', 'Tối'], ['light', 'Sáng']])),
        rowOf('Giữ màn hình sáng', 'Khi đang kết nối với thiết bị', wl)),
      h('div', { class: 'card' }, h('h2', { class: 'h' }, 'Truyền dữ liệu'),
        rowOf('Tần số cập nhật', 'Cao hơn mượt hơn nhưng tốn pin điện thoại', seg('hz', [[5, '5 Hz'], [10, '10 Hz'], [20, '20 Hz']]))),
      h('div', { class: 'card' }, h('h2', { class: 'h' }, 'Phiên bản'),
        h('div', { class: 'kv' },
          h('dt', null, 'Trang web'), h('dd', null, 'web/0.1'), h('dt', null, 'Giao thức'), h('dd', null, 'v1 (JSON theo dòng)'),
          h('dt', null, 'Thiết bị'), h('dd', null, store.hello ? `${store.hello.dev} ${store.hello.fw}` : '-'),
          h('dt', null, 'Đường truyền'), h('dd', null, session.name || '-'),
          h('dt', null, 'Độ trễ'), h('dd', null, session.rtt != null ? session.rtt.toFixed(0) + ' ms' : '-'))),
      h('div', { class: 'hint' }, 'Dữ liệu của bạn chỉ nằm trên máy này. Chưa có chức năng gửi dữ liệu lên máy chủ.')));
    return () => { };
  },
};
