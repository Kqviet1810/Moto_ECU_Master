// storage.js - "Thẻ nhớ": xe và phiên đo đã lưu TRONG thiết bị (thẻ SD, hoặc flash khi chưa có thẻ). Xem, ghim, đổi tên, tải về, xóa.
// Đây là dữ liệu của chính thiết bị (khác trang Lịch sử: phiên lưu trong trình duyệt). Chỉ máy đã ghép nối mới xem được.
// Không có thao tác nào đụng tới ECU: mọi lệnh chỉ đọc / sửa / xóa trên thẻ nhớ.
import { h, fill, icon, badge, downloadBytes } from './dom.js';
import { openSheet, closeSheet } from './sheet.js';
import { makeZip } from '../core/zip.js';

const RESULT = { ended: ['Đã kết thúc', 'good'], connected: ['Đang nối', 'good'], lost: ['Mất tín hiệu', 'warn'], failed: ['Dò thất bại', 'bad'], cancelled: ['Đã hủy', ''] };
const FILE_NAME = { 'meta.jsn': 'Tóm tắt phiên', 'chat.hex': 'Chat ECU (hex)', 'samples.csv': 'Số liệu 1 lần/giây', 'dtc.jsn': 'Mã lỗi', 'extra.jsn': 'Thông tin dò',
  'vehicle.jsn': 'Thông tin xe', 'profile.jsn': 'Hồ sơ ECU', 'changes.log': 'Thay đổi hồ sơ' };
const mb = (n) => (n >= 1024 ? (n / 1024).toFixed(1) + ' GB' : n + ' MB');
const dur = (s) => (s >= 60 ? `${Math.floor(s / 60)} phút ${s % 60} giây` : `${s} giây`);
const bytes = (n) => (n >= 1048576 ? (n / 1048576).toFixed(1) + ' MB' : n >= 1024 ? (n / 1024).toFixed(1) + ' KB' : n + ' B');
const pad6 = (n) => String(n).padStart(6, '0');
const dec = new TextDecoder();

export const storagePage = {
  id: 'store', label: 'Thẻ nhớ', hidden: true,
  mount(root, ctx) {
    const { session } = ctx;
    const wrap = h('div', { class: 'wrap stack' });
    root.append(wrap);
    let info = null, vehicles = [], open = new Set(), sessions = new Map(), busy = '', alive = true, err = '';
    const live = () => session.state === 'ready' || session.state === 'stalled';

    const call = async (op, args) => { try { return await session.stCall(op, args); } catch (e) { if (alive) ctx.toast(e.message, true); throw e; } };

    async function loadSessions(vid, more = false) {
      const cur = sessions.get(vid) || { rows: [], more: false };
      const m = await call('ses', { vid, skip: more ? cur.rows.length : 0 });
      const rows = more ? cur.rows.concat(m.s) : m.s;
      sessions.set(vid, { rows, more: m.more });
    }
    async function refresh(keep = true) {
      try {
        info = await session.stCall('info');
        vehicles = [];
        for (let skip = 0; ;) {
          const m = await session.stCall('veh', { skip });
          vehicles.push(...m.v); skip += m.v.length;
          if (!m.more || !m.v.length) break;
        }
        const want = keep ? [...open] : [];
        sessions.clear(); open = new Set();
        for (const vid of want) if (vid === '' || vehicles.some((v) => v.id === vid)) { open.add(vid); await loadSessions(vid); }
        err = '';
      } catch (e) { err = e.code === 'need_key' ? 'Cần mã ghép nối để xem dữ liệu trên thiết bị.' : e.code === 'nostore' ? 'Thiết bị chưa dựng được bộ nhớ lưu trữ.' : e.message; }
      if (alive) render();
    }

    async function act(label, fn) {
      if (busy) return;
      busy = label; render();
      try { await fn(); await refresh(); } catch { /* đã báo bằng toast */ }
      busy = ''; if (alive) render();
    }

    // ---- chi tiết một phiên ----
    async function showSession(vid, row) {
      const body = h('div', { class: 'stack' }, h('div', { class: 'hint' }, 'Đang đọc...'));
      openSheet(`Phiên #${row.q}`, body);
      try {
        const files = (await session.stCall('files', { vid, seq: row.q })).f;
        let meta = {}, dtc = null;
        try { meta = JSON.parse(dec.decode(await session.stFile(vid, row.q, 'meta.jsn'))); } catch { /* thiếu meta: vẫn liệt kê tệp */ }
        try { dtc = JSON.parse(dec.decode(await session.stFile(vid, row.q, 'dtc.jsn'))); } catch { /* không có */ }
        const kv = [];
        const add = (k, v) => { if (v !== '' && v != null) kv.push(h('dt', null, k), h('dd', null, v)); };
        add('Kết quả', (RESULT[meta.result] || [meta.result])[0]);
        add('Thời lượng', meta.dur_ms != null ? dur(Math.round(meta.dur_ms / 1000)) : '');
        add('Mã ECM', meta.ecm); add('Bố cục', meta.layout);
        add('Độ chắc chắn', { confident: 'Chắc chắn', ambiguous: 'Chưa rõ', none: '' }[meta.verdict]);
        add('Số khung nhận', meta.frames); add('Số lần nối lại', meta.reconn || '');
        add('Lý do lỗi', meta.fail && meta.fail !== 'none' ? { stuck: 'Đường K bị giữ thấp', busy: 'ECU bận', noresp: 'ECU không trả lời', abort: 'Đã hủy', block: 'Bị chặn' }[meta.fail] || meta.fail : '');
        add('Mã lỗi đã đọc', dtc?.read ? `${(dtc.cur || []).length} hiện tại, ${(dtc.sto || []).length} đã lưu` : '');
        add('Nguồn', meta.sim ? 'ECU mô phỏng' : 'ECU thật');
        add('Bản firmware', meta.fw); add('Ngày giờ', meta.clock ? new Date(meta.clock * 1000).toLocaleString('vi-VN') : 'Máy không có đồng hồ');
        const prog = h('div', { class: 'hint' });
        const dl = async (name) => {
          try { downloadBytes(`phien${pad6(row.q)}-${name}`, await session.stFile(vid, row.q, name, { onProgress: (a, b) => { prog.textContent = `${name}: ${Math.round(a * 100 / b)}%`; } }), 'application/octet-stream'); prog.textContent = ''; }
          catch (e) { prog.textContent = ''; ctx.toast(e.message, true); }
        };
        const zip = async () => {
          try {
            const out = [];
            for (const f of files) { prog.textContent = `Đang tải ${f.n}...`; out.push({ name: f.n, data: await session.stFile(vid, row.q, f.n) }); }
            downloadBytes(`phien${pad6(row.q)}.zip`, makeZip(out), 'application/zip'); prog.textContent = '';
          } catch (e) { prog.textContent = ''; ctx.toast(e.message, true); }
        };
        fill(body,
          h('dl', { class: 'kv' }, kv),
          row.red ? h('div', { class: 'hint' }, 'Phiên cũ đã được rút gọn để chừa chỗ: chỉ còn tóm tắt và mã lỗi.') : null,
          h('h3', { class: 'h' }, 'Tệp'),
          h('div', null, files.map((f) => h('div', { class: 'set-row' }, h('div', null, h('div', { style: 'font-weight:600' }, FILE_NAME[f.n] || f.n), h('div', { class: 'hint' }, `${f.n} · ${bytes(f.s)}`)),
            h('button', { class: 'btn', onclick: () => dl(f.n) }, icon('download'), 'Tải')))),
          prog,
          h('button', { class: 'btn primary block', onclick: zip }, icon('download'), 'Tải cả phiên (.zip)'));
      } catch (e) { fill(body, h('div', { class: 'hint' }, e.message)); }
    }

    function renameVehicle(v) {
      const input = h('input', { type: 'text', value: v.name, maxlength: '24', placeholder: 'Ví dụ: Air Blade của tôi', autocomplete: 'off' });
      const ok = () => { const name = input.value.trim(); closeSheet(); act('ren', () => call('ren', { vid: v.id, name })); };
      input.addEventListener('keydown', (e) => { if (e.key === 'Enter') ok(); });
      openSheet('Tên xe', h('label', { class: 'field' }, h('span', { class: 'dim small' }, 'Tên hiện trên thiết bị và web'), input),
        h('button', { class: 'btn primary block', style: 'margin-top:12px', onclick: ok }, 'Lưu'));
      input.focus();
    }

    function sessionRow(vid, r) {
      const [label, tone] = RESULT[r.r] || [r.r, ''];
      return h('div', { class: 'set-row ses' },
        h('button', { class: 'ses-main', type: 'button', onclick: () => showSession(vid, r) },
          h('div', { style: 'font-weight:650' }, `#${r.q}`, r.pin ? h('span', { class: 'pin', title: 'Đã ghim' }, ' 📌') : null),
          h('div', { class: 'tags' }, h('span', { class: 'tag ' + tone }, label), h('span', { class: 'tag' }, dur(r.d)), r.sim ? h('span', { class: 'tag warn' }, 'mô phỏng') : null, r.red ? h('span', { class: 'tag' }, 'rút gọn') : null)),
        h('div', { class: 'tags' },
          vid ? h('button', { class: 'btn small', onclick: () => act('pin', () => call('pin', { vid, seq: r.q, on: !r.pin })) }, r.pin ? 'Bỏ ghim' : 'Ghim') : null,
          h('button', { class: 'btn small danger', disabled: !!info?.rec, onclick: () => { if (confirm(`Xóa phiên #${r.q}? Không khôi phục được.`)) act('del', () => call('del', { vid, seq: r.q })); } }, 'Xóa')));
    }

    function group(vid, title, sub, extra) {
      const isOpen = open.has(vid), s = sessions.get(vid);
      return h('div', { class: 'card stack veh' },
        h('div', { class: 'row' },
          h('button', { class: 'veh-head', type: 'button', 'aria-expanded': String(isOpen), onclick: async () => {
            if (isOpen) open.delete(vid); else { open.add(vid); if (!sessions.has(vid)) { render(); try { await loadSessions(vid); } catch { open.delete(vid); } } }
            render();
          } }, h('div', { style: 'font-weight:700;font-size:16px' }, title), h('div', { class: 'hint' }, sub)),
          extra),
        isOpen ? h('div', null,
          s ? (s.rows.length ? s.rows.map((r) => sessionRow(vid, r)) : h('div', { class: 'hint' }, 'Chưa có phiên nào.')) : h('div', { class: 'hint' }, 'Đang đọc...'),
          s?.more ? h('button', { class: 'btn block', style: 'margin-top:10px', onclick: async () => { await loadSessions(vid, true); render(); } }, 'Xem thêm') : null) : null);
    }

    function render() {
      if (!live() || !session.canStore) {
        fill(wrap, h('div', { class: 'card empty' }, badge('card'),
          h('h2', { class: 'h' }, !live() ? 'Chưa nối thiết bị' : 'Thiết bị này chưa có phần lưu trữ'),
          !live() ? h('button', { class: 'btn primary', onclick: () => ctx.go('connect') }, 'Kết nối') : null));
        return;
      }
      if (err) { fill(wrap, h('div', { class: 'card empty' }, badge('card', 'warn'), h('h2', { class: 'h' }, 'Chưa đọc được'), h('div', { class: 'hint' }, err),
        h('button', { class: 'btn primary', onclick: () => refresh() }, 'Thử lại'))); return; }
      if (!info) { fill(wrap, h('div', { class: 'card empty' }, h('div', { class: 'hint' }, 'Đang đọc thiết bị...'))); return; }
      const used = info.total_mb - info.free_mb, pct = info.total_mb ? Math.round(used * 100 / info.total_mb) : 0;
      const sd = info.media === 'sd';
      fill(wrap,
        h('div', { class: 'card stack' },
          h('div', { class: 'row' }, badge('card', sd ? '' : 'warn'),
            h('div', { class: 'grow' }, h('div', { style: 'font-weight:700;font-size:17px' }, sd ? 'Thẻ SD' : 'Bộ nhớ trong chip'),
              h('div', { class: 'hint' }, `${mb(info.free_mb)} còn trống / ${mb(info.total_mb)}`)),
            info.rec ? h('span', { class: 'tag hot' }, 'Đang ghi phiên') : null),
          h('div', { class: 'bar ' + (pct > 90 ? 'bad' : pct > 75 ? 'warn' : '') }, h('b', { style: `width:${pct}%` })),
          h('div', { class: 'hint' }, `${info.veh} xe · ${info.ses} phiên · ${info.unm} chưa ra xe`),
          sd ? null : h('div', { class: 'conn-why' }, 'Chưa thấy thẻ SD: đang lưu tạm vào flash của chip nên chỉ giữ được vài phiên gần nhất. Cắm thẻ rồi khởi động lại thiết bị.'),
          info.save_fail ? h('div', { class: 'conn-why' }, 'Lần lưu phiên gần nhất bị lỗi. Kiểm tra thẻ còn chỗ trống và không bị khóa.') : null,
          h('div', { class: 'set-row' }, h('div', null, h('div', { style: 'font-weight:600' }, 'Lưu cả phiên ECU mô phỏng'), h('div', { class: 'hint' }, 'Mặc định chỉ lưu khi nối xe thật.')),
            h('input', { type: 'checkbox', class: 'switch', checked: !!info.rec_sim, 'aria-label': 'Lưu cả phiên mô phỏng', onchange: (e) => act('sim', () => call('sim', { on: e.target.checked })) }))),
        h('h2', { class: 'h', style: 'margin:6px 4px 0' }, 'Xe của tôi'),
        vehicles.length ? vehicles.map((v) => group(v.id, v.name || (v.lab ? `Xe ${v.lab}` : 'Xe chưa đặt tên'), `${v.ecm}${v.lab ? ' · ' + v.lab : ''} · ${v.n} phiên`,
          h('button', { class: 'btn small', onclick: () => renameVehicle(v) }, 'Tên'))) : h('div', { class: 'card empty' }, h('div', { class: 'hint' }, 'Chưa có xe nào. Nối ECU thật một lần là thiết bị tự tạo xe và lưu phiên.')),
        info.unm ? group('', 'Chưa ra xe', 'Dò thất bại hoặc chưa nhận ra ECU. Vẫn giữ chat hex để phân tích.', null) : null,
        h('div', { class: 'card stack' }, h('h3', { class: 'h' }, 'Dọn dẹp'),
          h('div', { class: 'hint' }, 'Thiết bị tự giữ 20 phiên đầy đủ gần nhất của mỗi xe và luôn chừa 1 GB trống. Phiên đã ghim không bao giờ bị xóa tự động.'),
          h('div', { class: 'tags' },
            vehicles.length ? h('button', { class: 'btn danger', disabled: !!info.rec, onclick: pickVehicleToDelete }, 'Xóa một xe...') : null,
            h('button', { class: 'btn danger', disabled: !!info.rec, onclick: formatAll }, 'Xóa sạch dữ liệu')),
          info.rec ? h('div', { class: 'hint' }, 'Đang ghi một phiên: chờ phiên kết thúc mới xóa được.') : null),
        busy ? h('div', { class: 'hint' }, 'Đang xử lý...') : null);
    }

    function pickVehicleToDelete() {
      openSheet('Xóa xe nào?', h('div', null, vehicles.map((v) => h('div', { class: 'set-row' }, h('div', null, h('b', null, v.name || v.lab || v.id), h('div', { class: 'hint' }, `${v.n} phiên`)),
        h('button', { class: 'btn danger small', onclick: () => { closeSheet(); if (confirm(`Xóa xe "${v.name || v.id}" cùng ${v.n} phiên? Không khôi phục được.`)) act('delveh', () => call('delveh', { vid: v.id })); } }, 'Xóa')))));
    }
    function formatAll() {
      const input = h('input', { type: 'text', placeholder: 'Gõ XOA để xác nhận', autocomplete: 'off', autocapitalize: 'characters' });
      const ok = () => { if (input.value.trim().toUpperCase() !== 'XOA') { ctx.toast('Gõ đúng chữ XOA để xác nhận', true); return; } closeSheet(); act('fmt', () => call('fmt', { confirm: 'FORMAT' })); };
      openSheet('Xóa sạch dữ liệu', h('div', { class: 'hint' }, 'Xóa mọi xe, mọi phiên và hồ sơ ECU trên thiết bị. Không khôi phục được. Tệp khác trên thẻ không bị đụng tới.'),
        h('label', { class: 'field', style: 'margin-top:12px' }, input), h('button', { class: 'btn danger block', style: 'margin-top:12px', onclick: ok }, 'Xóa sạch'));
      input.focus();
    }

    const off = [
      session.on('state', (s) => { if (s === 'ready') refresh(); else render(); }),
      session.on('auth', () => refresh()),
    ];
    render();
    if (live() && session.canStore) refresh();
    const timer = setInterval(() => { if (live() && session.canStore && !busy && !err) session.stCall('info').then((m) => { info = m; render(); }).catch(() => { }); }, 15000);
    return () => { alive = false; clearInterval(timer); off.forEach((f) => f()); };
  },
};
