// live.js - trang Số liệu: đồng hồ vòng tua dạng cung, ô chỉ số có đồ thị nhỏ và thấp/cao, cảnh báo nổi bật.
import { h, svg, fill, icon, badge } from './dom.js';
import { metricInfo, level, fmt, unitOf } from '../core/metrics.js';

export const STATE = { idle: 'Chưa nối', probing: 'Đang dò', connected: 'Đã nối', lost: 'Mất tín hiệu', failed: 'Lỗi' };

const TILES = [['ect', 'thermo'], ['batt', 'battery'], ['tps', 'throttle'], ['map', 'pressure'], ['iat', 'wind'], ['o2', 'wave'], ['inj', 'drop'], ['ign', 'bolt']];
const SPARK_S = 30;

// hình học cung đồng hồ: quét 270 độ, bắt đầu ở góc 135 độ
const CX = 160, CY = 150, R = 122, A0 = 135, SWEEP = 270;
const pt = (frac, r = R) => { const a = (A0 + SWEEP * frac) * Math.PI / 180; return [CX + r * Math.cos(a), CY + r * Math.sin(a)]; };
const arc = (f0, f1) => { const [x0, y0] = pt(f0), [x1, y1] = pt(f1); return `M${x0.toFixed(2)} ${y0.toFixed(2)}A${R} ${R} 0 ${(f1 - f0) * SWEEP > 180 ? 1 : 0} 1 ${x1.toFixed(2)} ${y1.toFixed(2)}`; };

export const livePage = {
  id: 'live', label: 'Số liệu', icon: 'gauge',
  mount(root, ctx) {
    const { store, session } = ctx;
    const rpmInfo = metricInfo('rpm'), redAt = rpmInfo.redFrom / rpmInfo.max;

    const alert = h('div', { class: 'alert full', hidden: true });
    const empty = h('div', { class: 'card empty full', hidden: true });

    const val = svg('path', { class: 'val', d: arc(0, 1), pathLength: '1000', 'stroke-dasharray': '0 1001', visibility: 'hidden' });
    const num = svg('text', { class: 'num', x: CX, y: CY + 10 });
    const ticks = [0, 2, 4, 6, 8, 10].map((k) => { const [x, y] = pt(k / 10, R - 28); const t = svg('text', { x, y: y + 4 }); t.textContent = k; return t; });
    const unit = svg('text', { class: 'unit', x: CX, y: CY + 34 }); unit.textContent = 'vòng/phút';
    const gauge = svg('svg', { class: 'gauge', viewBox: '0 0 320 256', role: 'img', 'aria-label': 'Vòng tua' },
      svg('path', { class: 'trk', d: arc(0, 1) }), svg('path', { class: 'red', d: arc(redAt, 1) }), val, ...ticks, num, unit);
    const ecuTag = h('span', { class: 'tag' }, 'ECU');
    const stat = (label, href) => {
      const b = h('b', null, '--'), u = h('small');
      return { el: h(href ? 'a' : 'div', { class: 'stat', href }, h('span', null, label), b, u), b, u };
    };
    const sSpeed = stat('Tốc độ'), sDtc = stat('Mã lỗi', '#/dtc'), sRtt = stat('Độ trễ');
    sSpeed.u.textContent = 'km/h'; sRtt.u.textContent = 'ms';
    const hero = h('div', { class: 'card hero' },
      h('div', { class: 'hero-head' }, h('b', null, 'Vòng tua'), ecuTag), gauge, h('div', { class: 'stats' }, sSpeed.el, sDtc.el, sRtt.el));

    const tiles = {};
    const grid = h('div', { class: 'tiles' });
    for (const [id, ic] of TILES) {
      const m = metricInfo(id);
      const line = svg('path', {}), area = svg('path', { class: 'area' });
      const t = {
        line, area, value: h('span', null, '--'), unit: h('small', null, m.unit), lo: h('span'), hi: h('span'),
        q: h('span', { class: 'q', title: 'Giá trị ứng viên: chưa đối chiếu với xe thật', hidden: true }, '?'),
        badge: badge(ic),
      };
      t.el = h('button', { class: 'card tile none', type: 'button', title: 'Xem biểu đồ ' + m.name,
        onclick: () => { store.set('chart', [id]); ctx.go('chart'); } },
        h('span', { class: 'tile-top' }, t.badge, t.q),
        h('span', { class: 'tile-name' }, m.name),
        h('span', { class: 'tile-val' }, t.value, t.unit),
        svg('svg', { class: 'spark', viewBox: '0 0 100 34', preserveAspectRatio: 'none', 'aria-hidden': 'true' }, area, line),
        h('span', { class: 'tile-range' }, t.lo, t.hi));
      tiles[id] = t; grid.append(t.el);
    }
    const note = h('div', { class: 'hint full', hidden: true }, h('span', { class: 'q' }, '?'), ' Giá trị ứng viên: chưa được đối chiếu với xe thật, chỉ để tham khảo.');
    const box = h('div', { class: 'wrap live' }, alert, empty, hero, grid, note);
    root.append(box);

    function spark(t, id, m) {
      const ring = store.hist[id], end = store.lastTs / 1000, pts = [];
      ring?.each((ts, v) => { if (ts >= end - SPARK_S) pts.push([ts, v]); });
      if (pts.length < 2) { t.line.setAttribute('d', ''); t.area.setAttribute('d', ''); return; }
      // Co theo biên độ đang có (tối thiểu 5% thang đo) để thấy được dao động nhỏ.
      let lo = Infinity, hi = -Infinity;
      for (const p of pts) { lo = Math.min(lo, p[1]); hi = Math.max(hi, p[1]); }
      const min = (m.max - m.min) * 0.05;
      if (hi - lo < min) { const mid = (hi + lo) / 2; lo = mid - min / 2; hi = mid + min / 2; }
      const x = (ts) => ((ts - end + SPARK_S) / SPARK_S * 100).toFixed(2);
      const d = pts.map(([ts, v], i) => `${i ? 'L' : 'M'}${x(ts)} ${(31 - (v - lo) / (hi - lo) * 28).toFixed(2)}`).join('');
      t.line.setAttribute('d', d);
      t.area.setAttribute('d', `${d}L100 34L${x(pts[0][0])} 34Z`);
    }

    let raf = 0, lastSpark = 0;
    function draw() {
      raf = 0;
      const F = store.settings.fahrenheit, L = store.latest;
      const stale = session.state === 'stalled', ready = session.state === 'ready' || stale;
      box.classList.toggle('stale', stale);
      const anyOk = Object.values(L).some((x) => x.ok);

      hero.hidden = grid.hidden = !ready || !anyOk;
      empty.hidden = ready && anyOk;
      if (!empty.hidden) {
        const probing = store.link?.state === 'probing';
        const key = ready ? (probing ? 'p' : 'w') : 'n';
        if (empty.dataset.key !== key) {        // chỉ dựng lại khi đổi trạng thái, tránh nút nhấp nháy
          empty.dataset.key = key;
          fill(empty, badge(ready ? 'chip' : 'link'),
            h('div', null, h('b', null, !ready ? 'Chưa kết nối thiết bị' : probing ? 'Đang dò ECU' : 'Chưa có dữ liệu từ ECU')),
            h('div', { class: 'hint' }, !ready ? 'Chọn một cách nối, hoặc xem thử bằng thiết bị ảo.' : probing ? 'Thường mất vài giây.' : 'Bật khóa điện xe rồi kết nối ECU.'),
            !ready ? h('a', { class: 'btn primary', href: '#/connect' }, icon('link'), 'Chọn cách kết nối')
              : probing ? null : h('button', { class: 'btn primary', onclick: () => session.command('ecu_connect', { backend: store.hello?.sim ? 'sim' : 'kline' }) }, icon('chip'), 'Kết nối ECU'));
        }
      }

      const warns = [];
      const rpm = L.rpm?.ok ? L.rpm.v : null;
      num.textContent = fmt('rpm', rpm);
      const frac = rpm == null ? 0 : Math.max(0, Math.min(1, rpm / rpmInfo.max));
      val.setAttribute('visibility', frac > 0.002 ? 'visible' : 'hidden');
      val.setAttribute('stroke-dasharray', `${(frac * 1000).toFixed(1)} 1001`);
      val.classList.toggle('hi', frac >= redAt);
      sSpeed.b.textContent = fmt('speed', L.speed?.ok ? L.speed.v : null);
      const nDtc = L.dtc?.ok ? L.dtc.v : null;
      sDtc.b.textContent = fmt('dtc', nDtc);
      sDtc.el.classList.toggle('bad', nDtc > 0);
      sRtt.b.textContent = session.rtt != null ? session.rtt.toFixed(0) : '--';
      ecuTag.textContent = store.link?.ecm_label || (store.link?.state === 'connected' ? 'ECU đã nối' : 'ECU');
      ecuTag.className = 'tag ' + (store.link?.state === 'connected' ? 'good' : 'warn');

      const now = performance.now(), doSpark = now - lastSpark > 250;
      if (doSpark) lastSpark = now;
      let anyCand = false;
      for (const [id] of TILES) {
        const t = tiles[id], x = L[id], m = metricInfo(id);
        t.el.hidden = !x;
        if (!x) continue;
        const lv = x.ok ? level(id, x.v) : 'none';
        t.el.className = 'card tile ' + (lv === 'ok' ? '' : lv);
        t.badge.className = 'badge-ic ' + (lv === 'warn' || lv === 'bad' ? lv : '');
        t.value.textContent = fmt(id, x.ok ? x.v : null, F);
        t.unit.textContent = unitOf(id, F);
        t.q.hidden = !(x.ok && x.cand);
        if (x.ok && x.cand) anyCand = true;
        if (lv === 'warn' || lv === 'bad') warns.push({ lv, text: `${m.name} ${lv === 'bad' ? 'ở mức nguy hiểm' : 'cần chú ý'}: ${fmt(id, x.v, F)} ${unitOf(id, F)}` });
        const mm = store.range[id];
        t.lo.textContent = mm ? 'Thấp ' + fmt(id, mm[0], F) : '';
        t.hi.textContent = mm ? 'Cao ' + fmt(id, mm[1], F) : '';
        if (doSpark) spark(t, id, m);
      }
      note.hidden = !anyCand || grid.hidden;
      alert.hidden = !warns.length || grid.hidden;
      if (!alert.hidden) {
        const w = warns.find((a) => a.lv === 'bad') || warns[0];
        alert.className = 'alert full ' + (w.lv === 'bad' ? 'bad' : '');
        if (alert.textContent !== w.text) fill(alert, icon('warn'), h('span', null, w.text));
      }
    }
    const kick = () => { if (!raf) raf = requestAnimationFrame(draw); };
    const off = [store.on('live', kick), store.on('link', kick), store.on('settings', kick), session.on('state', kick), session.on('rtt', kick)];
    draw();
    return () => { off.forEach((f) => f()); cancelAnimationFrame(raf); };
  },
};
