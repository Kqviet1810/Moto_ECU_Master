// big.js - chế độ số lớn: 1 đến 4 con số chiếm cả màn hình, đọc được từ xa khi đứng cạnh xe.
import { isSimData } from '../core/protocol.js';
import { h, fill } from './dom.js';
import { metricInfo, level, fmt, unitOf } from '../core/metrics.js';
import { TILE_IDS } from '../core/layout.js';
import { openSheet, closeSheet } from './sheet.js';

export const bigPage = {
  id: 'big', label: 'Số lớn', hidden: true,
  mount(root, ctx) {
    const { store, session } = ctx;
    const grid = h('div', { class: 'big-grid' });
    const status = h('span', { class: 'tag warn', hidden: true });
    let cells = [];
    const chosen = () => store.settings.big.filter((id) => TILE_IDS.includes(id)).slice(0, 4);

    function build() {
      const ids = chosen();
      cells = (ids.length ? ids : ['rpm']).map((id) => {
        const value = h('b', null, '--'), unit = h('small');
        return { id, value, unit, el: h('div', { class: 'big-cell' }, h('span', null, metricInfo(id).name), value, unit) };
      });
      grid.dataset.n = String(cells.length);
      fill(grid, cells.map((c) => c.el));
      draw();
    }
    function pick() {
      const list = h('div', { class: 'chips' });
      const paint = () => fill(list, TILE_IDS.map((id) => h('button', { class: 'lg', type: 'button', 'aria-pressed': String(chosen().includes(id)), style: '--c:var(--accent)',
        onclick: () => {
          let c = chosen();
          if (c.includes(id)) c = c.filter((x) => x !== id); else if (c.length < 4) c = [...c, id];
          if (c.length) { store.set('big', c); build(); paint(); }
        } }, h('i'), metricInfo(id).name)));
      paint();
      openSheet('Chọn số hiển thị (tối đa 4)', list);
    }
    function draw() {
      const F = store.settings.fahrenheit;
      for (const c of cells) {
        const x = store.latest[c.id], lv = x?.ok ? level(c.id, x.v) : 'none';
        c.el.className = 'big-cell ' + lv;
        c.value.textContent = fmt(c.id, x?.ok ? x.v : null, F);
        c.unit.textContent = unitOf(c.id, F) + (x?.ok && x.cand ? ' · chưa kiểm chứng' : '');
      }
      const on = session.state === 'ready';
      status.hidden = on && !isSimData(store.hello, store.link);
      status.textContent = !on ? (session.state === 'stalled' ? 'Mất tín hiệu, số đang là số cũ' : 'Chưa kết nối') : 'Dữ liệu mô phỏng';
      grid.classList.toggle('stale', !on);
    }
    root.append(h('div', { class: 'big' },
      h('div', { class: 'big-bar' }, status, h('div', { class: 'grow' }),
        h('button', { class: 'btn', onclick: pick }, 'Chọn số'),
        h('button', { class: 'btn', onclick: () => ctx.go('live') }, 'Thoát')),
      grid));
    document.body.classList.add('big-mode');
    build();
    let raf = 0;
    const kick = () => { if (!raf) raf = requestAnimationFrame(() => { raf = 0; draw(); }); };
    const off = [store.on('live', kick), session.on('state', kick)];
    return () => {
      off.forEach((f) => f()); cancelAnimationFrame(raf); closeSheet();
      document.body.classList.remove('big-mode');
      if (document.fullscreenElement) document.exitFullscreen().catch(() => { });
    };
  },
};
