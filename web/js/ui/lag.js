// lag.js - trang đo độ trễ: so các đường truyền và hai cách mã hóa bằng số đo thật trên máy người dùng.
import { h, fill, badge } from './dom.js';

const KEY = 'moto.lag';
const load = () => { try { return JSON.parse(localStorage.getItem(KEY) || '[]'); } catch { return []; } };
const ms = (v) => (v == null ? '--' : v < 10 ? v.toFixed(1) : v.toFixed(0));
const num = (v, d = 1) => (v == null ? '--' : v.toFixed(d));

export const lagPage = {
  id: 'lag', label: 'Độ trễ', hidden: true,
  mount(root, ctx) {
    const { session, store } = ctx;
    const wrap = h('div', { class: 'wrap narrow stack' });
    root.append(wrap);
    const cells = h('div', { class: 'lag-grid' }), tableBox = h('div'), controls = h('div', { class: 'card stack' });
    const live = () => session.state === 'ready' || session.state === 'stalled';
    const codec = () => (store.hello?.codecs?.includes('bin1') && session.codecPref === 'bin1' ? 'bin1' : 'jsonl');

    const cell = (label, value, unit, note) => h('div', { class: 'stat' }, h('span', null, label), h('b', null, value), h('small', null, unit), note ? h('div', { class: 'hint' }, note) : null);

    function paint() {
      const s = session.meter.summary();
      fill(cells,
        cell('Số tới màn hình', ms(s.delay), 'ms', `95%: ${ms(s.delay95)} ms`),
        cell('Đi và về', ms(s.rtt), 'ms', `nhanh nhất ${ms(s.rttMin)} ms`),
        cell('Nhịp cập nhật', num(s.hz), 'lần/s', `rung ${ms(s.jitter)} ms`),
        cell('Một khung', num(s.frame, 0), 'byte', s.hz && s.frame ? `${(s.hz * s.frame / 1024).toFixed(1)} KB/s` : ''));
    }

    function paintControls() {
      if (!live()) {
        fill(controls, h('div', { class: 'row' }, badge('wave'), h('div', { class: 'grow' }, h('b', null, 'Chưa nối thiết bị'), h('div', { class: 'hint' }, 'Nối bằng một đường bất kỳ rồi quay lại đây.')),
          h('button', { class: 'btn primary', onclick: () => ctx.go('connect') }, 'Kết nối')));
        return;
      }
      const binOk = !!store.hello?.codecs?.includes('bin1');
      const seg = (current, options, set) => h('div', { class: 'seg' }, options.map(([v, label, off]) => h('button', { type: 'button', disabled: off, 'aria-pressed': String(current === v), onclick: () => { set(v); session.meter.reset(); paintControls(); paint(); } }, label)));
      fill(controls,
        h('div', { class: 'set-row' }, h('div', null, h('b', null, 'Đường truyền'), h('div', { class: 'hint' }, session.name || '')), h('span', { class: 'tag hot' }, session.transportId || '')),
        h('div', { class: 'set-row' }, h('b', null, 'Mã hóa'), seg(codec(), [['bin1', 'Nhị phân', !binOk], ['jsonl', 'JSON']], (v) => session.setCodec(v))),
        h('div', { class: 'set-row' }, h('b', null, 'Tần số yêu cầu'), seg(session.hz, [[5, '5 Hz'], [10, '10 Hz'], [20, '20 Hz']], (v) => { store.set('hz', v); session.setRate(v); })),
        h('button', { class: 'btn primary block', onclick: record }, 'Ghi kết quả vào bảng'),
        h('div', { class: 'hint' }, 'Chờ khoảng 10 giây sau khi đổi rồi hãy ghi. ECU phải đang nối thì mới có nhịp cập nhật.'));
    }

    function record() {
      const s = session.meter.summary();
      if (!s.frames) { ctx.toast('Chưa có khung số liệu nào để đo', true); return; }
      const row = { at: Date.now(), via: session.transportId, codec: codec(), hz: session.hz, sim: !!(store.hello?.sim || store.link?.sim), delay: s.delay, delay95: s.delay95, rtt: s.rtt, rate: s.hz, frame: s.frame };
      localStorage.setItem(KEY, JSON.stringify([row, ...load()].slice(0, 30)));
      paintTable();
    }

    function paintTable() {
      const rows = load();
      if (!rows.length) { fill(tableBox); return; }
      fill(tableBox, h('div', { class: 'card stack' }, h('h2', { class: 'h' }, 'Kết quả đã ghi'),
        h('div', { class: 'scrollx' }, h('table', { class: 'lag-table' },
          h('thead', null, h('tr', null, ['Đường', 'Mã', 'Yêu cầu', 'Trễ (ms)', 'Đi về', 'Nhịp', 'Byte'].map((t) => h('th', null, t)))),
          h('tbody', null, rows.map((r) => h('tr', null, h('td', null, r.via + (r.sim ? ' (mô phỏng)' : '')), h('td', null, r.codec), h('td', null, r.hz + ' Hz'),
            h('td', null, `${ms(r.delay)} / ${ms(r.delay95)}`), h('td', null, ms(r.rtt)), h('td', null, num(r.rate)), h('td', null, num(r.frame, 0))))))),
        h('button', { class: 'btn', onclick: () => { localStorage.removeItem(KEY); paintTable(); } }, 'Xóa bảng')));
    }

    fill(wrap, h('div', { class: 'card' }, h('h2', { class: 'h' }, 'Độ trễ đang đo'), cells,
      h('div', { class: 'hint' }, '"Số tới màn hình" tính từ lúc thiết bị có số mới tới lúc trang nhận được. Chưa gồm thời gian hỏi ECU trên dây K-line và thời gian màn hình vẽ.')), controls, tableBox);
    session.meter.reset();          // chỉ tính các khung từ lúc mở trang
    paint(); paintControls(); paintTable();
    const timer = setInterval(paint, 500);
    const off = [session.on('state', paintControls), store.on('hello', paintControls)];
    return () => { clearInterval(timer); off.forEach((f) => f()); };
  },
};
