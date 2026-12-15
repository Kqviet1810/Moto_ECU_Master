// connect.js - màn hình chọn cách kết nối. Tự kiểm tra trình duyệt hỗ trợ gì; cái nào không dùng được thì nói rõ vì sao.
import { h, clear } from './dom.js';
import { transports } from '../transports/index.js';
import { WebSocketTransport } from '../transports/websocket.js';
import { SIM_SCENARIOS } from '../transports/sim.js';

export const connectPage = {
  id: 'connect', label: 'Kết nối', hidden: true,
  mount(root, ctx) {
    const { session } = ctx;
    const wrap = h('div', { class: 'wrap stack' });
    root.append(wrap);
    const state = { wsUrl: localStorage.getItem('moto.wsurl') || WebSocketTransport.defaultUrl(), scenario: 'normal', file: null };

    function render() {
      clear(wrap);
      const live = session.state !== 'idle' && session.state !== 'closed';
      wrap.append(h('div', { class: 'card' },
        h('h2', { class: 'h' }, 'Kết nối với thiết bị'),
        h('div', { class: 'hint' }, live
          ? `Đang nối: ${session.name || ''}. Muốn đổi cách nối, ngắt kết nối trước.`
          : 'Chọn một cách nối. Cách nào trình duyệt này không hỗ trợ sẽ bị làm mờ và có ghi lý do.')));
      if (live) wrap.append(h('button', { class: 'btn block danger', onclick: () => session.disconnect() }, 'Ngắt kết nối'));

      const list = h('div', { class: 'conn-list' });
      const best = transports().find((T) => ['serial', 'ble'].includes(T.id) && T.supported().ok);
      for (const T of transports()) {
        const sup = T.supported();
        const card = h('div', { class: 'card conn' + (sup.ok ? '' : ' off') });
        card.append(h('div', { class: 'conn-head' },
          h('span', { class: 'conn-title' }, T.label),
          T.badge ? h('span', { class: 'tag' + (T === best ? ' hot' : '') }, T.badge) : null));
        card.append(h('div', { class: 'hint' }, T.summary));
        if (!sup.ok) card.append(h('div', { class: 'conn-why' }, sup.why));
        if (sup.ok && T.id === 'ws') {
          const inp = h('input', { type: 'text', value: state.wsUrl, inputmode: 'url', autocapitalize: 'off', spellcheck: 'false', 'aria-label': 'Địa chỉ WebSocket',
            oninput: (e) => { state.wsUrl = e.target.value.trim(); } });
          card.append(h('div', { class: 'field' }, h('label', null, 'Địa chỉ thiết bị'), inp));
          const w = WebSocketTransport.blockedReason(state.wsUrl);
          if (w) card.append(h('div', { class: 'conn-why' }, w));
        }
        if (sup.ok && T.id === 'sim') {
          card.append(h('div', { class: 'field' }, h('label', null, 'Tình huống'),
            h('select', { onchange: (e) => { state.scenario = e.target.value; } },
              Object.entries(SIM_SCENARIOS).map(([k, v]) => h('option', { value: k, selected: k === state.scenario }, v)))));
        }
        if (sup.ok && T.id === 'replay') {
          card.append(h('div', { class: 'field' }, h('label', null, 'Tệp .jsonl'),
            h('input', { type: 'file', accept: '.jsonl,.json,.txt,.log', onchange: async (e) => {
              const f = e.target.files[0]; if (f) state.file = { name: f.name, text: await f.text() };
            } })));
        }
        const go = h('button', { class: 'btn' + (T === best ? ' primary' : ''), disabled: !sup.ok || live,
          onclick: () => start(T) }, 'Kết nối');
        card.append(go);
        list.append(card);
      }
      wrap.append(list);
      wrap.append(h('div', { class: 'card hint' },
        'Gợi ý: trên máy tính dùng cáp USB; trên Android dùng Bluetooth hoặc cáp; trên iPhone mở trang bằng trình duyệt Bluefy rồi chọn Bluetooth. ',
        'Kết nối qua USB hoặc Bluetooth không cần đổi WiFi.'));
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
