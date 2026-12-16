// connect.js - màn hình chọn cách kết nối. Tự kiểm tra trình duyệt hỗ trợ gì; cái nào không dùng được thì nói rõ vì sao.
import { h, fill, icon, badge } from './dom.js';
import { transports } from '../transports/index.js';
import { WebSocketTransport } from '../transports/websocket.js';
import { SimTransport, SIM_SCENARIOS } from '../transports/sim.js';

const ICON = { serial: 'usb', webusb: 'usb', ble: 'bluetooth', ws: 'wifi', sim: 'play', replay: 'file' };

export const connectPage = {
  id: 'connect', label: 'Kết nối', hidden: true,
  mount(root, ctx) {
    const { session } = ctx;
    const wrap = h('div', { class: 'wrap stack' });
    root.append(wrap);
    const state = { wsUrl: localStorage.getItem('moto.wsurl') || WebSocketTransport.defaultUrl(), scenario: 'normal', file: null };

    function render() {
      const live = session.state !== 'idle' && session.state !== 'closed';
      const best = transports().find((T) => ['serial', 'ble'].includes(T.id) && T.supported().ok);

      const top = live
        ? h('div', { class: 'card row' }, badge('check', 'good'),
          h('div', { class: 'grow' }, h('b', null, 'Đang nối'), h('div', { class: 'hint' }, session.name || '')),
          h('button', { class: 'btn danger', onclick: () => session.disconnect() }, 'Ngắt'))
        : h('div', { class: 'promo' }, h('h2', null, 'Chưa có thiết bị trong tay?'),
          h('p', null, 'Xem toàn bộ giao diện với dữ liệu mô phỏng.'),
          h('button', { class: 'btn', onclick: () => start(SimTransport) }, icon('play'), 'Dùng thử ngay'));

      const cards = transports().map((T) => {
        const sup = T.supported();
        const card = h('div', { class: 'card conn' + (sup.ok ? '' : ' off') },
          h('div', { class: 'row' }, badge(ICON[T.id] || 'link'),
            h('div', { class: 'grow' }, h('div', { class: 'conn-title' }, T.label),
              T.badge ? h('span', { class: 'tag' + (T === best ? ' hot' : '') }, T.badge) : null)),
          h('div', { class: 'hint extra' }, T.summary));
        if (!sup.ok) card.append(h('div', { class: 'conn-why' }, sup.why));
        if (sup.ok && T.id === 'ws') {
          card.append(h('div', { class: 'field extra' }, h('label', null, 'Địa chỉ thiết bị'),
            h('input', { type: 'text', value: state.wsUrl, inputmode: 'url', autocapitalize: 'off', spellcheck: 'false', 'aria-label': 'Địa chỉ WebSocket',
              oninput: (e) => { state.wsUrl = e.target.value.trim(); } })));
          const w = WebSocketTransport.blockedReason(state.wsUrl);
          if (w) card.append(h('div', { class: 'conn-why' }, w));
        }
        if (sup.ok && T.id === 'sim') {
          card.append(h('div', { class: 'field extra' }, h('label', null, 'Tình huống'),
            h('select', { onchange: (e) => { state.scenario = e.target.value; } },
              Object.entries(SIM_SCENARIOS).map(([k, v]) => h('option', { value: k, selected: k === state.scenario }, v)))));
        }
        if (sup.ok && T.id === 'replay') {
          card.append(h('div', { class: 'field extra' }, h('label', null, 'Tệp .jsonl'),
            h('input', { type: 'file', accept: '.jsonl,.json,.txt,.log', onchange: async (e) => {
              const f = e.target.files[0]; if (f) state.file = { name: f.name, text: await f.text() };
            } })));
        }
        if (sup.ok) card.append(h('button', { class: 'btn block' + (T === best ? ' primary' : ''), disabled: live, onclick: () => start(T) }, 'Kết nối'));
        return card;
      });

      fill(wrap, top, h('h2', { class: 'h' }, 'Cách kết nối'), h('div', { class: 'conn-list' }, cards),
        h('div', { class: 'hint' }, 'Trên máy tính dùng cáp USB; trên Android dùng Bluetooth hoặc cáp; trên iPhone mở trang bằng trình duyệt Bluefy rồi chọn Bluetooth. USB và Bluetooth không cần đổi WiFi.'));
    }

    function start(T) {
      const opts = {};
      if (T.id === 'ws') { opts.url = state.wsUrl; localStorage.setItem('moto.wsurl', state.wsUrl); }
      if (T.id === 'sim') opts.scenario = state.scenario;
      if (T.id === 'replay') {
        if (!state.file) { ctx.toast('Chọn tệp trước', true); return; }
        Object.assign(opts, state.file);
      }
      ctx.connect(T, opts);
    }

    render();
    const off = [session.on('state', render)];
    return () => off.forEach((f) => f());
  },
};
