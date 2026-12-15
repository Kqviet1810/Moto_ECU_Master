// ecu.js - trang ECU: tiến trình dò và kết nối giữa thiết bị với xe, các thông số nhận diện.
import { h, fill } from './dom.js';
import { STATE } from './live.js';

const STAGES = [['pre', 'Chuẩn bị'], ['wake', 'Đánh thức'], ['identify', 'Nhận diện'], ['tables', 'Dò bảng'], ['layout', 'Bố cục'], ['done', 'Xong']];
const FAIL = { none: '', stuck: 'Đường K bị kéo thấp', busy: 'Đường K đang bận', noresp: 'ECU không trả lời', abort: 'Đã hủy', block: 'Bị chặn bởi an toàn' };
const VERDICT = { none: 'Không dùng', ambiguous: 'Chưa chắc', confident: 'Chắc chắn' };

export const ecuPage = {
  id: 'ecu', label: 'ECU', icon: 'chip',
  mount(root, ctx) {
    const { store, session } = ctx;
    const head = h('div', { class: 'row' }), stepsEl = h('div', { class: 'steps' }), prog = h('div', { class: 'tile-bar' }, h('b')), kv = h('dl', { class: 'kv' });
    const btnGo = h('button', { class: 'btn primary', onclick: () => session.command('ecu_connect', { backend: store.hello?.sim ? 'sim' : 'kline' }) }, 'Kết nối ECU');
    const btnStop = h('button', { class: 'btn danger', onclick: () => session.command(store.link?.state === 'probing' ? 'ecu_cancel' : 'ecu_disconnect') }, 'Hủy');
    root.append(h('div', { class: 'wrap stack' },
      h('div', { class: 'card stack' }, head, stepsEl, prog),
      h('div', { class: 'row' }, btnGo, btnStop),
      h('div', { class: 'card' }, h('h3', { class: 'h' }, 'Thông tin phiên'), kv),
      h('div', { class: 'hint' }, 'Chỉ đọc dữ liệu. Thiết bị không ghi hay xóa gì trong ECU.')));

    function render() {
      const L = store.link, dev = session.state === 'ready' || session.state === 'stalled';
      const st = L?.state || 'idle';
      fill(head, h('span', { class: 'dot ' + (st === 'connected' ? 'good' : st === 'probing' ? 'warn blink' : st === 'idle' ? '' : 'bad') }),
        h('b', null, dev ? STATE[st] || st : 'Chưa kết nối thiết bị'),
        h('span', { class: 'grow' }), L?.sim ? h('span', { class: 'tag hot' }, 'MÔ PHỎNG') : null,
        L && L.fail && L.fail !== 'none' ? h('span', { class: 'conn-why' }, FAIL[L.fail] || L.fail) : null);
      const idx = L ? STAGES.findIndex(([k]) => k === L.stage) : -1;
      fill(stepsEl, ...STAGES.map(([k, name], i) => h('div', { class: 'step' + (st === 'connected' || i < idx ? ' done' : i === idx ? (st === 'failed' ? ' fail' : ' cur') : '') }, h('i'), name)));
      const [d, t] = L?.tables || [0, 0];
      prog.firstChild.style.width = (t ? d / t * 100 : 0) + '%';
      btnGo.disabled = !dev || st === 'probing' || st === 'connected';
      btnStop.disabled = !dev || (st !== 'probing' && st !== 'connected');
      btnStop.textContent = st === 'probing' ? 'Hủy dò' : 'Ngắt ECU';
      const rows = L ? [
        ['Lần thử', L.attempt ? `${L.attempt}/${L.attempt_max}` : '-'], ['Bảng đã dò', t ? `${d}/${t}` : '-'],
        ['Mã ECM', L.ecm || '-'], ['Nhãn ECM', L.ecm_label || '-'], ['Hồ sơ (profile)', L.profile || '-'],
        ['Bố cục', L.layout || '-'], ['Mức chắc chắn', VERDICT[L.verdict] || '-'],
        ['Tín hiệu xác nhận / ứng viên', `${L.conf ?? 0} / ${L.cand ?? 0}`], ['Khung đã nhận', L.frames ?? 0], ['Số lần nối lại', L.reconn ?? 0],
      ] : [];
      fill(kv, ...rows.flatMap(([a, b]) => [h('dt', null, a), h('dd', null, String(b))]));
    }
    render();
    const off = [store.on('link', render), session.on('state', render), store.on('hello', render)];
    return () => off.forEach((f) => f());
  },
};
