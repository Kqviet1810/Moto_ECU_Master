// chart.js - biểu đồ cuộn theo thời gian, chạm để đọc giá trị tại một thời điểm, kèm bảng thấp/trung bình/cao.
import { h, fill } from './dom.js';
import { metricInfo, fmt, unitOf } from '../core/metrics.js';

const COLORS = ['#2f6fed', '#e8590c', '#12996a', '#9c36b5', '#d6336c'];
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

    const setCursor = (e) => { const r = canvas.getBoundingClientRect(); const f = (e.clientX - r.left - 6) / (r.width - 12); cursor = tEnd() - span + Math.max(0, Math.min(1, f)) * span; drawTable(); };
    canvas.addEventListener('pointerdown', setCursor);
    canvas.addEventListener('pointermove', setCursor);
    canvas.addEventListener('pointerleave', () => { cursor = null; drawTable(); });

    const g = canvas.getContext('2d');
    let raf = 0, alive = true, lastTable = 0;
    const css = (n) => getComputedStyle(document.documentElement).getPropertyValue(n).trim();
    function frame(ts) {
      if (!alive) return;
      raf = requestAnimationFrame(frame);
      const dpr = window.devicePixelRatio || 1, W = canvas.clientWidth, H = canvas.clientHeight;
      if (canvas.width !== Math.round(W * dpr) || canvas.height !== Math.round(H * dpr)) { canvas.width = Math.round(W * dpr); canvas.height = Math.round(H * dpr); }
      g.setTransform(dpr, 0, 0, dpr, 0, 0); g.clearRect(0, 0, W, H);
      const padL = 6, padR = 6, padT = 10, padB = 22, pw = W - padL - padR, ph = H - padT - padB;
      const end = tEnd(), t0 = end - span;
      g.strokeStyle = css('--line'); g.fillStyle = css('--dim'); g.lineWidth = 1; g.font = '600 11px system-ui';
      for (let i = 0; i <= 4; i++) { const y = Math.round(padT + ph * i / 4) + .5; g.beginPath(); g.moveTo(padL, y); g.lineTo(W - padR, y); g.stroke(); }
      for (let i = 0; i <= 3; i++) {
        g.textAlign = i === 0 ? 'left' : i === 3 ? 'right' : 'center';
        g.fillText(i === 3 ? 'bây giờ' : '-' + Math.round(span * (1 - i / 3)) + ' s', padL + pw * i / 3, H - 7);
      }
      sel.forEach((id, ci) => {
        const ring = store.hist[id]; if (!ring) return;
        const m = metricInfo(id), color = COLORS[ci % COLORS.length];
        const pts = [];
        ring.each((t, v) => { if (t >= t0 - 1 && t <= end) pts.push([padL + (t - t0) / span * pw, padT + ph * (1 - Math.max(0, Math.min(1, (v - m.min) / (m.max - m.min)))), t]); });
        if (!pts.length) return;
        const path = new Path2D();
        pts.forEach(([x, y, t], i) => { if (!i || t - pts[i - 1][2] > 1.5) path.moveTo(x, y); else path.lineTo(x, y); });
        if (sel.length === 1) {
          const area = new Path2D(path); area.lineTo(pts[pts.length - 1][0], padT + ph); area.lineTo(pts[0][0], padT + ph); area.closePath();
          g.globalAlpha = .12; g.fillStyle = color; g.fill(area); g.globalAlpha = 1;
        }
        g.strokeStyle = color; g.lineWidth = 2.2; g.lineJoin = 'round'; g.lineCap = 'round'; g.stroke(path);
      });
      if (cursor != null && cursor >= t0) {
        const x = padL + (cursor - t0) / span * pw;
        g.strokeStyle = css('--muted'); g.lineWidth = 1; g.setLineDash([4, 4]); g.beginPath(); g.moveTo(x, padT); g.lineTo(x, padT + ph); g.stroke(); g.setLineDash([]);
      }
      if (ts - lastTable > 500) { lastTable = ts; drawTable(); }
    }
    raf = requestAnimationFrame(frame);
    return () => { alive = false; cancelAnimationFrame(raf); };
  },
};
