// chart.js - biểu đồ cuộn theo thời gian. Mỗi đường chuẩn hóa theo thang của chỉ số (đọc giá trị ở chú giải bên dưới).
import { h } from './dom.js';
import { metricInfo, fmt, unitOf } from '../core/metrics.js';

const COLORS = ['#d9dde1', '#3b9ad9', '#f0a33a', '#3dbe7a', '#e5484d', '#b58be0'];
const MAX_LINES = 5;

export const chartPage = {
  id: 'chart', label: 'Biểu đồ', icon: 'chart',
  mount(root, ctx) {
    const { store } = ctx;
    let sel = (store.settings.chart || []).filter((id) => store.metrics.includes(id));
    let span = store.settings.chartSpan || 60, paused = false, frozen = 0;
    const canvas = h('canvas');
    const legend = h('div', { class: 'legend' });
    const spanSeg = h('div', { class: 'seg' }, [30, 60, 300].map((s) => h('button', { type: 'button', 'aria-pressed': String(s === span),
      onclick: () => { span = s; store.set('chartSpan', s); [...spanSeg.children].forEach((b, i) => b.setAttribute('aria-pressed', String([30, 60, 300][i] === span))); } }, s < 60 ? s + ' giây' : s / 60 + ' phút')));
    const pauseBtn = h('button', { class: 'btn', onclick: () => { paused = !paused; frozen = store.lastTs / 1000; pauseBtn.textContent = paused ? 'Tiếp tục' : 'Tạm dừng'; } }, 'Tạm dừng');
    root.append(h('div', { class: 'wrap stack' },
      h('div', { class: 'row' }, spanSeg, h('div', { class: 'grow' }), pauseBtn),
      h('div', { class: 'card chart-box' }, canvas), legend,
      h('div', { class: 'hint' }, 'Mỗi đường được co theo thang đo riêng của chỉ số, nên so sánh hình dạng; xem giá trị thật ở chú giải. Chạm chú giải để bật/tắt đường (tối đa ' + MAX_LINES + ').')));

    const chips = {};
    const drawLegend = () => {
      legend.replaceChildren(...store.metrics.filter((id) => id !== 'dtc').map((id) => {
        const on = sel.includes(id), ci = sel.indexOf(id);
        const val = h('b', null, '--');
        chips[id] = val;
        return h('button', { class: 'lg', type: 'button', 'aria-pressed': String(on), style: on ? `color:${COLORS[ci % COLORS.length]}` : '',
          onclick: () => {
            if (on) sel = sel.filter((x) => x !== id); else if (sel.length < MAX_LINES) sel = [...sel, id];
            store.set('chart', sel); drawLegend();
          } }, h('i'), h('span', { style: 'color:var(--text)' }, metricInfo(id).short), val);
      }));
    };
    drawLegend();

    const g = canvas.getContext('2d');
    let raf = 0, alive = true;
    const css = (n) => getComputedStyle(document.documentElement).getPropertyValue(n).trim();
    function frame() {
      if (!alive) return;
      raf = requestAnimationFrame(frame);
      const dpr = window.devicePixelRatio || 1, W = canvas.clientWidth, H = canvas.clientHeight;
      if (canvas.width !== Math.round(W * dpr) || canvas.height !== Math.round(H * dpr)) { canvas.width = Math.round(W * dpr); canvas.height = Math.round(H * dpr); }
      g.setTransform(dpr, 0, 0, dpr, 0, 0); g.clearRect(0, 0, W, H);
      const padL = 8, padR = 8, padT = 10, padB = 20, pw = W - padL - padR, ph = H - padT - padB;
      const tEnd = paused ? frozen : store.lastTs / 1000, t0 = tEnd - span;
      g.strokeStyle = css('--border'); g.fillStyle = css('--dim'); g.lineWidth = 1; g.font = '11px ' + css('--num');
      for (let i = 0; i <= 4; i++) { const y = Math.round(padT + ph * i / 4) + .5; g.beginPath(); g.moveTo(padL, y); g.lineTo(W - padR, y); g.stroke(); }
      const step = span <= 30 ? 5 : span <= 60 ? 10 : 60;
      g.textAlign = 'center';
      for (let t = Math.ceil(t0 / step) * step; t <= tEnd; t += step) {
        const x = Math.round(padL + (t - t0) / span * pw) + .5;
        g.beginPath(); g.moveTo(x, padT); g.lineTo(x, padT + ph); g.stroke();
        g.fillText('-' + Math.round(tEnd - t) + 's', x, H - 6);
      }
      sel.forEach((id, ci) => {
        const ring = store.hist[id]; if (!ring) return;
        const m = metricInfo(id);
        g.strokeStyle = COLORS[ci % COLORS.length]; g.lineWidth = 1.6; g.lineJoin = 'round'; g.beginPath();
        let started = false, prevT = 0;
        ring.each((t, v) => {
          if (t < t0 - 1 || t > tEnd) return;
          const x = padL + (t - t0) / span * pw, y = padT + ph * (1 - Math.max(0, Math.min(1, (v - m.min) / (m.max - m.min))));
          if (!started || t - prevT > 1.5) g.moveTo(x, y); else g.lineTo(x, y);   // khoảng trống dữ liệu: ngắt đường
          started = true; prevT = t;
        });
        g.stroke();
      });
      const F = store.settings.fahrenheit;
      for (const id of Object.keys(chips)) { const x = store.latest[id]; chips[id].textContent = fmt(id, x?.ok ? x.v : null, F); }
    }
    frame();
    return () => { alive = false; cancelAnimationFrame(raf); };
  },
};
