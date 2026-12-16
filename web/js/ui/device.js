// device.js - cài đặt liên lạc của thiết bị (Bluetooth, WiFi, USB), mã QR để in, và bộ nhớ đang dùng.
import { h, fill, icon, badge } from './dom.js';
import { pairingUrl, wifiQrText } from '../core/pairing.js';
import { qrFigure } from './qrview.js';

const kb = (b) => `${Math.round((b || 0) / 1024)} KB`;

export const devicePage = {
  id: 'device', label: 'Thiết bị', hidden: true,
  mount(root, ctx) {
    const { session } = ctx;
    const wrap = h('div', { class: 'wrap two' }), form = h('div', { class: 'stack no-print' }), side = h('div', { class: 'stack' });
    root.append(wrap);
    let cfg = null, stat = null, draft = {}, timer = null;
    const live = () => session.state === 'ready' || session.state === 'stalled';

    const seg = (key, options) => {
      const el = h('div', { class: 'seg' }, options.map(([val, label]) => h('button', { type: 'button', 'aria-pressed': String((draft[key] ?? cfg[key]) === val),
        onclick: () => { draft[key] = val; renderForm(); } }, label)));
      return el;
    };
    const row = (title, sub, control) => h('div', { class: 'set-row' }, h('div', null, h('div', { style: 'font-weight:600' }, title), sub ? h('div', { class: 'hint' }, sub) : null), control);

    function save() {
      if (draft.pass && draft.pass.length < 8) { ctx.toast('Mật khẩu WiFi phải từ 8 ký tự', true); return; }
      if (!confirm('Lưu cấu hình và khởi động lại thiết bị?')) return;
      session.setConfig({ ...draft, reboot: true });
      ctx.toast('Đã gửi. Thiết bị đang khởi động lại...');
      draft = {};
    }

    function renderForm() {
      const wifi = draft.wifi ?? cfg.wifi, usb = draft.usb ?? cfg.usb;
      fill(form,
        h('div', { class: 'card stack' }, h('h2', { class: 'h' }, 'Cách thiết bị phát'),
          row('Bluetooth', 'Android, máy tính, Bluefy trên iPhone', seg('ble', [[true, 'Bật'], [false, 'Tắt']])),
          row('WiFi', wifi === 'ap' ? 'Thiết bị tự phát WiFi riêng' : wifi === 'sta' ? 'Vào WiFi nhà hoặc điểm phát của điện thoại' : 'Tắt (đỡ tốn điện nhất)',
            seg('wifi', [['off', 'Tắt'], ['ap', 'Tự phát'], ['sta', 'WiFi nhà']])),
          wifi === 'sta' ? h('div', { class: 'stack' },
            h('label', { class: 'field' }, h('span', { class: 'dim small' }, 'Tên WiFi (2,4 GHz)'),
              h('input', { type: 'text', value: draft.ssid ?? cfg.ssid ?? '', maxlength: '32', autocapitalize: 'off', spellcheck: 'false', oninput: (e) => { draft.ssid = e.target.value; } })),
            h('label', { class: 'field' }, h('span', { class: 'dim small' }, cfg.pass_set ? 'Mật khẩu (để trống = giữ mật khẩu cũ)' : 'Mật khẩu'),
              h('input', { type: 'password', value: draft.pass ?? '', maxlength: '64', autocomplete: 'off', oninput: (e) => { if (e.target.value) draft.pass = e.target.value; else delete draft.pass; } })),
            h('div', { class: 'hint' }, 'iPhone làm điểm phát: bật "Tối đa hóa khả năng tương thích" để thiết bị thấy được.')) : null,
          row('Cổng USB-C', usb === 'net' ? 'Máy cắm dây thấy một card mạng: mở http://192.168.7.1' : usb === 'midi' ? 'Giả làm thiết bị MIDI' : 'Cổng nối tiếp (nạp code bình thường)',
            seg('usb', [['serial', 'Serial'], ['net', 'Mạng'], ['midi', 'MIDI']])),
          h('button', { class: 'btn primary block', disabled: !Object.keys(draft).length, onclick: save }, 'Lưu và khởi động lại'),
          h('div', { class: 'hint' }, 'Nhập tên và mật khẩu WiFi ở đây thì chúng đi thẳng tới thiết bị và lưu trong chip.')));
    }

    function renderSide() {
      const url = pairingUrl({ name: session.hello.name, key: cfg.key, apSsid: cfg.wifi === 'ap' ? cfg.ap_ssid : '', apPass: cfg.wifi === 'ap' ? cfg.ap_pass : '' });
      const local = cfg.ip ? `http://${cfg.ip}/#/pair/n=${session.hello.name}&k=${cfg.key}` : '';
      fill(side,
        cfg.key ? h('div', { class: 'card stack printable' }, h('h2', { class: 'h' }, 'Mã QR để dán lên hộp'),
          h('div', { class: 'qrrow' },
            qrFigure(url, 'Mở trang và ghép nối', 'Bluetooth / cáp USB'),
            cfg.wifi === 'ap' ? qrFigure(wifiQrText(cfg.ap_ssid, cfg.ap_pass), 'Vào WiFi thiết bị', cfg.ap_ssid) : null,
            local ? qrFigure(local, 'Trang trên thiết bị', cfg.ip) : null),
          h('div', { class: 'hint' }, `${session.hello.name} · mã ${cfg.key}. Ai có mã này là điều khiển được việc đọc, đừng đăng ảnh mã lên mạng.`),
          h('button', { class: 'btn block', onclick: () => window.print() }, icon('download'), 'In mã')) : null,
        h('div', { class: 'card no-print' }, h('h2', { class: 'h' }, 'Bộ nhớ'),
          stat ? h('dl', { class: 'kv' },
            h('dt', null, 'RAM trong còn trống'), h('dd', null, kb(stat.heap)),
            h('dt', null, 'Mức thấp nhất từng gặp'), h('dd', null, kb(stat.heap_min)),
            h('dt', null, 'Khối liền lớn nhất'), h('dd', null, kb(stat.heap_big)),
            h('dt', null, 'PSRAM còn trống'), h('dd', null, `${kb(stat.psram)} / ${kb(stat.psram_total)}`),
            h('dt', null, 'Đang xem'), h('dd', null, `${stat.clients} máy`),
            h('dt', null, 'Đã chạy'), h('dd', null, `${Math.floor(stat.uptime / 60)} phút`)) : h('div', { class: 'hint' }, 'Đang hỏi...')));
    }

    function render() {
      const ok = live() && session.canConfigure;
      if (!ok || !cfg) {
        fill(wrap, h('div', { class: 'card empty full' }, badge('gear'),
          h('h2', { class: 'h' }, !live() ? 'Chưa nối thiết bị' : !session.canConfigure ? 'Thiết bị này không có phần cấu hình' : session.authed ? 'Đang đọc cấu hình...' : 'Cần mã ghép nối'),
          !live() ? h('button', { class: 'btn primary', onclick: () => ctx.go('connect') }, 'Kết nối') : null));
        return;
      }
      fill(wrap, form, side);
      renderForm(); renderSide();
    }

    const ask = () => { if (live() && session.canConfigure) { if (!cfg) session.getConfig(); session.getStat(); } };
    const off = [
      session.on('cfg', (m) => { cfg = m; draft = {}; render(); }),
      session.on('stat', (m) => { stat = m; if (cfg && live()) renderSide(); }),
      session.on('state', (s) => { if (s !== 'ready' && s !== 'stalled') cfg = null; render(); ask(); }),
      session.on('auth', () => { render(); ask(); }),
    ];
    render(); ask();
    timer = setInterval(() => { if (live() && session.canConfigure) { if (!cfg) session.getConfig(); session.getStat(); } }, 4000);
    return () => { clearInterval(timer); off.forEach((f) => f()); };
  },
};
