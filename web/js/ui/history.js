// history.js - Lịch sử: các phiên đo đã tự lưu (mở lại, tua, xuất, phát lại) và nhật ký.
import { h, fill, icon, badge, download } from './dom.js';
import { metricInfo, fmt, unitOf } from '../core/metrics.js';
import { fmtDateTime } from '../core/report.js';
import { series, sessionToCsv, sessionToJsonl } from '../store/sessions.js';
import { COLORS, drawSeries, timeAt } from './chartdraw.js';
import { ReplayTransport } from '../transports/replay.js';
import { mountLog } from './log.js';

export function duration(ms) {
  const s = Math.max(0, Math.round(ms / 1000)), m = Math.floor(s / 60);
  return m ? `${m} phút ${s % 60} giây` : `${s} giây`;
}
const clock = (s) => `${Math.floor(s / 60)}:${String(Math.floor(s % 60)).padStart(2, '0')}`;
const fileStamp = (ms) => { const d = new Date(ms), p = (n) => String(n).padStart(2, '0'); return `${d.getFullYear()}${p(d.getMonth() + 1)}${p(d.getDate())}-${p(d.getHours())}${p(d.getMinutes())}`; };

export const historyPage = {
  id: 'history', label: 'Lịch sử', icon: 'list',
  mount(root, ctx) {
    const [sub, id] = ctx.args;
    const body = h('div');
    const seg = h('div', { class: 'seg' }, [['', 'Phiên đo'], ['log', 'Nhật ký']].map(([k, name]) =>
      h('button', { type: 'button', 'aria-pressed': String((sub === 'log') === (k === 'log')), onclick: () => ctx.go(k ? 'history/' + k : 'history') }, name)));
    const card = ctx.session.canStore ? h('button', { class: 'btn small', onclick: () => ctx.go('store') }, icon('card'), 'Thẻ nhớ thiết bị') : null;
    root.append(h('div', { class: 'wrap stack' }, h('div', { class: 'row' }, seg, card), body));
    if (sub === 'log') return mountLog(body, ctx);
    if (sub === 's' && id) return mountViewer(body, ctx, id);
    return mountList(body, ctx);
  },
};

function mountList(body, ctx) {
  const { recorder, store } = ctx;
  let alive = true;
  async function render() {
    const all = await recorder.list();
    if (!alive) return;
    const foot = h('div', { class: 'hint' }, recorder.backend.persistent ? 'Phiên đo tự lưu trên máy này khi ECU gửi số liệu. Giữ tối đa 50 phiên gần nhất.'
      : 'Trình duyệt này không cho lưu lâu dài: các phiên sẽ mất khi đóng trang.', recorder.enabled ? '' : ' Tự lưu đang tắt trong Cài đặt.');
    if (!all.length) {
      fill(body, h('div', { class: 'stack' }, h('div', { class: 'card empty' }, badge('list'), h('div', null, h('b', null, 'Chưa có phiên đo nào')),
        h('div', { class: 'hint' }, 'Kết nối thiết bị và ECU, phiên sẽ tự xuất hiện ở đây.')), foot));
      return;
    }
    fill(body, h('div', { class: 'stack' }, all.map((m) => card(m)), foot));
  }
  function card(m) {
    const s = m.stats || {}, live = recorder.cur?.meta.id === m.id, F = store.settings.fahrenheit;
    const facts = [
      s.rpm && `Vòng tua cao nhất ${fmt('rpm', s.rpm.hi)}`,
      s.ect && `Nhiệt độ cao nhất ${fmt('ect', s.ect.hi, F)} ${unitOf('ect', F)}`,
      s.batt && `Bình thấp nhất ${fmt('batt', s.batt.lo)} V`,
      s.speed && s.speed.hi > 0 && `Tốc độ cao nhất ${fmt('speed', s.speed.hi)} km/h`,
    ].filter(Boolean);
    const codes = m.dtc ? [...(m.dtc.cur || []), ...(m.dtc.sto || [])] : [];
    return h('div', { class: 'card sess' },
      h('a', { class: 'sess-main', href: '#/history/s/' + m.id },
        h('div', { class: 'row' }, h('b', { class: 'grow' }, fmtDateTime(m.start)), h('span', { class: 'hint' }, duration(m.end - m.start))),
        h('div', { class: 'tags' }, live ? h('span', { class: 'tag good' }, 'Đang ghi') : null, m.sim ? h('span', { class: 'tag warn' }, 'Mô phỏng') : null,
          m.vehicle ? h('span', { class: 'tag hot' }, m.vehicle.name || 'Xe') : null, codes.length ? h('span', { class: 'tag bad' }, 'Mã lỗi ' + codes.join(', ')) : null),
        h('div', { class: 'hint' }, facts.join(' · '))),
      h('div', { class: 'row sess-act' },
        h('a', { class: 'btn grow', href: '#/history/s/' + m.id }, 'Xem'),
        live ? null : h('button', { class: 'btn danger', onclick: async () => { if (confirm('Xóa phiên ' + fmtDateTime(m.start) + '?')) await recorder.remove(m.id); } }, 'Xóa')));
  }
  recorder.flush(); render();
  const off = recorder.on('change', () => render());
  return () => { alive = false; off(); };
}

function mountViewer(body, ctx, id) {
  const { recorder, store } = ctx;
  let alive = true, raf = 0, repaint = null;
  fill(body, h('div', { class: 'card empty' }, 'Đang mở...'));
  (async () => {
    await recorder.flush();
    const meta = (await recorder.list()).find((m) => m.id === id);
    const rows = meta ? await recorder.rows(id) : [];
    if (!alive) return;
    if (!meta || !rows.length) { fill(body, h('div', { class: 'card empty' }, 'Không tìm thấy phiên này. ', h('a', { href: '#/history' }, 'Về danh sách'))); return; }

    const ids = meta.metrics.filter((x) => x !== 'dtc' && meta.stats[x]);
    const data = Object.fromEntries(ids.map((x) => [x, series(meta, rows, x)]));
    const total = Math.max(0.1, (rows[rows.length - 1][0] - rows[0][0]) / 1000);
    let sel = (store.settings.chart || []).filter((x) => ids.includes(x));
    if (!sel.length) sel = ids.slice(0, 1);
    let cursor = total, win = 0;      // win = 0: cả phiên

    const canvas = h('canvas'), table = h('div', { class: 'card' }), legend = h('div', { class: 'legend' });
    const at = h('div', { class: 'hint' });
    const slider = h('input', { type: 'range', class: 'scrub', min: '0', max: String(total), step: '0.1', value: String(total), 'aria-label': 'Tua phiên đo',
      oninput: (e) => { cursor = +e.target.value; paint(); } });
    const WINS = [[0, 'Cả phiên'], [60, '60 giây'], [10, '10 giây']];
    const winSeg = h('div', { class: 'seg' }, WINS.map(([w, name]) =>
      h('button', { type: 'button', 'aria-pressed': String(w === win), onclick: () => { win = w; [...winSeg.children].forEach((b, i) => b.setAttribute('aria-pressed', String(WINS[i][0] === w))); paint(); } }, name)));

    const drawLegend = () => fill(legend, ids.map((x) => {
      const on = sel.includes(x), ci = sel.indexOf(x);
      return h('button', { class: 'lg', type: 'button', 'aria-pressed': String(on), style: on ? `--c:${COLORS[ci % COLORS.length]}` : null,
        onclick: () => { if (on) sel = sel.filter((y) => y !== x); else if (sel.length < COLORS.length) sel = [...sel, x]; drawLegend(); paint(); } }, h('i'), metricInfo(x).name);
    }));
    const range = () => {
      if (!win || win >= total) return [0, total];
      const t0 = Math.max(0, Math.min(total - win, cursor - win / 2));
      return [t0, t0 + win];
    };
    // Giá trị gần nhất trước thời điểm t (tìm nhị phân).
    const valueAt = (pts, t) => {
      let lo = 0, hi = pts.length - 1;
      while (lo < hi) { const mid = (lo + hi + 1) >> 1; if (pts[mid][0] <= t + 0.05) lo = mid; else hi = mid - 1; }
      return pts[lo] && Math.abs(pts[lo][0] - t) < 1.5 ? pts[lo][1] : null;
    };

    function paint() {
      if (raf) return;
      raf = requestAnimationFrame(() => {
        raf = 0;
        const F = store.settings.fahrenheit, [t0, t1] = range();
        drawSeries(canvas, { t0, t1, cursor, labels: [clock(t0), clock((t0 + t1) / 2), clock(t1)],
          series: sel.map((x, ci) => ({ points: data[x], min: metricInfo(x).min, max: metricInfo(x).max, color: COLORS[ci % COLORS.length] })) });
        at.textContent = `Tại ${clock(cursor)} / ${clock(total)}`;
        fill(table, h('table', { class: 'sum' },
          h('tr', null, ['Chỉ số', 'Tại điểm', 'Thấp', 'TB', 'Cao'].map((x) => h('th', null, x))),
          ids.map((x) => {
            const s = meta.stats[x], ci = sel.indexOf(x);
            return h('tr', null,
              h('td', null, h('span', { style: `color:${ci >= 0 ? COLORS[ci % COLORS.length] : 'var(--track)'}` }, '● '), metricInfo(x).short, h('span', { class: 'dim small' }, ' ' + unitOf(x, F))),
              h('td', null, fmt(x, valueAt(data[x], cursor), F)), h('td', null, fmt(x, s.lo, F)), h('td', null, fmt(x, s.sum / s.n, F)), h('td', null, fmt(x, s.hi, F)));
          })));
      });
    }
    const pick = (e) => { if (e.type === 'pointermove' && !e.buttons) return; const [t0, t1] = range(); cursor = timeAt(canvas, e.clientX, t0, t1); slider.value = String(cursor); paint(); };
    canvas.addEventListener('pointerdown', pick);
    canvas.addEventListener('pointermove', pick);

    const name = 'moto-' + fileStamp(meta.start);
    fill(body, h('div', { class: 'stack' },
      h('div', { class: 'row' }, h('a', { class: 'btn', href: '#/history' }, '‹ Danh sách'),
        h('div', { class: 'grow' }, h('b', null, fmtDateTime(meta.start)), h('div', { class: 'hint' }, duration(meta.end - meta.start) + (meta.sim ? ' · mô phỏng' : '') + (meta.vehicle ? ' · ' + meta.vehicle.name : '')))),
      h('div', { class: 'row' }, winSeg),
      h('div', { class: 'card chart-box' }, canvas), slider, at, legend, table,
      h('div', { class: 'row wraprow' },
        h('button', { class: 'btn primary grow', onclick: () => { ctx.connect(ReplayTransport, { text: sessionToJsonl(meta, rows), name: 'Phiên ' + fmtDateTime(meta.start) }).then(() => ctx.go('live')); } }, icon('play'), 'Phát lại'),
        h('button', { class: 'btn grow', onclick: () => download(name + '.csv', sessionToCsv(meta, rows), 'text/csv') }, icon('download'), '.csv'),
        h('button', { class: 'btn grow', onclick: () => download(name + '.jsonl', sessionToJsonl(meta, rows), 'application/x-ndjson') }, icon('download'), '.jsonl'))));
    drawLegend(); paint();
    repaint = paint;
    window.addEventListener('resize', repaint);
  })();
  return () => { alive = false; cancelAnimationFrame(raf); if (repaint) window.removeEventListener('resize', repaint); };
}
