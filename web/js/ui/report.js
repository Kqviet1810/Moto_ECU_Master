// report.js - trang báo cáo chẩn đoán: xem trước, in ra PDF, lưu thành ảnh, chia sẻ cho thợ.
import { h, fill, icon } from './dom.js';
import { buildReport } from '../core/report.js';
import { modelById, genById } from '../core/library.js';
import { loadKb } from './kb.js';

const W = 900, PAD = 40, KEY_W = 260;

// Ngắt chữ theo bề rộng; từ dài hơn cả dòng thì cắt theo ký tự.
function wrap(g, text, width) {
  const out = [];
  for (const para of String(text).split('\n')) {
    let line = '';
    for (const word of para.split(' ')) {
      const next = line ? line + ' ' + word : word;
      if (g.measureText(next).width <= width) { line = next; continue; }
      if (line) out.push(line);
      line = word;
      while (g.measureText(line).width > width && line.length > 1) {
        let n = line.length - 1;
        while (n > 1 && g.measureText(line.slice(0, n)).width > width) n--;
        out.push(line.slice(0, n)); line = line.slice(n);
      }
    }
    out.push(line);
  }
  return out;
}

// Vẽ báo cáo ra canvas (nền trắng, không phụ thuộc giao diện sáng/tối). Chạy hai lượt: đo chiều cao rồi mới vẽ.
export function reportCanvas(rep) {
  const canvas = document.createElement('canvas'), g = canvas.getContext('2d');
  const font = (size, weight = 400) => { g.font = `${weight} ${size}px system-ui, "Segoe UI", sans-serif`; };
  function paint(draw) {
    let y = PAD;
    const text = (s, x, size, weight, color, width, lh) => {
      font(size, weight);
      const lines = wrap(g, s, width);
      if (draw) { g.fillStyle = color; lines.forEach((l, i) => g.fillText(l, x, y + size + i * lh)); }
      return lines.length * lh;
    };
    y += text(rep.title, PAD, 30, 750, '#16202e', W - PAD * 2, 38);
    y += text(rep.date, PAD, 17, 400, '#5d6a7c', W - PAD * 2, 26);
    if (rep.simulated) y += 6 + text('DỮ LIỆU MÔ PHỎNG, KHÔNG PHẢI XE THẬT', PAD, 19, 750, '#d92d3a', W - PAD * 2, 28);
    for (const s of rep.sections) {
      y += 18;
      if (draw) { g.fillStyle = '#e3e8ef'; g.fillRect(PAD, y, W - PAD * 2, 2); }
      y += 14;
      y += text(s.title, PAD, 20, 700, '#2f6fed', W - PAD * 2, 30);
      for (const [k, v] of s.rows) {
        const a = k ? text(k, PAD, 17, 400, '#5d6a7c', KEY_W - 12, 25) : 0;
        const b = text(v, k ? PAD + KEY_W : PAD, 17, 600, '#16202e', k ? W - PAD * 2 - KEY_W : W - PAD * 2, 25);
        y += Math.max(a, b) + 6;
      }
    }
    y += 22;
    y += text(rep.footer, PAD, 14, 400, '#8592a5', W - PAD * 2, 21);
    return y + PAD;
  }
  canvas.width = W; canvas.height = 10;
  const height = paint(false);
  canvas.height = Math.ceil(height);
  g.fillStyle = '#fff'; g.fillRect(0, 0, W, canvas.height);
  paint(true);
  return canvas;
}

const toBlob = (canvas) => new Promise((res) => canvas.toBlob(res, 'image/png'));

export const reportPage = {
  id: 'report', label: 'Báo cáo', hidden: true,
  mount(root, ctx) {
    const { store, vehicles } = ctx;
    let db = null, kb = { codes: {} }, rep = null, note = '', alive = true;
    const paper = h('div', { class: 'card paper' });
    const noteBox = h('textarea', { rows: '3', maxlength: '1000', placeholder: 'Ví dụ: máy nóng thì hay chết máy khi dừng đèn đỏ', oninput: (e) => { note = e.target.value; refresh(); } });

    function refresh() {
      const v = vehicles.active();
      rep = buildReport({
        vehicle: v, model: v && db ? modelById(db, v.model) : null, gen: v && db ? genById(db, v.gen) : null,
        hello: store.hello, link: store.link, dtc: store.dtc, latest: store.latest, range: store.range,
        metrics: store.metrics, kb, note, fahrenheit: store.settings.fahrenheit,
      });
      fill(paper,
        h('h2', { class: 'title' }, rep.title), h('div', { class: 'hint' }, rep.date),
        rep.simulated ? h('div', { class: 'sim-mark' }, 'DỮ LIỆU MÔ PHỎNG, KHÔNG PHẢI XE THẬT') : null,
        rep.sections.map((s) => h('section', null, h('h3', null, s.title), h('dl', { class: 'kv' },
          s.rows.flatMap(([k, val]) => (k ? [h('dt', null, k), h('dd', null, val)] : [h('dd', { class: 'full' }, val)]))))),
        h('div', { class: 'hint' }, rep.footer));
    }
    const fileName = () => 'bao-cao-xe-' + new Date().toISOString().slice(0, 10) + '.png';
    async function saveImage() {
      const blob = await toBlob(reportCanvas(rep));
      const a = h('a', { href: URL.createObjectURL(blob), download: fileName() });
      document.body.append(a); a.click(); setTimeout(() => { URL.revokeObjectURL(a.href); a.remove(); }, 500);
    }
    async function share() {
      try {
        const file = new File([await toBlob(reportCanvas(rep))], fileName(), { type: 'image/png' });
        if (!navigator.canShare?.({ files: [file] })) { ctx.toast('Trình duyệt này không chia sẻ được tệp, hãy dùng Lưu ảnh', true); return; }
        await navigator.share({ files: [file], title: rep.title });
      } catch (e) { if (e?.name !== 'AbortError') ctx.toast('Không chia sẻ được: ' + e.message, true); }
    }

    root.append(h('div', { class: 'wrap stack narrow' },
      h('div', { class: 'row no-print' }, h('a', { class: 'btn', href: '#/dtc' }, '‹ Mã lỗi'), h('b', { class: 'grow' }, 'Báo cáo cho thợ')),
      h('div', { class: 'card field no-print' }, h('label', null, 'Mô tả hiện tượng (không bắt buộc)'), noteBox),
      paper,
      h('div', { class: 'row wraprow no-print' },
        h('button', { class: 'btn primary grow', onclick: () => window.print() }, icon('file'), 'In / lưu PDF'),
        h('button', { class: 'btn grow', onclick: saveImage }, icon('download'), 'Lưu ảnh'),
        navigator.share ? h('button', { class: 'btn grow', onclick: share }, icon('link'), 'Chia sẻ') : null,
        h('button', { class: 'btn grow', onclick: refresh }, 'Cập nhật số liệu'))));
    refresh();
    Promise.all([loadKb('vehicles').catch(() => null), loadKb('dtc').catch(() => ({ codes: {} }))]).then(([a, b]) => { db = a; kb = b; if (alive) refresh(); });
    return () => { alive = false; };
  },
};
