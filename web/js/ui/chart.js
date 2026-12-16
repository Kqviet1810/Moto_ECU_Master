// chart.js - biểu đồ cuộn theo thời gian, chạm để đọc giá trị tại một thời điểm, kèm bảng thấp/trung bình/cao.
import { h, fill } from './dom.js';
import { metricInfo, fmt, unitOf } from '../core/metrics.js';
import { COLORS, drawSeries, timeAt } from './chartdraw.js';

const MAX_LINES = 5;
const SPANS = [30, 60, 300];

export const chartPage = {
  id: 'chart', label: 'Biểu đồ', icon: 'chart',
  mount(root, ctx) {
    const { store } = ctx;
    let sel = (store.settings.chart || []).filter((id) => store.metrics.includes(id));
    let span = store.settings.chartSpan || 60, paused = false, frozen = 0, cursor = null;
    const canvas = h('canvas');
    const legend = h('div', { class: 'legend' });
    const table = h('div', { class: 'card' });
    const spanSeg = h('div', { class: 'seg' }, SPANS.map((s) => h('button', { type: 'button', 'aria-pressed': String(s === span),
      onclick: () => { span = s; store.set('chartSpan', s); [...spanSeg.children].forEach((b, i) => b.setAttribute('aria-pressed', String(SPANS[i] === span))); } }, s < 60 ? s + ' giây' : s / 60 + ' phút')));
    const pauseBtn = h('button', { class: 'btn', onclick: () => { paused = !paused; frozen = store.lastTs / 1000; pauseBtn.textContent = paused ? 'Tiếp tục' : 'Tạm dừng'; } }, 'Tạm dừng');
    root.append(h('div', { class: 'wrap stack' },
      h('div', { class: 'row' }, spanSeg, h('div', { class: 'grow' }), pauseBtn),
      h('div', { class: 'card chart-box' }, canvas), legend, table,
      h('div', { class: 'hint' }, 'Chọn tối đa ' + MAX_LINES + ' chỉ số. Mỗi đường co theo thang đo riêng. Chạm hoặc rê trên biểu đồ để đọc giá trị.')));

    const drawLegend = () => fill(legend, store.metrics.filter((id) => id !== 'dtc').map((id) => {
      const on = sel.includes(id), ci = sel.indexOf(id);
      return h('button', { class: 'lg', type: 'button', 'aria-pressed': String(on), style: on ? `--c:${COLORS[ci % COLORS.length]}` : null,
        onclick: () => {
          if (on) sel = sel.filter((x) => x !== id); else if (sel.length < MAX_LINES) sel = [...sel, id];
          store.set('chart', sel); drawLegend(); drawTable();
        } }, h('i'), metricInfo(id).name);
    }));

    const tEnd = () => (paused ? frozen : store.lastTs / 1000);
    function drawTable() {
      const F = store.settings.fahrenheit, end = tEnd();
      if (!sel.length) { fill(table, h('div', { class: 'empty' }, 'Chọn chỉ số ở trên để vẽ')); return; }
      const rows = sel.map((id, ci) => {
        let lo = Infinity, hi = -Infinity, sum = 0, n = 0, last = null, shown = null, best = 1;
        store.hist[id]?.each((t, v) => {
          if (t < end - span || t > end) return;
          lo = Math.min(lo, v); hi = Math.max(hi, v); sum += v; n++; last = v;
          if (cursor != null && Math.abs(t - cursor) < best) { best = Math.abs(t - cursor); shown = v; }
        });
        if (cursor == null) shown = last;
        return h('tr', null,
          h('td', null, h('span', { style: `color:${COLORS[ci % COLORS.length]}` }, '● '), metricInfo(id).short, h('span', { class: 'dim small' }, ' ' + unitOf(id, F))),
          h('td', null, fmt(id, shown, F)), h('td', null, n ? fmt(id, lo, F) : '--'), h('td', null, n ? fmt(id, sum / n, F) : '--'), h('td', null, n ? fmt(id, hi, F) : '--'));
      });
      fill(table, h('table', { class: 'sum' },
        h('tr', null, ['Chỉ số', cursor != null ? 'Tại điểm' : 'Hiện tại', 'Thấp', 'TB', 'Cao'].map((x) => h('th', null, x))), rows));
    }
    drawLegend(); drawTable();

    const setCursor = (e) => { cursor = timeAt(canvas, e.clientX, tEnd() - span, tEnd()); drawTable(); };
    canvas.addEventListener('pointerdown', setCursor);
    canvas.addEventListener('pointermove', setCursor);
    canvas.addEventListener('pointerleave', () => { cursor = null; drawTable(); });

    let raf = 0, alive = true, lastTable = 0;
    function frame(ts) {
      if (!alive) return;
      raf = requestAnimationFrame(frame);
      const end = tEnd(), t0 = end - span;
      const series = sel.map((id, ci) => {
        const m = metricInfo(id), points = [];
        store.hist[id]?.each((t, v) => { if (t >= t0 - 1 && t <= end) points.push([t, v]); });
        return { points, min: m.min, max: m.max, color: COLORS[ci % COLORS.length] };
      });
      drawSeries(canvas, { series, t0, t1: end, cursor, labels: [0, 1, 2, 3].map((i) => (i === 3 ? 'bây giờ' : '-' + Math.round(span * (1 - i / 3)) + ' s')) });
      if (ts - lastTable > 500) { lastTable = ts; drawTable(); }
    }
    raf = requestAnimationFrame(frame);
    return () => { alive = false; cancelAnimationFrame(raf); };
  },
};
