// live.js - trang Số liệu: đồng hồ cung lớn, các ô chỉ số; người dùng chỉnh được bố cục.
import { h, svg, fill, icon, badge } from './dom.js';
import { metricInfo, level, fmt, unitOf } from '../core/metrics.js';
import { GAUGE_IDS, DEFAULT_LAYOUT, TILE_IDS, normalizeLayout, visibleTiles, moveTile, toggle } from '../core/layout.js';
import { openSheet, closeSheet } from './sheet.js';
import { loadKb } from './kb.js';
import { ecuBackend } from './ecu.js';

export const STATE = { idle: 'Chưa nối', probing: 'Đang dò', connected: 'Đã nối', lost: 'Mất tín hiệu', failed: 'Lỗi' };
export const METRIC_ICON = { rpm: 'gauge', speed: 'gauge', ect: 'thermo', batt: 'battery', tps: 'throttle', map: 'pressure', iat: 'wind', o2: 'wave', inj: 'drop', ign: 'bolt', dtc: 'warn' };
const SPARK_S = 30;

// hình học cung đồng hồ: quét 270 độ, bắt đầu ở góc 135 độ
const CX = 160, CY = 150, R = 122, A0 = 135, SWEEP = 270;
const pt = (frac, r = R) => { const a = (A0 + SWEEP * frac) * Math.PI / 180; return [CX + r * Math.cos(a), CY + r * Math.sin(a)]; };
const arc = (f0, f1) => { const [x0, y0] = pt(f0), [x1, y1] = pt(f1); return `M${x0.toFixed(2)} ${y0.toFixed(2)}A${R} ${R} 0 ${(f1 - f0) * SWEEP > 180 ? 1 : 0} 1 ${x1.toFixed(2)} ${y1.toFixed(2)}`; };
const clamp01 = (x) => Math.max(0, Math.min(1, x));

function explain(ctx, id) {
  const m = metricInfo(id), F = ctx.store.settings.fahrenheit;
  const body = h('div', null, h('div', { class: 'hint' }, 'Đang tải giải thích...'));
  const limits = [['warnBelow', 'cảnh báo khi dưới'], ['badBelow', 'nguy hiểm khi dưới'], ['warnFrom', 'cảnh báo từ'], ['badFrom', 'nguy hiểm từ']]
    .filter(([k]) => m[k] != null).map(([k, t]) => `${t} ${fmt(id, m[k], F)} ${unitOf(id, F)}`);
  openSheet(m.name, body,
    h('div', { class: 'hint' }, limits.length ? 'Ngưỡng đang dùng: ' + limits.join('; ') + '.' : 'Chỉ số này chưa đặt ngưỡng cảnh báo.'),
    h('div', { class: 'row', style: 'margin-top:14px' },
      h('button', { class: 'btn primary grow', onclick: () => { closeSheet(); ctx.store.set('chart', [id]); ctx.go('chart'); } }, icon('chart'), 'Xem biểu đồ'),
      h('button', { class: 'btn grow', onclick: () => { closeSheet(); ctx.go('settings'); } }, 'Chỉnh ngưỡng')));
  loadKb('metrics').then((k) => {
    const x = k[id];
    fill(body, x ? [h('p', null, x.what), h('p', { class: 'muted' }, x.watch), h('div', { class: 'hint' }, 'Giải thích chung, không riêng cho đời xe nào.')] : h('div', { class: 'hint' }, 'Chưa có giải thích.'));
  }).catch(() => fill(body, h('div', { class: 'hint' }, 'Không tải được giải thích.')));
}

export const livePage = {
  id: 'live', label: 'Số liệu', icon: 'gauge',
  mount(root, ctx) {
    const { store, session, vehicles } = ctx;
    let layout = store.settings.layout, editing = false;

    const alert = h('div', { class: 'alert full', hidden: true });
    const empty = h('div', { class: 'card empty full', hidden: true });

    // ---- đồng hồ lớn ----
    const redHi = svg('path', { class: 'red' }), redLo = svg('path', { class: 'red' });
    const val = svg('path', { class: 'val', d: arc(0, 1), pathLength: '1000', 'stroke-dasharray': '0 1001', visibility: 'hidden' });
    const num = svg('text', { class: 'num', x: CX, y: CY + 10 });
    const ticks = svg('g', {});
    const unit = svg('text', { class: 'unit', x: CX, y: CY + 34 });
    const gauge = svg('svg', { class: 'gauge', viewBox: '0 0 320 256', role: 'img' }, svg('path', { class: 'trk', d: arc(0, 1) }), redLo, redHi, val, ticks, num, unit);
    const gaugeTitle = h('b');
    const carTag = h('a', { class: 'tag car', href: '#/ecu/xe' });
    const ecuTag = h('span', { class: 'tag' }, 'ECU');
    const stat = (href) => {
      const s = h('span'), b = h('b', null, '--'), u = h('small');
      return { el: h(href ? 'a' : 'div', { class: 'stat', href }, s, b, u), s, b, u };
    };
    const s1 = stat(), sDtc = stat('#/dtc'), sRtt = stat();
    sDtc.s.textContent = 'Mã lỗi'; sRtt.s.textContent = 'Độ trễ'; sRtt.u.textContent = 'ms';
    const hero = h('div', { class: 'card hero' },
      h('div', { class: 'hero-head' }, gaugeTitle, h('div', { class: 'tags' }, carTag, ecuTag)), gauge, h('div', { class: 'stats' }, s1.el, sDtc.el, sRtt.el));

    function setupGauge() {
      const id = layout.gauge, m = metricInfo(id), span = m.max - m.min;
      const hiFrom = m.badFrom ?? m.redFrom;
      const hi = hiFrom != null ? clamp01((hiFrom - m.min) / span) : 1, lo = m.badBelow != null ? clamp01((m.badBelow - m.min) / span) : 0;
      redHi.setAttribute('d', hi < 1 ? arc(hi, 1) : ''); redLo.setAttribute('d', lo > 0 ? arc(0, lo) : '');
      while (ticks.firstChild) ticks.firstChild.remove();
      for (let k = 0; k <= 5; k++) {
        const [x, y] = pt(k / 5, R - 28), t = svg('text', { x, y: y + 4 });
        const v = m.min + span * k / 5;
        t.textContent = id === 'rpm' ? v / 1000 : Math.round(v);
        ticks.append(t);
      }
      gaugeTitle.textContent = m.name;
      gauge.setAttribute('aria-label', m.name);
      s1.id = id === 'speed' ? 'rpm' : 'speed';
      s1.s.textContent = metricInfo(s1.id).name; s1.u.textContent = s1.id === 'speed' ? 'km/h' : '';
    }

    // ---- các ô ----
    const tiles = {};
    const grid = h('div', { class: 'tiles' });
    for (const id of TILE_IDS) {
      const m = metricInfo(id);
      const line = svg('path', {}), area = svg('path', { class: 'area' });
      const t = {
        line, area, value: h('span', null, '--'), unit: h('small', null, m.unit), lo: h('span'), hi: h('span'),
        q: h('span', { class: 'q', title: 'Giá trị ứng viên: chưa đối chiếu với xe thật', hidden: true }, '?'),
        badge: badge(METRIC_ICON[id]),
      };
      const act = (label, text, fn) => h('button', { type: 'button', 'aria-label': `${label}: ${m.name}`, title: label, onclick: (e) => { e.stopPropagation(); fn(); } }, text);
      const step = (d) => { const vis = visibleTiles(layout), k = vis.indexOf(id) + d; if (k >= 0 && k < vis.length) setLayout(moveTile(layout, id, vis[k])); };
      t.el = h('div', { class: 'card tile none', 'data-tile': id, role: 'button', tabindex: '0', title: m.name,
        onclick: () => { if (!editing) explain(ctx, id); },
        onkeydown: (e) => { if (!editing && (e.key === 'Enter' || e.key === ' ')) { e.preventDefault(); explain(ctx, id); } } },
        h('span', { class: 'tile-top' }, t.badge, t.q),
        h('span', { class: 'tile-name' }, m.name),
        h('span', { class: 'tile-val' }, t.value, t.unit),
        svg('svg', { class: 'spark', viewBox: '0 0 100 34', preserveAspectRatio: 'none', 'aria-hidden': 'true' }, area, line),
        h('span', { class: 'tile-range' }, t.lo, t.hi),
        h('span', { class: 'tile-edit' },
          act('Lên trước', '◀', () => step(-1)), act('Ra sau', '▶', () => step(1)),
          act('To hoặc nhỏ', '⤢', () => setLayout({ ...layout, wide: toggle(layout.wide, id) })),
          act('Ẩn', '✕', () => setLayout({ ...layout, hidden: toggle(layout.hidden, id) }))));
      tiles[id] = t;
    }

    // Kéo thả bằng ngón tay hoặc chuột (chỉ khi đang sửa).
    let drag = null, over = null;
    grid.addEventListener('pointerdown', (e) => {
      if (!editing || e.target.closest('button')) return;
      const el = e.target.closest('[data-tile]'); if (!el) return;
      drag = over = el.dataset.tile; el.classList.add('dragging'); e.preventDefault();
    });
    const onMove = (e) => {
      if (!drag) return;
      const target = document.elementFromPoint(e.clientX, e.clientY)?.closest('[data-tile]')?.dataset.tile;
      if (target && target !== over) { over = target; if (target !== drag) setLayout(moveTile(layout, drag, target)); }
    };
    const endDrag = () => { if (drag) tiles[drag].el.classList.remove('dragging'); drag = over = null; };
    window.addEventListener('pointermove', onMove);
    window.addEventListener('pointerup', endDrag);
    window.addEventListener('pointercancel', endDrag);

    // ---- thanh công cụ và bảng sửa ----
    const tools = h('div', { class: 'tools' },
      h('button', { class: 'btn', onclick: () => { document.documentElement.requestFullscreen?.().catch(() => { }); ctx.go('big'); } }, 'Số lớn'),
      h('button', { class: 'btn', onclick: () => setEditing(true) }, 'Sửa bố cục'));
    const editbar = h('div', { class: 'card editbar stack full', hidden: true });
    const note = h('div', { class: 'hint', hidden: true }, h('span', { class: 'q' }, '?'), ' Giá trị ứng viên: chưa được đối chiếu với xe thật, chỉ để tham khảo.');

    function paintEditbar() {
      const hidden = layout.order.filter((id) => layout.hidden.includes(id) && id !== layout.gauge);
      fill(editbar,
        h('div', { class: 'row' }, h('b', { class: 'grow' }, 'Sửa bố cục'),
          h('button', { class: 'btn', onclick: () => setLayout({ ...DEFAULT_LAYOUT }) }, 'Mặc định'),
          h('button', { class: 'btn primary', onclick: () => setEditing(false) }, 'Xong')),
        h('div', { class: 'hint' }, 'Kéo ô để đổi chỗ, hoặc dùng các nút trên ô để đổi thứ tự, phóng to, ẩn.'),
        h('div', { class: 'field' }, h('label', null, 'Đồng hồ lớn hiển thị'),
          h('select', { onchange: (e) => setLayout({ ...layout, gauge: e.target.value }) },
            GAUGE_IDS.map((id) => h('option', { value: id, selected: id === layout.gauge }, metricInfo(id).name)))),
        hidden.length ? h('div', { class: 'chips' }, h('span', { class: 'hint' }, 'Đang ẩn:'),
          hidden.map((id) => h('button', { class: 'lg', type: 'button', onclick: () => setLayout({ ...layout, hidden: toggle(layout.hidden, id) }) }, '+ ' + metricInfo(id).name))) : null);
    }
    function applyLayout() {
      const vis = visibleTiles(layout);
      for (const id of layout.order) {
        const t = tiles[id];
        t.el.classList.toggle('wide', layout.wide.includes(id));
        if (vis.includes(id)) grid.append(t.el); else t.el.remove();
      }
      setupGauge(); if (editing) paintEditbar();
    }
    function setLayout(l) { layout = normalizeLayout(l); store.set('layout', layout); applyLayout(); draw(); }
    function setEditing(on) { editing = on; grid.classList.toggle('editing', on); editbar.hidden = !on; if (on) paintEditbar(); draw(); }

    const box = h('div', { class: 'wrap live' }, alert, editbar, empty, hero, h('div', { class: 'live-main' }, tools, grid, note));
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
      const shown = ready && anyOk;

      hero.hidden = grid.hidden = !shown && !editing;
      tools.hidden = !shown || editing;
      empty.hidden = shown || editing;
      if (!empty.hidden) {
        const probing = store.link?.state === 'probing';
        const key = ready ? (probing ? 'p' : 'w') : 'n';
        if (empty.dataset.key !== key) {        // chỉ dựng lại khi đổi trạng thái, tránh nút nhấp nháy
          empty.dataset.key = key;
          fill(empty, badge(ready ? 'chip' : 'link'),
            h('div', null, h('b', null, !ready ? 'Chưa kết nối thiết bị' : probing ? 'Đang dò ECU' : 'Chưa có dữ liệu từ ECU')),
            h('div', { class: 'hint' }, !ready ? 'Chọn một cách nối, hoặc xem thử bằng thiết bị ảo.' : probing ? 'Thường mất vài giây.' : 'Bật khóa điện xe rồi kết nối ECU.'),
            !ready ? h('a', { class: 'btn primary', href: '#/connect' }, icon('link'), 'Chọn cách kết nối')
              : probing ? null : h('button', { class: 'btn primary', onclick: () => session.command('ecu_connect', { backend: ecuBackend(store) }) }, icon('chip'), ecuBackend(store) === 'sim' && !store.hello?.sim ? 'Kết nối ECU mô phỏng' : 'Kết nối ECU'),
            !ready ? h('a', { class: 'btn', href: '#/history' }, icon('list'), 'Xem phiên đã lưu') : null);
        }
      }

      const car = vehicles.active();
      carTag.textContent = car ? car.name || 'Xe của tôi' : 'Chọn xe';

      const gid = layout.gauge, gm = metricInfo(gid);
      const gv = L[gid]?.ok ? L[gid].v : null;
      num.textContent = fmt(gid, gv, F);
      unit.textContent = unitOf(gid, F);
      const frac = gv == null ? 0 : clamp01((gv - gm.min) / (gm.max - gm.min));
      val.setAttribute('visibility', frac > 0.002 ? 'visible' : 'hidden');
      val.setAttribute('stroke-dasharray', `${(frac * 1000).toFixed(1)} 1001`);
      const glv = gv == null ? 'none' : level(gid, gv);
      val.classList.toggle('hi', glv === 'bad' || (gv != null && gm.redFrom != null && gv >= (gm.badFrom ?? gm.redFrom)));
      val.classList.toggle('mid', glv === 'warn');

      s1.b.textContent = fmt(s1.id, L[s1.id]?.ok ? L[s1.id].v : null);
      const nDtc = L.dtc?.ok ? L.dtc.v : null;
      sDtc.b.textContent = fmt('dtc', nDtc);
      sDtc.el.classList.toggle('bad', nDtc > 0);
      sRtt.b.textContent = session.rtt != null ? session.rtt.toFixed(0) : '--';
      ecuTag.textContent = store.link?.ecm_label || (store.link?.state === 'connected' ? 'ECU đã nối' : 'ECU');
      ecuTag.className = 'tag ' + (store.link?.state === 'connected' ? 'good' : 'warn');

      // cảnh báo: xét mọi chỉ số, kể cả ô đang ẩn
      const warns = [];
      for (const [id, x] of Object.entries(L)) {
        if (!x.ok || id === 'dtc') continue;
        const lv = level(id, x.v);
        if (lv === 'warn' || lv === 'bad') warns.push({ lv, text: `${metricInfo(id).name} ${lv === 'bad' ? 'ở mức nguy hiểm' : 'cần chú ý'}: ${fmt(id, x.v, F)} ${unitOf(id, F)}` });
      }

      const now = performance.now(), doSpark = now - lastSpark > 250;
      if (doSpark) lastSpark = now;
      let anyCand = false;
      for (const id of visibleTiles(layout)) {
        const t = tiles[id], x = L[id], m = metricInfo(id);
        t.el.hidden = !x && !editing;
        if (t.el.hidden) continue;
        const lv = x?.ok ? level(id, x.v) : 'none';
        for (const c of ['warn', 'bad', 'none']) t.el.classList.toggle(c, lv === c);
        t.badge.className = 'badge-ic ' + (lv === 'warn' || lv === 'bad' ? lv : '');
        t.value.textContent = fmt(id, x?.ok ? x.v : null, F);
        t.unit.textContent = unitOf(id, F);
        t.q.hidden = !(x?.ok && x.cand);
        if (x?.ok && x.cand) anyCand = true;
        const mm = store.range[id];
        t.lo.textContent = mm ? 'Thấp ' + fmt(id, mm[0], F) : '';
        t.hi.textContent = mm ? 'Cao ' + fmt(id, mm[1], F) : '';
        if (doSpark) spark(t, id, m);
      }
      note.hidden = !anyCand || grid.hidden;
      alert.hidden = !warns.length || !shown;
      if (!alert.hidden) {
        const w = warns.find((a) => a.lv === 'bad') || warns[0];
        alert.className = 'alert full ' + (w.lv === 'bad' ? 'bad' : '');
        if (alert.textContent !== w.text) fill(alert, icon('warn'), h('span', null, w.text));
      }
    }
    const kick = () => { if (!raf) raf = requestAnimationFrame(draw); };
    const off = [store.on('live', kick), store.on('link', kick), store.on('settings', (k) => { if (k === 'limits') setupGauge(); kick(); }),
      session.on('state', kick), session.on('rtt', kick), vehicles.on('change', kick)];
    applyLayout();
    draw();
    return () => {
      off.forEach((f) => f()); cancelAnimationFrame(raf); closeSheet();
      window.removeEventListener('pointermove', onMove);
      window.removeEventListener('pointerup', endDrag);
      window.removeEventListener('pointercancel', endDrag);
    };
  },
};
