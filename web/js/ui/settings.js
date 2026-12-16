// settings.js - cài đặt người dùng (lưu trong trình duyệt), ngưỡng cảnh báo, cài lên điện thoại và thông tin phiên bản.
import { h, fill, icon } from './dom.js';
import { METRICS, LIMIT_METRICS, metricInfo } from '../core/metrics.js';
import { unlockSound, beep, buzz } from './sound.js';
import { canPrompt, installed, promptInstall, howTo, onInstallChange } from './install.js';

export const WEB_VERSION = 'web/0.4';
const PUBLIC_URL = 'https://kqviet1810.github.io/Moto_ECU_Master/';

// Mỗi chỉ số hiện đúng loại ngưỡng có ý nghĩa với nó.
const FIELDS = { ect: ['warnFrom', 'badFrom'], batt: ['warnBelow', 'badBelow'], rpm: ['warnFrom', 'badFrom'], speed: ['warnFrom', 'badFrom'], iat: ['warnFrom', 'badFrom'] };
const FIELD_NAME = { warnFrom: 'Cảnh báo từ', badFrom: 'Nguy hiểm từ', warnBelow: 'Cảnh báo dưới', badBelow: 'Nguy hiểm dưới' };

export const settingsPage = {
  id: 'settings', label: 'Cài đặt', hidden: true,
  mount(root, ctx) {
    const { store, session, recorder } = ctx;
    const seg = (key, opts) => {
      const el = h('div', { class: 'seg' }, opts.map(([val, label]) => h('button', { type: 'button', 'aria-pressed': String(store.settings[key] === val),
        onclick: () => { store.set(key, val); [...el.children].forEach((b, i) => b.setAttribute('aria-pressed', String(opts[i][0] === store.settings[key]))); if (key === 'hz') session.setRate(val); if (key === 'theme') ctx.applyTheme(); } }, label)));
      return el;
    };
    const rowOf = (title, sub, control) => h('div', { class: 'set-row' },
      h('div', null, h('div', { style: 'font-weight:600' }, title), sub ? h('div', { class: 'hint' }, sub) : null), control);
    const sw = (key, label, after) => h('input', { type: 'checkbox', class: 'switch', 'aria-label': label, checked: store.settings[key],
      onchange: (e) => { store.set(key, e.target.checked); after?.(e.target.checked); } });

    // ---- ngưỡng ----
    const limitsBox = h('div');
    function paintLimits() {
      fill(limitsBox, LIMIT_METRICS.map((id) => {
        const m = metricInfo(id);
        return h('div', { class: 'limit' }, h('b', null, `${m.name} (${m.unit})`), h('div', { class: 'limit-fields' }, FIELDS[id].map((f) =>
          h('label', { class: 'field' }, h('span', { class: 'dim small' }, FIELD_NAME[f]),
            h('input', { type: 'number', step: 'any', inputmode: 'decimal', value: m[f] ?? '', placeholder: 'tắt',
              onchange: (e) => {
                const all = { ...store.settings.limits };
                const raw = e.target.value.trim(), v = raw === '' ? null : Number(raw);
                if (v !== null && !Number.isFinite(v)) return;
                all[id] = { ...all[id], [f]: v };
                store.set('limits', all);
              } })))));
      }));
    }
    paintLimits();

    // ---- cài đặt như ứng dụng ----
    const installBox = h('div', { class: 'stack' });
    function paintInstall() {
      const here = location.hostname.endsWith('github.io') || location.protocol !== 'https:' ? PUBLIC_URL : location.origin + location.pathname;
      fill(installBox,
        installed() ? h('div', { class: 'hint' }, 'Đang chạy như một ứng dụng đã cài.')
          : canPrompt() ? h('button', { class: 'btn primary block', onclick: promptInstall }, icon('download'), 'Cài lên máy này')
            : h('div', { class: 'hint' }, howTo()),
        here === PUBLIC_URL ? h('div', { class: 'qr' }, h('img', { src: 'icons/qr.svg', alt: 'Mã QR mở trang trên điện thoại', width: '160', height: '160' }),
          h('div', { class: 'hint' }, 'Quét bằng điện thoại để mở trang:'), h('a', { href: PUBLIC_URL, class: 'small' }, PUBLIC_URL)) : null);
    }
    paintInstall();

    const sessions = h('div', { class: 'hint' });
    const paintSessions = async () => { const n = (await recorder.list()).length; sessions.textContent = `${n} phiên đang lưu`; };
    paintSessions();

    root.append(h('div', { class: 'wrap two' },
      h('div', { class: 'stack' },
        h('div', { class: 'card' }, h('h2', { class: 'h' }, 'Hiển thị'),
          rowOf('Giao diện', 'Sáng dễ đọc ngoài nắng', seg('theme', [['light', 'Sáng'], ['dark', 'Tối']])),
          rowOf('Đơn vị nhiệt độ', null, seg('fahrenheit', [[false, '°C'], [true, '°F']])),
          rowOf('Giữ màn hình sáng', 'Khi đang nối thiết bị', sw('wakeLock', 'Giữ màn hình sáng', () => ctx.updateWakeLock()))),
        h('div', { class: 'card' }, h('h2', { class: 'h' }, 'Cảnh báo'),
          rowOf('Tiếng báo', 'Kêu khi vượt ngưỡng', sw('sound', 'Tiếng báo', (on) => { if (on) unlockSound(); })),
          rowOf('Rung', 'Máy không hỗ trợ rung thì bỏ qua', sw('vibrate', 'Rung')),
          h('div', { class: 'row', style: 'margin:8px 0 4px' },
            h('button', { class: 'btn grow', onclick: () => { unlockSound(); setTimeout(() => beep('warn'), 60); if (store.settings.vibrate) buzz('warn'); } }, 'Thử tiếng cảnh báo'),
            h('button', { class: 'btn grow', onclick: () => { unlockSound(); setTimeout(() => beep('bad'), 60); if (store.settings.vibrate) buzz('bad'); } }, 'Thử tiếng nguy hiểm')),
          h('div', { class: 'hint' }, 'Ngưỡng nhiệt độ tính theo °C. Để trống ô nào là tắt ngưỡng đó. Đây là ngưỡng của trang này, không đổi gì trong ECU.'),
          limitsBox,
          h('button', { class: 'btn', style: 'margin-top:12px', onclick: () => { store.set('limits', {}); paintLimits(); } }, 'Về ngưỡng mặc định'))),
      h('div', { class: 'stack' },
        h('div', { class: 'card stack' }, h('h2', { class: 'h' }, 'Thiết bị và đường truyền'),
          h('a', { class: 'btn block', href: '#/pair' }, icon('link'), 'Ghép nối bằng mã QR'),
          h('a', { class: 'btn block', href: '#/device' }, icon('chip'), 'WiFi, Bluetooth, USB của thiết bị'),
          h('a', { class: 'btn block', href: '#/lag' }, icon('wave'), 'Đo độ trễ')),
        h('div', { class: 'card' }, h('h2', { class: 'h' }, 'Cài lên điện thoại'), installBox),
        h('div', { class: 'card' }, h('h2', { class: 'h' }, 'Truyền dữ liệu'),
          rowOf('Tần số cập nhật', 'Cao hơn thì mượt hơn, tốn pin hơn', seg('hz', [[5, '5 Hz'], [10, '10 Hz'], [20, '20 Hz']]))),
        h('div', { class: 'card' }, h('h2', { class: 'h' }, 'Phiên đo'),
          rowOf('Tự lưu phiên đo', 'Lưu trên máy này khi ECU gửi số liệu', sw('autoSave', 'Tự lưu phiên đo')), sessions,
          h('a', { class: 'btn', style: 'margin-top:10px', href: '#/history' }, 'Mở Lịch sử')),
        h('div', { class: 'card' }, h('h2', { class: 'h' }, 'Phiên bản'),
          h('dl', { class: 'kv' },
            h('dt', null, 'Trang web'), h('dd', null, WEB_VERSION), h('dt', null, 'Giao thức'), h('dd', null, 'v1 (nhị phân hoặc JSON)'),
            h('dt', null, 'Thiết bị'), h('dd', null, store.hello ? `${store.hello.dev} ${store.hello.fw}` : '-'),
            h('dt', null, 'Đường truyền'), h('dd', null, session.name || '-'))),
        h('div', { class: 'hint' }, 'Dữ liệu chỉ nằm trên máy này. Chưa có chức năng gửi lên máy chủ.'))));
    return onInstallChange(paintInstall);
  },
};
