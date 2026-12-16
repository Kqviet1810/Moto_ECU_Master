// ecu.js - trang ECU, ba mục: Kết nối (tiến trình dò và thông số nhận diện), Xe của tôi, Thư viện đời xe và ECU.
import { isSimData } from '../core/protocol.js';
import { h, fill, badge } from './dom.js';
import { STATE } from './live.js';
import { loadKb } from './kb.js';
import { findByEcm, modelById, genYears, CONF } from '../core/library.js';
import { mountLibrary } from './library.js';
import { mountVehicles } from './vehicle.js';

const STAGES = [['pre', 'Chuẩn bị đường truyền'], ['wake', 'Đánh thức ECU'], ['identify', 'Nhận diện ECU'], ['tables', 'Dò bảng dữ liệu'], ['layout', 'Chọn bố cục giải mã'], ['done', 'Sẵn sàng']];
const FAIL = { none: '', stuck: 'Đường K bị kéo thấp', busy: 'Đường K đang bận', noresp: 'ECU không trả lời', abort: 'Đã hủy', block: 'Bị chặn bởi an toàn' };
const VERDICT = { none: 'Không dùng', ambiguous: 'Chưa chắc', confident: 'Chắc chắn' };
const SECTIONS = [['', 'Kết nối'], ['xe', 'Xe của tôi'], ['lib', 'Thư viện']];

export const ecuPage = {
  id: 'ecu', label: 'ECU', icon: 'chip',
  mount(root, ctx) {
    const sub = ctx.args[0] || '';
    const body = h('div');
    const seg = h('div', { class: 'seg' }, SECTIONS.map(([k, name]) =>
      h('button', { type: 'button', 'aria-pressed': String(k === sub), onclick: () => ctx.go(k ? 'ecu/' + k : 'ecu') }, name)));
    root.append(h('div', { class: 'wrap stack' }, h('div', { class: 'row' }, seg), body));
    if (sub === 'lib') return mountLibrary(body, ctx, ctx.args.slice(1));
    if (sub === 'xe') return mountVehicles(body, ctx, ctx.args.slice(1));
    return mountStatus(body, ctx);
  },
};

// Nguồn ECU khi nhờ thiết bị kết nối: thiết bị ảo trên trang thì luôn mô phỏng; thiết bị thật thì người dùng chọn.
export const ecuBackend = (store) => (store.hello?.sim ? 'sim' : store.settings.backend === 'sim' ? 'sim' : 'kline');

function mountStatus(root, ctx) {
  const { store, session, vehicles } = ctx;
  const head = h('div', { class: 'row' }), steps = h('ul', { class: 'timeline' }), prog = h('div', { class: 'bar' }, h('b')), kv = h('dl', { class: 'kv' });
  const match = h('div'), car = h('div');
  const btnGo = h('button', { class: 'btn primary grow', onclick: () => session.command('ecu_connect', { backend: ecuBackend(store) }) }, 'Kết nối ECU');
  const source = h('div', { class: 'set-row', hidden: true }, h('div', null, h('b', null, 'Nguồn ECU'), h('div', { class: 'hint' }, 'Mô phỏng trong chip dùng để thử khi chưa có xe')),
    h('div', { class: 'seg' }, [['kline', 'Xe thật'], ['sim', 'Mô phỏng']].map(([v, label]) => h('button', { type: 'button', 'data-v': v, onclick: () => { store.set('backend', v); render(); } }, label))));
  const btnStop = h('button', { class: 'btn danger grow', onclick: () => session.command(store.link?.state === 'probing' ? 'ecu_cancel' : 'ecu_disconnect') }, 'Ngắt ECU');
  root.append(h('div', { class: 'two' },
    h('div', { class: 'card' }, head, steps, prog, h('div', { class: 'row', style: 'margin-top:16px' }, btnGo, btnStop), source),
    h('div', { class: 'stack' }, car, match,
      h('div', { class: 'card' }, h('h3', { class: 'h' }, 'Thông tin phiên'), kv),
      h('div', { class: 'hint' }, 'Chỉ đọc dữ liệu. Thiết bị không ghi hay xóa gì trong ECU.'))));

  let db = null, alive = true;
  loadKb('vehicles').then((x) => { db = x; if (alive) render(); }).catch(() => { });

  function render() {
    const L = store.link, dev = session.state === 'ready' || session.state === 'stalled';
    const st = dev ? L?.state || 'idle' : 'idle';
    const tone = st === 'connected' ? 'good' : st === 'probing' ? 'warn' : st === 'idle' ? '' : 'bad';
    fill(head, badge('chip', tone),
      h('div', { class: 'grow' }, h('b', null, dev ? 'ECU: ' + (STATE[st] || st) : 'Chưa kết nối thiết bị'),
        h('div', { class: 'hint' }, L?.fail && L.fail !== 'none' ? FAIL[L.fail] || L.fail : L?.ecm_label || 'Đường K-line')),
      dev && isSimData(store.hello, L) ? h('span', { class: 'tag hot' }, 'Mô phỏng') : null);
    const idx = dev && L ? STAGES.findIndex(([k]) => k === L.stage) : -1;
    fill(steps, STAGES.map(([, name], i) => {
      const done = st === 'connected' || i < idx;
      const cls = done ? 'done' : i === idx ? (st === 'failed' ? 'fail' : 'cur') : '';
      return h('li', { class: cls }, h('i', null, done ? '✓' : i + 1), name);
    }));
    const [d, t] = (dev && L?.tables) || [0, 0];
    prog.firstChild.style.width = (t ? d / t * 100 : 0) + '%';
    btnGo.hidden = st === 'probing' || st === 'connected';
    btnGo.disabled = !dev;
    btnStop.hidden = !btnGo.hidden;
    source.hidden = !dev || !!store.hello?.sim || st === 'connected' || st === 'probing';
    source.querySelectorAll('button').forEach((b) => b.setAttribute('aria-pressed', String(b.dataset.v === ecuBackend(store))));
    btnStop.textContent = st === 'probing' ? 'Hủy dò' : 'Ngắt ECU';
    const rows = L && dev ? [
      ['Lần thử', L.attempt ? `${L.attempt}/${L.attempt_max}` : '-'], ['Bảng đã dò', t ? `${d}/${t}` : '-'],
      ['Mã ECM', L.ecm || '-'], ['Nhãn ECM', L.ecm_label || '-'], ['Hồ sơ', L.profile || '-'],
      ['Bố cục', L.layout || '-'], ['Mức chắc chắn', VERDICT[L.verdict] || '-'],
      ['Tín hiệu xác nhận / ứng viên', `${L.conf ?? 0} / ${L.cand ?? 0}`], ['Khung đã nhận', L.frames ?? 0], ['Số lần nối lại', L.reconn ?? 0],
    ] : [['Trạng thái', 'Chưa có dữ liệu']];
    fill(kv, rows.flatMap(([a, b]) => [h('dt', null, a), h('dd', null, String(b))]));

    // ECM ID ECU báo về có trùng mục nào trong thư viện không
    const hit = db && dev && st === 'connected' ? findByEcm(db, L?.ecm) : null;
    fill(match, hit ? h('a', { class: 'card car-card on', href: `#/ecu/lib/${hit.gen.model}/${hit.gen.id}` },
      h('div', { class: 'row' }, badge('check', 'good'), h('div', { class: 'grow' }, h('b', null, 'Khớp thư viện: ' + hit.ecu.part),
        h('div', { class: 'hint' }, `${modelById(db, hit.gen.model).name} ${genYears(hit.gen)} · ${CONF[hit.ecu.conf].label}`)), h('span', { class: 'dim' }, '›'))) : null);

    const v = vehicles.active();
    fill(car, h('a', { class: 'card car-card', href: '#/ecu/xe' }, h('div', { class: 'row' }, badge('gauge'),
      h('div', { class: 'grow' }, h('b', null, v ? v.name : 'Chưa chọn xe'), h('div', { class: 'hint' }, v ? [modelById(db || { models: [] }, v.model)?.name, v.year].filter(Boolean).join(' · ') : 'Chọn dòng xe và đời xe')),
      h('span', { class: 'dim' }, '›'))));
  }
  render();
  const off = [store.on('link', render), session.on('state', render), store.on('hello', render), vehicles.on('change', render)];
  return () => { alive = false; off.forEach((f) => f()); };
}
