// ecu.js - trang ECU: tiến trình dò và kết nối giữa thiết bị với xe, các thông số nhận diện.
import { h, fill, badge } from './dom.js';
import { STATE } from './live.js';

const STAGES = [['pre', 'Chuẩn bị đường truyền'], ['wake', 'Đánh thức ECU'], ['identify', 'Nhận diện ECU'], ['tables', 'Dò bảng dữ liệu'], ['layout', 'Chọn bố cục giải mã'], ['done', 'Sẵn sàng']];
const FAIL = { none: '', stuck: 'Đường K bị kéo thấp', busy: 'Đường K đang bận', noresp: 'ECU không trả lời', abort: 'Đã hủy', block: 'Bị chặn bởi an toàn' };
const VERDICT = { none: 'Không dùng', ambiguous: 'Chưa chắc', confident: 'Chắc chắn' };

export const ecuPage = {
  id: 'ecu', label: 'ECU', icon: 'chip',
  mount(root, ctx) {
    const { store, session } = ctx;
    const head = h('div', { class: 'row' }), steps = h('ul', { class: 'timeline' }), prog = h('div', { class: 'bar' }, h('b')), kv = h('dl', { class: 'kv' });
    const btnGo = h('button', { class: 'btn primary grow', onclick: () => session.command('ecu_connect', { backend: store.hello?.sim ? 'sim' : 'kline' }) }, 'Kết nối ECU');
    const btnStop = h('button', { class: 'btn danger grow', onclick: () => session.command(store.link?.state === 'probing' ? 'ecu_cancel' : 'ecu_disconnect') }, 'Ngắt ECU');
    root.append(h('div', { class: 'wrap two' },
      h('div', { class: 'card' }, head, steps, prog, h('div', { class: 'row', style: 'margin-top:16px' }, btnGo, btnStop)),
      h('div', { class: 'stack' },
        h('div', { class: 'card' }, h('h3', { class: 'h' }, 'Thông tin phiên'), kv),
        h('div', { class: 'hint' }, 'Chỉ đọc dữ liệu. Thiết bị không ghi hay xóa gì trong ECU.'))));

    function render() {
      const L = store.link, dev = session.state === 'ready' || session.state === 'stalled';
      const st = dev ? L?.state || 'idle' : 'idle';
      const tone = st === 'connected' ? 'good' : st === 'probing' ? 'warn' : st === 'idle' ? '' : 'bad';
      fill(head, badge('chip', tone),
        h('div', { class: 'grow' }, h('b', null, dev ? 'ECU: ' + (STATE[st] || st) : 'Chưa kết nối thiết bị'),
          h('div', { class: 'hint' }, L?.fail && L.fail !== 'none' ? FAIL[L.fail] || L.fail : L?.ecm_label || 'Đường K-line')),
        L?.sim && dev ? h('span', { class: 'tag hot' }, 'Mô phỏng') : null);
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
      btnStop.textContent = st === 'probing' ? 'Hủy dò' : 'Ngắt ECU';
      const rows = L && dev ? [
        ['Lần thử', L.attempt ? `${L.attempt}/${L.attempt_max}` : '-'], ['Bảng đã dò', t ? `${d}/${t}` : '-'],
        ['Mã ECM', L.ecm || '-'], ['Nhãn ECM', L.ecm_label || '-'], ['Hồ sơ', L.profile || '-'],
        ['Bố cục', L.layout || '-'], ['Mức chắc chắn', VERDICT[L.verdict] || '-'],
        ['Tín hiệu xác nhận / ứng viên', `${L.conf ?? 0} / ${L.cand ?? 0}`], ['Khung đã nhận', L.frames ?? 0], ['Số lần nối lại', L.reconn ?? 0],
      ] : [['Trạng thái', 'Chưa có dữ liệu']];
      fill(kv, rows.flatMap(([a, b]) => [h('dt', null, a), h('dd', null, String(b))]));
    }
    render();
    const off = [store.on('link', render), session.on('state', render), store.on('hello', render)];
    return () => off.forEach((f) => f());
  },
};
