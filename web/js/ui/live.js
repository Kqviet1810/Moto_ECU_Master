// live.js - trang Số liệu: vòng tua dạng thanh vạch + tốc độ + các ô số liệu. Cập nhật DOM trực tiếp, gộp theo khung hình.
import { h, fill } from './dom.js';
import { metricInfo, level, fmt, unitOf } from '../core/metrics.js';

const TILES = ['ect', 'iat', 'tps', 'map', 'o2', 'batt', 'inj', 'ign'];
const SEGS = 40;

export const livePage = {
  id: 'live', label: 'Số liệu', icon: 'gauge',
  mount(root, ctx) {
    const { store, session } = ctx;
    const rpmInfo = metricInfo('rpm');
    const rpmNum = h('span', { class: 'big-num' }, '--');
    const speedNum = h('span', { class: 'big-num' }, '--');
    const segs = Array.from({ length: SEGS }, (_, i) => h('i', { class: (i + 1) / SEGS * rpmInfo.max >= rpmInfo.redFrom ? 'red' : '' }));
    const bar = h('div', { class: 'segbar', role: 'img', 'aria-label': 'Vòng tua' }, segs);
    const scale = h('div', { class: 'scale' }, [0, 2, 4, 6, 8, 10].map((k) => h('span', null, k)));
    const hero = h('div', { class: 'card hero' },
      h('div', null, h('div', { class: 'big-label' }, 'Vòng tua (x1000 vòng/phút)'), h('div', null, rpmNum, h('span', { class: 'big-unit' }, 'vòng/phút'))),
      h('div', { class: 'hero-speed' }, h('div', { class: 'big-label' }, 'Tốc độ'), h('div', null, speedNum, h('span', { class: 'big-unit' }, 'km/h'))),
      bar, scale);

    const tiles = {};
    const grid = h('div', { class: 'tiles' });
    for (const id of TILES) {
      const m = metricInfo(id);
      const t = {
        el: h('div', { class: 'card tile none' }), q: h('span', { class: 'q', title: 'Giá trị ứng viên: chưa đối chiếu với xe thật', hidden: true }, '?'),
        val: h('span', null, '--'), unit: h('small', null, m.unit), fill: h('b'),
      };
      t.el.append(h('div', { class: 'tile-label' }, h('span', null, m.name), t.q),
        h('div', { class: 'tile-val' }, t.val, t.unit), h('div', { class: 'tile-bar' }, t.fill));
      tiles[id] = t; grid.append(t.el);
    }

    const stripLink = h('span', null, 'ECU: --');
    const stripFrames = h('span', null, '');
    const strip = h('div', { class: 'strip' }, stripLink, stripFrames);
    const note = h('div', { class: 'hint', hidden: true }, h('span', { class: 'q' }, '?'), ' Giá trị ứng viên: ánh xạ byte chưa được đối chiếu với xe thật, chỉ tham khảo.');
    const empty = h('div', { class: 'card empty', hidden: true });
    const box = h('div', { class: 'live' }, empty, hero, grid, note, strip);
    root.append(h('div', { class: 'wrap' }, box));

    let dirty = true, raf = 0, shownSegs = -1;
    const draw = () => {
      raf = 0; if (!dirty) return; dirty = false;
      const F = store.settings.fahrenheit, L = store.latest;
      const stale = session.state === 'stalled';
      box.classList.toggle('stale', stale);
      const ready = session.state === 'ready' || stale;
      const anyOk = Object.values(L).some((x) => x.ok);
      // Chưa có thiết bị / chưa nối ECU: nói rõ thay vì hiện số trống.
      if (!ready) { empty.hidden = false; hero.hidden = true; grid.hidden = true; note.hidden = true; fill(empty, h('div', null, 'Chưa kết nối thiết bị.'),
        h('div', { style: 'margin-top:10px' }, h('a', { class: 'btn primary', href: '#/connect', style: 'display:inline-block;line-height:38px;text-decoration:none' }, 'Chọn cách kết nối'))); strip.hidden = true; return; }
      strip.hidden = false; hero.hidden = false; grid.hidden = false;
      if (!anyOk) {
        empty.hidden = false;
        const st = store.link?.state;
        fill(empty, h('div', null, st === 'probing' ? 'Đang dò ECU, chờ chút...' : 'Chưa có dữ liệu từ ECU.'),
          st === 'probing' ? null : h('div', { style: 'margin-top:10px' }, h('button', { class: 'btn primary', onclick: () => session.command('ecu_connect', { backend: store.hello?.sim ? 'sim' : 'kline' }) }, 'Kết nối ECU')));
      } else empty.hidden = true;

      const rpm = L.rpm?.ok ? L.rpm.v : null;
      rpmNum.textContent = fmt('rpm', rpm);
      const on = rpm == null ? 0 : Math.max(0, Math.min(SEGS, Math.round(rpm / rpmInfo.max * SEGS)));
      if (on !== shownSegs) { segs.forEach((s, i) => s.classList.toggle('on', i < on)); shownSegs = on; }
      speedNum.textContent = fmt('speed', L.speed?.ok ? L.speed.v : null);

      let anyCand = false;
      for (const id of TILES) {
        const t = tiles[id], x = L[id], m = metricInfo(id);
        if (!x) { t.el.hidden = true; continue; }
        t.el.hidden = false;
        const lv = x.ok ? level(id, x.v) : 'none';
        t.el.className = 'card tile ' + (lv === 'ok' ? '' : lv);
        t.val.textContent = fmt(id, x.ok ? x.v : null, F);
        t.unit.textContent = unitOf(id, F);
        const pct = x.ok ? Math.max(0, Math.min(1, (x.v - m.min) / (m.max - m.min))) : 0;
        t.fill.style.width = (pct * 100).toFixed(1) + '%';
        t.q.hidden = !(x.ok && x.cand);
        if (x.ok && x.cand) anyCand = true;
      }
      note.hidden = !anyCand;
      const lk = store.link;
      fill(stripLink, 'ECU: ', h('b', null, lk ? STATE[lk.state] || lk.state : '--'), lk?.ecm_label ? ' · ' + lk.ecm_label : '');
      stripFrames.textContent = lk ? `${lk.frames ?? 0} khung · nối lại ${lk.reconn ?? 0} lần` : '';
    };
    const kick = () => { dirty = true; if (!raf) raf = requestAnimationFrame(draw); };
    const off = [store.on('live', kick), store.on('link', kick), store.on('settings', kick), session.on('state', kick)];
    kick();
    return () => { off.forEach((f) => f()); cancelAnimationFrame(raf); };
  },
};

export const STATE = { idle: 'Chưa nối', probing: 'Đang dò', connected: 'Đã nối', lost: 'Mất tín hiệu', failed: 'Lỗi' };
