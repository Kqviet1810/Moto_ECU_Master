// ecu.js - trang ECU, ba mục: Kết nối (tiến trình dò và thông số nhận diện), Xe của tôi, Thư viện đời xe và ECU.
import { isSimData } from '../core/protocol.js';
import { h, fill, badge, icon } from './dom.js';
import { STATE } from './live.js';
import { loadKb } from './kb.js';
import { findByEcm, modelById, genYears, CONF } from '../core/library.js';
import { mountLibrary } from './library.js';
import { mountVehicles } from './vehicle.js';

const STAGES = [['pre', 'Chuẩn bị đường truyền'], ['wake', 'Đánh thức ECU'], ['identify', 'Nhận diện ECU'], ['tables', 'Dò bảng dữ liệu'], ['layout', 'Chọn bố cục giải mã'], ['done', 'Sẵn sàng']];
const FAIL = { none: '', stuck: 'Đường K bị kéo thấp', busy: 'Đường K đang bận', noresp: 'ECU không trả lời', abort: 'Đã hủy', block: 'Bị chặn bởi an toàn' };
const VERDICT = { none: 'Không dùng', ambiguous: 'Chưa chắc', confident: 'Chắc chắn' };
const HINTS = ['Giắc cắm chặt vào cổng chẩn đoán của xe', 'Khóa điện đang ở vị trí ON', 'Thử chọn đúng đời xe rồi bấm Dò lại'];
const PREP = ['Tắt máy, bật khóa điện sang ON', 'Cắm giắc chẩn đoán vào xe', 'Nhấn Bắt đầu, máy tự dò ECU'];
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

// ---- theo dõi quá trình dò ECU: nhớ các bước kể cả khi chưa mở trang này (tạo một lần, dùng lại mỗi lần mở trang) ----
const trace = { attached: false, startedAt: 0, endedAt: 0, events: [], last: {} };
function track(store) {
  if (trace.attached) return;
  trace.attached = true;
  const stageName = (k) => (STAGES.find(([x]) => x === k) || [k, k])[1];
  store.on('link', (L) => {
    const now = Date.now(), p = trace.last, t = () => (trace.startedAt ? now - trace.startedAt : 0);
    if (L.state === 'probing' && p.state !== 'probing') { trace.startedAt = now; trace.endedAt = 0; trace.events = [{ t: 0, text: 'Bắt đầu dò ECU' }]; trace.last = {}; }
    if (L.state === 'probing') {
      if (L.stage !== p.stage && L.stage !== 'none') trace.events.push({ t: t(), text: stageName(L.stage) });
      if (L.stage === 'wake' && (L.attempt !== p.attempt || L.wake !== p.wake) && L.attempt) {
        trace.events.push({ t: t(), text: `Đánh thức kiểu ${L.wake || '?'} · lần ${L.attempt}/${L.attempt_max}` });
      }
    } else if (L.state !== p.state && trace.startedAt && !trace.endedAt && ['connected', 'failed', 'lost', 'idle'].includes(L.state)) {
      trace.endedAt = now;
      trace.events.push({ t: t(), text: L.state === 'connected' ? 'Đã kết nối ECU' : L.state === 'failed' ? 'Không dò được' + (L.fail && L.fail !== 'none' ? ': ' + (FAIL[L.fail] || L.fail) : '') : L.state === 'lost' ? 'Mất tín hiệu ECU' : 'Đã ngắt ECU' });
    }
    trace.last = { state: L.state, stage: L.stage, attempt: L.attempt, wake: L.wake };
  });
}
const mmss = (ms) => { const s = Math.max(0, Math.round(ms / 1000)); return Math.floor(s / 60) + ':' + String(s % 60).padStart(2, '0'); };
const sec1 = (ms) => (ms / 1000).toFixed(1).replace('.', ',') + ' s';

function mountStatus(root, ctx) {
  const { store, session, vehicles } = ctx;
  track(store);
  const hero = h('div', { class: 'card ecu-hero' }), prep = h('div', { class: 'card' }), steps = h('ul', { class: 'timeline' }), prog = h('div', { class: 'bar' }, h('b')), kv = h('dl', { class: 'kv' });
  const flow = h('div', { class: 'card' }, steps, prog);
  const match = h('div'), car = h('div'), logCard = h('div'), hintsCard = h('div');
  const source = h('div', { class: 'set-row', hidden: true }, h('div', null, h('b', null, 'Nguồn ECU'), h('div', { class: 'hint' }, 'Mô phỏng trong chip dùng để thử khi chưa có xe.')),
    h('div', { class: 'seg' }, [['kline', 'Xe thật'], ['sim', 'Mô phỏng']].map(([v, label]) => h('button', { type: 'button', 'data-v': v, onclick: () => { store.set('backend', v); render(); } }, label))));
  const go = () => session.command('ecu_connect', { backend: ecuBackend(store) });
  root.append(h('div', { class: 'two' },
    h('div', { class: 'stack' }, hero, prep, hintsCard, flow, source),
    h('div', { class: 'stack' }, car, match, h('div', { class: 'card' }, h('h3', { class: 'h' }, 'Thông tin phiên'), kv), logCard,
      h('div', { class: 'hint' }, 'Chỉ đọc dữ liệu. Thiết bị không ghi hay xóa gì trong ECU.'))));

  let db = null, alive = true, autoTimer = 0, prevSt = null;
  loadKb('vehicles').then((x) => { db = x; if (alive) render(); }).catch(() => { });

  function phase() {
    const ss = session.state;
    if (ss === 'connecting') return 'connecting';
    if (ss === 'handshake') return 'handshake';
    if (ss !== 'ready' && ss !== 'stalled') return 'nodevice';
    return store.link?.state || 'idle';
  }

  function render() {
    const L = store.link, ph = phase(), dev = ph !== 'nodevice' && ph !== 'connecting' && ph !== 'handshake';
    const probing = ph === 'probing', ok = ph === 'connected', bad = ph === 'failed' || ph === 'lost', idle = ph === 'idle';
    const sim = dev && isSimData(store.hello, L);
    const tone = ok ? 'good' : probing || ph === 'connecting' || ph === 'handshake' ? 'warn' : bad ? 'bad' : '';
    const transport = session.name || session.transportId || 'thiết bị';

    // --- thẻ trạng thái lớn ---
    const [title, sub, ic] = {
      nodevice: ['Chưa nối thiết bị', 'Chọn cách nối (USB, Bluetooth, WiFi...) để bắt đầu.', 'link'],
      connecting: ['Đang nối thiết bị...', 'Đường truyền: ' + transport, 'link'],
      handshake: ['Đang bắt tay với thiết bị...', 'Kiểm tra phiên bản giao thức và mã ghép nối.', 'link'],
      idle: ['Sẵn sàng dò ECU', 'Thiết bị đã nối. Làm theo các bước rồi nhấn Bắt đầu.', 'chip'],
      probing: ['Đang dò ECU...', (STAGES.find(([k]) => k === L?.stage) || [0, 'Đang chuẩn bị'])[1] + (L?.attempt ? ` · lần ${L.attempt}/${L.attempt_max}` : ''), 'chip'],
      connected: ['Đã kết nối ECU', L?.ecm_label || L?.ecm || 'Đang đọc số liệu', 'check'],
      failed: ['Không dò được ECU', (L?.fail && L.fail !== 'none' ? FAIL[L.fail] || L.fail : 'ECU không trả lời'), 'warn'],
      lost: ['Mất tín hiệu ECU', 'Kiểm tra giắc cắm và khóa điện, ECU sẽ tự nối lại nếu còn tín hiệu.', 'warn'],
    }[ph] || ['ECU', '', 'chip'];
    const stIdx = dev && L ? STAGES.findIndex(([k]) => k === L.stage) : -1;
    const [d, t] = (dev && L?.tables) || [0, 0];
    const frac = ok ? 1 : probing ? Math.max(0.02, (Math.max(stIdx, 0) + (L?.stage === 'tables' && t ? d / t : 0)) / STAGES.length) : 0;
    const timer = h('span', { class: 'ecu-timer', 'data-live': probing ? '1' : '' }, trace.startedAt && (probing || ok || bad) ? mmss((trace.endedAt || Date.now()) - trace.startedAt) : '');
    const btns = [];
    if (ph === 'nodevice') btns.push(h('a', { class: 'btn primary grow', href: '#/connect' }, 'Chọn cách kết nối'));
    if (idle || bad) btns.push(h('button', { class: 'btn primary grow', onclick: go }, icon('play'), bad ? 'Dò lại' : 'Bắt đầu dò ECU'));
    if (probing) btns.push(h('button', { class: 'btn danger grow', onclick: () => session.command('ecu_cancel') }, 'Hủy dò'));
    if (ok) btns.push(h('button', { class: 'btn primary grow', onclick: () => ctx.go('live') }, icon('gauge'), 'Xem số liệu'),
      h('button', { class: 'btn danger', onclick: () => session.command('ecu_disconnect') }, 'Ngắt ECU'));
    if (bad && ph === 'lost') btns.push(h('button', { class: 'btn danger', onclick: () => session.command('ecu_disconnect') }, 'Ngắt ECU'));
    fill(hero, h('div', { class: 'row' }, badge(ic, tone),
      h('div', { class: 'grow' }, h('div', { class: 'ecu-title' }, title), h('div', { class: 'hint' }, sub)), timer, sim ? h('span', { class: 'tag hot' }, 'Mô phỏng') : null),
      probing || ok ? h('div', { class: 'bar ' + tone, style: 'margin-top:14px' }, (() => { const b = h('b'); b.style.width = Math.round(frac * 100) + '%'; return b; })()) : null,
      btns.length ? h('div', { class: 'row', style: 'margin-top:14px' }, btns) : null,
      ok && autoTimer ? h('div', { class: 'hint', style: 'margin-top:10px' }, 'Tự chuyển sang số liệu sau vài giây...') : null);
    hero.className = 'card ecu-hero ' + tone;

    // --- chuẩn bị (chỉ khi chưa dò) ---
    prep.hidden = !(idle || ph === 'nodevice' || ph === 'connecting' || ph === 'handshake');
    fill(prep, h('h3', { class: 'h' }, 'Chuẩn bị'), h('ol', { class: 'prep' }, PREP.map((x) => h('li', null, h('i'), x))),
      h('div', { class: 'hint' }, 'Chỉ đọc dữ liệu, không ghi hay xóa gì trong ECU.'));

    // --- gợi ý khi dò không được ---
    fill(hintsCard, bad ? h('div', { class: 'card hints' }, h('h3', { class: 'h' }, 'Kiểm tra lại'), h('ul', null, HINTS.map((x) => h('li', null, x)))) : null);

    // --- các bước dò ---
    flow.hidden = !(probing || ok || bad);
    const done = (i) => ok || i < stIdx;
    fill(steps, STAGES.map(([k, name], i) => {
      const cls = done(i) ? 'done' : i === stIdx ? (ph === 'failed' ? 'fail' : 'cur') : '';
      const extra = k === 'wake' && L?.wake && stIdx >= i ? ` · kiểu ${L.wake}` : k === 'tables' && t && stIdx >= i ? ` · ${d}/${t}` : k === 'identify' && L?.ecm && stIdx >= i ? ' · ' + (L.ecm_label || L.ecm) : '';
      return h('li', { class: cls }, h('i', null, done(i) ? '✓' : i + 1), name + extra);
    }));
    prog.firstChild.style.width = (t ? d / t * 100 : 0) + '%';
    prog.hidden = !(probing && L?.stage === 'tables');

    source.hidden = !dev || !!store.hello?.sim || ok || probing;
    source.querySelectorAll('button').forEach((b) => b.setAttribute('aria-pressed', String(b.dataset.v === ecuBackend(store))));

    const rows = L && dev ? [
      ['Lần thử', L.attempt ? `${L.attempt}/${L.attempt_max}` : '-'], ['Kiểu đánh thức', L.wake || '-'], ['Bảng đã dò', t ? `${d}/${t}` : '-'],
      ['Mã ECM', L.ecm || '-'], ['Nhãn ECM', L.ecm_label || '-'], ['Hồ sơ', L.profile || '-'],
      ['Bố cục', L.layout || '-'], ['Mức chắc chắn', VERDICT[L.verdict] || '-'],
      ['Tín hiệu xác nhận / ứng viên', `${L.conf ?? 0} / ${L.cand ?? 0}`], ['Khung đã nhận', L.frames ?? 0], ['Số lần nối lại', L.reconn ?? 0],
    ] : [['Trạng thái', 'Chưa có dữ liệu']];
    fill(kv, rows.flatMap(([a, b]) => [h('dt', null, a), h('dd', null, String(b))]));

    // nhật ký các bước của lần dò gần nhất
    fill(logCard, trace.events.length ? h('div', { class: 'card' }, h('h3', { class: 'h' }, 'Nhật ký dò'),
      h('ul', { class: 'evlog' }, trace.events.slice(-14).map((e) => h('li', null, h('span', null, sec1(e.t)), e.text)))) : null);

    // ECM ID ECU báo về có trùng mục nào trong thư viện không
    const hit = db && ok ? findByEcm(db, L?.ecm) : null;
    fill(match, hit ? h('a', { class: 'card car-card on', href: `#/ecu/lib/${hit.gen.model}/${hit.gen.id}` },
      h('div', { class: 'row' }, badge('check', 'good'), h('div', { class: 'grow' }, h('b', null, 'Khớp thư viện: ' + hit.ecu.part),
        h('div', { class: 'hint' }, `${modelById(db, hit.gen.model).name} ${genYears(hit.gen)} · ${CONF[hit.ecu.conf].label}`)), h('span', { class: 'dim' }, '›'))) : null);

    const v = vehicles.active();
    fill(car, h('a', { class: 'card car-card', href: '#/ecu/xe' }, h('div', { class: 'row' }, badge('gauge'),
      h('div', { class: 'grow' }, h('b', null, v ? v.name : 'Chưa chọn xe'), h('div', { class: 'hint' }, v ? [modelById(db || { models: [] }, v.model)?.name, v.year].filter(Boolean).join(' · ') || 'Chọn xe để dò nhanh hơn' : 'Không bắt buộc: máy tự nhận diện ECU. Chọn xe chỉ để thử trước cho nhanh.')),
      h('span', { class: 'dim' }, '›'))));

    // dò xong lúc đang xem trang này → tự sang số liệu sau 2,5 giây (hủy nếu rời trang hoặc trạng thái đổi)
    if (prevSt === 'probing' && ph === 'connected' && !autoTimer) { autoTimer = setTimeout(() => { autoTimer = 0; if (alive) ctx.go('live'); }, 2500); render(); return; }
    if (ph !== 'connected' && autoTimer) { clearTimeout(autoTimer); autoTimer = 0; }
    prevSt = ph;
  }
  render();
  prevSt = phase();
  const tick = setInterval(() => { const el = root.querySelector('.ecu-timer[data-live="1"]'); if (el && trace.startedAt) el.textContent = mmss(Date.now() - trace.startedAt); }, 500);
  const off = [store.on('link', render), session.on('state', render), store.on('hello', render), vehicles.on('change', render)];
  return () => { alive = false; clearInterval(tick); clearTimeout(autoTimer); off.forEach((f) => f()); };
}
