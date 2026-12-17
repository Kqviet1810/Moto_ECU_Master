// trace_tools.mjs - phân tích VẾT (trace) lấy từ thiết bị qua DevLink: thống kê đường truyền, tự kiểm lại phép giải mã,
// đối chiếu với số đọc thật trên đồng hồ / máy chẩn đoán, và tìm hệ số (scale/bias) cho từng byte. Chỉ đọc vết, không nói chuyện với xe.
// Định dạng vết và ý nghĩa từng trường: firmware/MotoECU/src/dev/trace.h, docs/13_devlink.md.
//
// Mọi hàm ở đây là hàm thuần (nhận mảng bản ghi, trả đối tượng) nên chạy được không cần thiết bị và kiểm thử được (tools/web_tests/trace_tests.mjs).

// ---------------------------------------------------------------- đọc / ghi ----------
export function parseTrace(text) {
  const recs = [];
  let bad = 0;
  for (const line of text.split('\n')) {
    const s = line.trim();
    if (!s) continue;
    try {
      const r = JSON.parse(s);
      if (r && typeof r.k === 'string') recs.push(r); else bad++;
    } catch { bad++; }
  }
  recs.bad = bad;
  return recs;
}

export const hexBytes = (h) => (h ? h.trim().split(/\s+/).filter(Boolean).map((x) => parseInt(x, 16)) : []);
const hex2 = (b) => b.toString(16).toUpperCase().padStart(2, '0');
export const bytesHex = (a) => a.map(hex2).join(' ');

// Khung Honda: [loại, độ dài tổng, ..., checksum] với checksum = bù 2 của tổng các byte trước nó (honda_codec.cpp).
export function frameOk(b) {
  if (b.length < 3) return false;
  if (b[1] !== b.length) return false;
  let s = 0;
  for (const x of b) s = (s + x) & 0xFF;
  return s === 0;
}

// ---------------------------------------------------------------- thống kê nhỏ ----------
export function quantile(sorted, q) {
  if (!sorted.length) return NaN;
  const i = (sorted.length - 1) * q, lo = Math.floor(i), hi = Math.ceil(i);
  return sorted[lo] + (sorted[hi] - sorted[lo]) * (i - lo);
}
export function stats(arr) {
  const a = arr.filter((x) => Number.isFinite(x)).sort((x, y) => x - y);
  if (!a.length) return { n: 0 };
  return { n: a.length, min: a[0], max: a[a.length - 1], median: quantile(a, 0.5), p95: quantile(a, 0.95), mean: a.reduce((s, x) => s + x, 0) / a.length };
}
const num = (x, d = 1) => (Number.isFinite(x) ? (Math.abs(x) >= 1000 ? x.toFixed(0) : +x.toFixed(d)).toString() : '-');

// ---------------------------------------------------------------- giải mã lại độc lập ----------
// Tính lại giá trị từ payload + mô tả bố cục (bản ghi "lay") hoàn toàn trong JS, KHÔNG dùng code firmware: nếu khác số firmware báo
// thì có lỗi trong phép giải mã (hoặc trong cách ghi vết), nếu trùng thì firmware đang làm đúng điều bố cục khai báo.
export function layoutMap(recs) {
  const m = new Map();
  for (const r of recs) if (r.k === 'lay') m.set(r.id, r);
  return m;
}

export function recompute(lay, payload) {
  const out = {};
  if (!lay || payload.length < lay.min) return out;
  for (const c of lay.c || []) if (c[0] >= payload.length || payload[c[0]] !== c[1]) return { _sig: false };   // chữ ký byte cố định lệch
  for (const [name, off, len, scale, bias, conf, naFF] of lay.f) {
    if (off + len > payload.length) { out[name] = { ok: false, why: 'ngắn' }; continue; }
    const raw = len === 2 ? (payload[off] << 8) | payload[off + 1] : payload[off];
    if (naFF && raw === (len === 2 ? 0xFFFF : 0xFF)) { out[name] = { ok: false, why: 'FF', raw }; continue; }
    out[name] = { ok: true, v: raw * scale + bias, raw, conf };
  }
  return out;
}

export function selfCheck(recs) {
  const lays = layoutMap(recs);
  const res = { vals: 0, checked: 0, mismatches: [], missing: 0, sigFail: 0, noLayout: 0 };
  for (const r of recs) {
    if (r.k !== 'val') continue;
    res.vals++;
    const lay = lays.get(r.lay);
    if (!lay) { res.noLayout++; continue; }
    const calc = recompute(lay, hexBytes(r.p));
    if (calc._sig === false) { res.sigFail++; continue; }
    for (const [name, [v]] of Object.entries(r.s || {})) {
      const c = calc[name];
      if (!c || !c.ok) { res.missing++; if (res.mismatches.length < 20) res.mismatches.push({ t: r.t, name, fw: v, js: null }); continue; }
      res.checked++;
      if (Math.abs(c.v - v) > Math.abs(c.v) * 1.5e-4 + 1e-6) { if (res.mismatches.length < 20) res.mismatches.push({ t: r.t, name, fw: v, js: c.v, p: r.p }); res.bad = (res.bad || 0) + 1; }
    }
  }
  res.bad = res.bad || 0;
  return res;
}

// ---------------------------------------------------------------- phân tích tổng quát ----------
export function analyze(recs) {
  const R = { counts: {}, links: [], layouts: [], lastLink: null };
  for (const r of recs) R.counts[r.k] = (R.counts[r.k] || 0) + 1;
  R.dropped = recs.filter((r) => r.k === 'drop').reduce((s, r) => s + (r.n || 0), 0);
  R.badLines = recs.bad || 0;
  const ts = recs.map((r) => r.t).filter(Number.isFinite);
  R.t0 = ts.length ? Math.min(...ts) : 0;
  R.t1 = ts.length ? Math.max(...ts) : 0;
  R.durationS = (R.t1 - R.t0) / 1000;

  for (const r of recs) {
    if (r.k === 'link') { R.links.push(r); R.lastLink = r; }
    if (r.k === 'lay') R.layouts.push(r.id);
  }

  // --- đường truyền: ghép TX với RX ---
  const wire = recs.filter((r) => r.k === 'tx' || r.k === 'rx');
  const lat = [], tables = new Map();
  let txN = 0, rxN = 0, echoN = 0, noReply = 0, badFrames = 0, rxFrames = 0, pend = null;
  const close = () => { if (pend && !pend.reply) noReply++; };
  for (const w of wire) {
    let b = hexBytes(w.h);
    if (w.k === 'tx') {
      close();
      txN++;
      pend = { t: w.t, bytes: b, reply: false };
      continue;
    }
    rxN++;
    if (w.cut || !pend) continue;   // chưa biết TX nào đi kèm (vết bắt đầu giữa chừng): không kết luận được
    // Đường K một dây: byte mình gửi dội lại (echo) rồi mới tới trả lời; hai phần có thể nằm chung một bản ghi RX.
    if (pend && !pend.echoSeen && b.length >= pend.bytes.length && pend.bytes.every((x, i) => x === b[i])) {
      echoN++;
      pend.echoSeen = true;
      b = b.slice(pend.bytes.length);
      if (!b.length) continue;
    }
    rxFrames++;
    if (!frameOk(b)) { badFrames++; continue; }
    if (pend && !pend.reply) { pend.reply = true; lat.push(w.t - pend.t); }
    // bảng: phản hồi dạng [02, len, 71, bảng, ...dữ liệu, checksum]
    if (b[0] === 0x02 && b[2] === 0x71) {
      const id = b[3], e = tables.get(id) || { id, n: 0, len: new Set() };
      e.n++;
      e.len.add(b.length - 5);
      tables.set(id, e);
    }
  }
  close();
  R.wire = { tx: txN, rx: rxN, echo: echoN, noReply, badFrames, rxFrames, latency: stats(lat) };
  R.tables = [...tables.values()].sort((a, b) => a.id - b.id).map((e) => ({ id: e.id, n: e.n, len: [...e.len].sort((a, b) => a - b) }));
  R.pulses = recs.filter((r) => r.k === 'pulse').length;

  // --- giá trị giải mã ---
  const vals = recs.filter((r) => r.k === 'val');
  R.vals = vals.length;
  R.rate = R.durationS > 0 ? vals.length / R.durationS : 0;
  const sig = new Map();
  const gaps = [];
  let prevT = null;
  for (const r of vals) {
    if (prevT != null) gaps.push(r.t - prevT);
    prevT = r.t;
    for (const [name, [v, c]] of Object.entries(r.s || {})) {
      const e = sig.get(name) || { name, v: [], K: 0, C: 0 };
      e.v.push(v);
      if (c === 'K') e.K++; else e.C++;
      sig.set(name, e);
    }
  }
  R.valGapMs = stats(gaps);
  R.signals = [...sig.values()].map((e) => ({ name: e.name, ...stats(e.v), K: e.K, C: e.C }));
  R.confident = vals.length ? vals.filter((r) => r.cf).length / vals.length : 0;

  // --- từng byte của payload bảng chính ---
  const lay = new Map();
  for (const r of recs) if (r.k === 'lay') lay.set(r.id, r);
  const byteSt = [];
  for (const r of vals) {
    const p = hexBytes(r.p);
    p.forEach((x, i) => {
      const e = byteSt[i] || (byteSt[i] = { i, min: 255, max: 0, set: new Map() });
      e.min = Math.min(e.min, x);
      e.max = Math.max(e.max, x);
      e.set.set(x, (e.set.get(x) || 0) + 1);
    });
  }
  const mapped = new Map();
  const lastLay = lay.get(vals.length ? vals[vals.length - 1].lay : '');
  if (lastLay) for (const [name, off, len] of lastLay.f) for (let k = 0; k < len; k++) mapped.set(off + k, name);
  R.bytes = byteSt.map((e) => {
    let mode = 0, mc = 0;
    for (const [v, c] of e.set) if (c > mc) { mc = c; mode = v; }
    return { i: e.i, min: e.min, max: e.max, distinct: e.set.size, mode, map: mapped.get(e.i) || '' };
  });
  R.self = selfCheck(recs);
  return R;
}

export function formatAnalysis(R) {
  const L = [];
  const c = R.counts;
  L.push(`Vết: ${num(R.durationS)} s, ${Object.values(c).reduce((s, x) => s + x, 0)} bản ghi (tx ${c.tx || 0}, rx ${c.rx || 0}, val ${c.val || 0}, link ${c.link || 0}, lay ${c.lay || 0}, xung ${c.pulse || 0})` +
    (R.dropped ? `, MẤT ${R.dropped} bản ghi (vòng đệm đầy)` : '') + (R.badLines ? `, ${R.badLines} dòng hỏng` : ''));
  const k = R.lastLink;
  if (k) {
    L.push(`Liên kết: ${k.st}/${k.stg}${k.fail && k.fail !== 'none' ? ' lỗi=' + k.fail : ''}, wake ${k.wake || '-'} timing ${k.tim}, echo ${['?', 'có', 'không'][k.echo] || '?'}, ECM ${k.ecm || '-'} ${k.ecm_label || ''}, profile ${k.profile || '-'}`);
    L.push(`Bố cục: ${k.lay || '(chưa chọn)'}  verdict=${k.verdict}  ${k.conf} tín hiệu đã xác nhận / ${k.cand} ứng viên  bảng chính 0x${(k.primary || 0).toString(16)}`);
    if (k.rank?.length) L.push('Xếp hạng bố cục: ' + k.rank.map(([id, sc, v]) => `${id} (điểm ${sc}, vi phạm ${v})`).join(' > '));
    if (k.dtc?.read) L.push(`Mã lỗi: hiện tại [${(k.dtc.cur || []).join(' ')}], đã lưu [${(k.dtc.sto || []).join(' ')}]`);
  } else L.push('Liên kết: không có bản ghi link (vết bắt đầu giữa chừng?)');
  const w = R.wire;
  L.push(`Đường truyền: TX ${w.tx}, RX ${w.rx} (echo ${w.echo}), TX không có trả lời hợp lệ ${w.noReply}, khung RX sai checksum/độ dài ${w.badFrames}/${w.rxFrames}`);
  if (w.latency.n) L.push(`Độ trễ từ TX tới byte RX đầu tiên (echo): trung vị ${num(w.latency.median)} ms, p95 ${num(w.latency.p95)} ms, tối đa ${num(w.latency.max)} ms (n=${w.latency.n})`);
  if (R.tables.length) L.push('Bảng đã gặp: ' + R.tables.map((t) => `0x${hex2(t.id)}×${t.n} (dài ${t.len.join('/')})`).join(', '));
  if (R.vals) L.push(`Giải mã: ${R.vals} lần, ${num(R.rate, 2)} lần/giây, khoảng cách trung vị ${num(R.valGapMs.median)} ms, bố cục "chắc chắn" ${num(R.confident * 100, 0)}%`);
  for (const s of R.signals) L.push(`  ${s.name.padEnd(6)} n=${s.n} min ${num(s.min, 2)} trung vị ${num(s.median, 2)} max ${num(s.max, 2)}  [${s.K ? 'K' + s.K : ''}${s.C ? ' C' + s.C : ''}]`);
  if (R.bytes.length) {
    L.push('Byte payload bảng chính (b=hằng, ~=thay đổi; tên = tín hiệu đang ánh xạ):');
    for (const b of R.bytes) L.push(`  d[${String(b.i).padStart(2)}] ${b.distinct === 1 ? 'b' : '~'} ${hex2(b.min)}..${hex2(b.max)} (${b.distinct} giá trị, hay gặp ${hex2(b.mode)}) ${b.map}`);
  }
  const s = R.self;
  if (s.vals) {
    L.push(`Tự kiểm giải mã: ${s.checked} giá trị tính lại từ payload+bố cục, ${s.bad} lệch so với firmware` + (s.sigFail ? `, ${s.sigFail} lần lệch chữ ký byte cố định` : '') + (s.noLayout ? `, ${s.noLayout} lần thiếu mô tả bố cục` : ''));
    for (const m of s.mismatches.slice(0, 5)) L.push(`  t=${m.t} ${m.name}: firmware ${m.fw}, tính lại ${m.js == null ? 'không hợp lệ' : num(m.js, 3)}  p=${m.p || ''}`);
  }
  return L.join('\n');
}

// ---------------------------------------------------------------- đối chiếu với tham chiếu ----------
export const ALIASES = {
  RPM: 'RPM', TPS: 'TPS', TPS_V: 'TPS_V', ECT: 'ECT', ECT_V: 'ECT_V', EOT: 'EOT', IAT: 'IAT', IAT_V: 'IAT_V', MAP: 'MAP', MAP_V: 'MAP_V',
  VBAT: 'VBAT', BATT: 'VBAT', BAT: 'VBAT', VOLT: 'VBAT', SPEED: 'SPEED', SPD: 'SPEED', INJ: 'INJ', IGN: 'IGN', O2: 'O2',
  TEMP: 'ECT', WATER: 'ECT', COOLANT: 'ECT', OIL: 'EOT',
};
export const DEFAULT_TOL = {   // dung sai tuyệt đối (RPM còn có phần tương đối 3 %)
  RPM: 50, TPS_V: 0.1, TPS: 3, ECT: 2, ECT_V: 0.1, EOT: 2, IAT: 2, IAT_V: 0.1, MAP: 3, MAP_V: 0.1, VBAT: 0.2, SPEED: 2, INJ: 0.3, IGN: 2, O2: 0.1,
};
export const sigName = (k) => {
  const n = ALIASES[String(k).trim().toUpperCase()];
  if (!n) throw new Error(`Tín hiệu lạ "${k}". Dùng: ${[...new Set(Object.values(ALIASES))].join(', ')}`);
  return n;
};

export function parseKv(text, what) {
  const out = {};
  if (!text) return out;
  for (const part of String(text).split(',')) {
    const [k, v] = part.split('=');
    if (!k || v === undefined || !Number.isFinite(+v)) throw new Error(`${what}: "${part}" phải dạng tên=số (ví dụ rpm=1500,ect=62)`);
    out[sigName(k)] = +v;
  }
  return out;
}

// recs: cả vết. ref: {RPM: 1500,...}. tol: ghi đè dung sai. window: {fromS, toS} theo giây từ đầu vết (tùy chọn).
export function check(recs, ref, tol = {}, window = {}) {
  const vals = recs.filter((r) => r.k === 'val');
  const t0 = vals.length ? vals[0].t : 0;
  const sel = vals.filter((r) => (window.fromS == null || (r.t - t0) / 1000 >= window.fromS) && (window.toS == null || (r.t - t0) / 1000 <= window.toS));
  const rows = [];
  for (const [name, want] of Object.entries(ref)) {
    const series = [], conf = { K: 0, C: 0 };
    for (const r of sel) {
      const e = (r.s || {})[name];
      if (!e) continue;
      series.push(e[0]);
      conf[e[1] === 'K' ? 'K' : 'C']++;
    }
    const st = stats(series);
    const tl = tol[name] ?? DEFAULT_TOL[name] ?? 0;
    const limit = name === 'RPM' && tol[name] == null ? Math.max(tl, Math.abs(want) * 0.03) : tl;
    const row = { name, want, tol: limit, ...st, conf };
    if (!st.n) { row.ok = false; row.why = 'không có giá trị này trong vết (bố cục không có trường, hoặc cảm biến báo FF)'; }
    else {
      row.diff = st.median - want;
      row.ok = Math.abs(row.diff) <= limit;
      row.ratio = st.median !== 0 ? want / st.median : NaN;
      row.stable = st.max - st.min <= Math.max(limit * 2, Math.abs(want) * 0.05);
      if (!row.ok) {
        // Một điểm đo không phân biệt được sai hệ số với sai bias: nêu cả hai, cần ≥ 2 điểm đo (lệnh calibrate) để chọn.
        const r = row.ratio;
        const parts = [];
        if (Number.isFinite(r) && r > 0) parts.push(`nếu sai hệ số: nhân scale với ${num(r, 3)}`);
        parts.push(`nếu lệch cố định: cộng ${num(want - st.median, 2)} vào bias`);
        row.hint = parts.join('; ') + '. Đo thêm ở điểm khác rồi chạy calibrate để biết cái nào đúng';
      }
    }
    rows.push(row);
  }
  const confident = sel.length ? sel.filter((r) => r.cf).length / sel.length : 0;
  return { rows, samples: sel.length, confident, ok: rows.length > 0 && rows.every((r) => r.ok) };
}

export function formatCheck(C) {
  const L = [`Đối chiếu ${C.samples} lần giải mã với số tham chiếu (bố cục "chắc chắn" ${num(C.confident * 100, 0)}% số lần):`];
  for (const r of C.rows) {
    if (!r.n) { L.push(`  ${r.name.padEnd(6)} tham chiếu ${r.want}  KHÔNG ĐẠT: ${r.why}`); continue; }
    L.push(`  ${r.name.padEnd(6)} tham chiếu ${num(r.want, 2)}  giải mã trung vị ${num(r.median, 2)} (min ${num(r.min, 2)}, max ${num(r.max, 2)}, n=${r.n}, ${r.conf.K ? 'đã xác nhận' : 'ỨNG VIÊN'})` +
      `  chênh ${r.diff >= 0 ? '+' : ''}${num(r.diff, 2)} / dung sai ${num(r.tol, 2)}  ${r.ok ? 'ĐẠT' : 'KHÔNG ĐẠT'}${r.ok && !r.stable ? ' (giá trị dao động mạnh: tham chiếu có đứng yên không?)' : ''}`);
    if (r.hint) L.push(`         → ${r.hint}`);
  }
  L.push(C.ok ? 'KẾT LUẬN: mọi tín hiệu khớp tham chiếu trong dung sai.' : 'KẾT LUẬN: có tín hiệu không khớp. Đừng tin các con số đó khi chưa hiệu chỉnh.');
  return L.join('\n');
}

// ---------------------------------------------------------------- tìm hệ số từ chuỗi tham chiếu ----------
// refRows: [{t_s, <tín hiệu>: số}] với t_s tính từ đầu vết (đồng hồ máy tính, bản ghi có trường "w"). Với mỗi byte (hoặc cặp byte
// big-endian) của payload, hồi quy tuyến tính  tham_chiếu = scale × thô + bias, in ra các ứng viên có R² cao nhất.
export function parseRefCsv(text) {
  const lines = text.split(/\r?\n/).map((l) => l.trim()).filter((l) => l && !l.startsWith('#'));
  if (lines.length < 2) throw new Error('Tệp tham chiếu cần dòng tiêu đề (t_s,rpm,...) và ít nhất một dòng số');
  const head = lines[0].split(',').map((h) => h.trim());
  const ti = head.findIndex((h) => /^t(_s)?$/i.test(h));
  if (ti < 0) throw new Error('Cột đầu tiên phải là t_s (giây kể từ đầu vết)');
  return lines.slice(1).map((l) => {
    const c = l.split(',');
    const row = { t_s: +c[ti] };
    head.forEach((h, i) => { if (i !== ti && c[i] !== undefined && c[i].trim() !== '' && Number.isFinite(+c[i])) row[sigName(h)] = +c[i]; });
    return row;
  });
}

function linfit(xs, ys) {
  const n = xs.length;
  const mx = xs.reduce((s, x) => s + x, 0) / n, my = ys.reduce((s, y) => s + y, 0) / n;
  let sxx = 0, sxy = 0, syy = 0;
  for (let i = 0; i < n; i++) { sxx += (xs[i] - mx) ** 2; sxy += (xs[i] - mx) * (ys[i] - my); syy += (ys[i] - my) ** 2; }
  if (sxx === 0 || syy === 0) return null;
  const a = sxy / sxx, b = my - a * mx;
  let se = 0;
  for (let i = 0; i < n; i++) se += (ys[i] - (a * xs[i] + b)) ** 2;
  return { scale: a, bias: b, r2: (sxy * sxy) / (sxx * syy), rms: Math.sqrt(se / n), n };
}

export function calibrate(recs, refRows, signal, { maxGapS = 1.5, top = 6 } = {}) {
  const name = sigName(signal);
  const vals = recs.filter((r) => r.k === 'val' && Number.isFinite(r.w));
  if (!vals.length) throw new Error('Vết không có dấu thời gian máy tính ("w"); hãy lấy vết bằng devlink.mjs trace');
  const w0 = (recs.find((r) => Number.isFinite(r.w)) || vals[0]).w;
  const refs = refRows.filter((r) => Number.isFinite(r[name])).sort((a, b) => a.t_s - b.t_s);
  if (refs.length < 3) throw new Error(`Cần ít nhất 3 dòng tham chiếu có cột ${name}`);
  const pairs = [];
  for (const r of vals) {
    const ts = (r.w - w0) / 1000;
    let best = null;
    for (const f of refs) if (!best || Math.abs(f.t_s - ts) < Math.abs(best.t_s - ts)) best = f;
    if (best && Math.abs(best.t_s - ts) <= maxGapS) pairs.push({ p: hexBytes(r.p), y: best[name] });
  }
  if (pairs.length < 5) throw new Error(`Chỉ ghép được ${pairs.length} mẫu với tham chiếu (cần ≥ 5, lệch thời gian ≤ ${maxGapS} s). Kiểm tra cột t_s.`);
  const ys = pairs.map((q) => q.y);
  if (new Set(ys).size < 3) throw new Error('Số tham chiếu gần như không đổi: cần thay đổi (ví dụ tăng ga / để máy nóng dần) mới tìm được hệ số.');
  const width = Math.min(...pairs.map((q) => q.p.length));
  const cands = [];
  for (let off = 0; off < width; off++) {
    for (const len of [1, 2]) {
      if (off + len > width) continue;
      const xs = pairs.map((q) => (len === 2 ? (q.p[off] << 8) | q.p[off + 1] : q.p[off]));
      const f = linfit(xs, ys);
      if (f) cands.push({ off, len, ...f });
    }
  }
  cands.sort((a, b) => b.r2 - a.r2);
  const ambiguous = cands.length > 1 && cands[0].off !== cands[1].off && cands[0].r2 - cands[1].r2 < 0.002 && cands[0].r2 > 0.9;
  const lays = layoutMap(recs);
  const cur = [...lays.values()].pop();
  const field = cur?.f.find((f) => f[0] === name);
  return { signal: name, pairs: pairs.length, ambiguous, candidates: cands.slice(0, top), current: field ? { off: field[1], len: field[2], scale: field[3], bias: field[4] } : null, layout: cur?.id };
}

export function formatCalibrate(C) {
  const L = [`Hiệu chỉnh ${C.signal}: ${C.pairs} mẫu ghép với tham chiếu, bố cục hiện tại ${C.layout || '?'}` +
    (C.current ? `, trường đang dùng d[${C.current.off}] ${C.current.len} byte × ${C.current.scale} + ${C.current.bias}` : ', chưa có trường nào cho tín hiệu này')];
  for (const c of C.candidates) {
    const same = C.current && c.off === C.current.off && c.len === C.current.len;
    L.push(`  d[${c.off}]${c.len === 2 ? '..d[' + (c.off + 1) + ']' : ''}  tham chiếu ≈ ${num(c.scale, 5)} × thô + ${num(c.bias, 3)}   R²=${c.r2.toFixed(4)}  sai số RMS ${num(c.rms, 3)}${same ? '   ← đang dùng' : ''}`);
  }
  if (C.ambiguous) L.push('CẢNH BÁO: nhiều byte khớp gần như ngang nhau, nghĩa là các đại lượng đang biến thiên cùng lúc. Làm lại và chỉ thay đổi MỘT đại lượng mỗi lần (ví dụ để máy nóng dần với ga không đổi).');
  L.push('Chỉ tin ứng viên có R² > 0.99 và đủ rộng dải đo; hệ số làm tròn thành số "đẹp" (0.5, 1, 0.1...) rồi kiểm lại bằng lệnh trace --check.');
  return L.join('\n');
}

// ---------------------------------------------------------------- hiển thị một dòng vết khi đang chạy ----------
export function liveLine(r) {
  const t = String(r.t ?? '').padStart(8);
  switch (r.k) {
    case 'tx': return `${t} TX  ${r.h}`;
    case 'rx': return `${t} RX  ${r.h}${r.cut ? ' …' : ''}`;
    case 'pulse': return `${t} XUNG thấp ${r.lo} ms, cao ${r.hi} ms`;
    case 'mark': return `${t} --- đầu phiên ---`;
    case 'link': return `${t} LINK ${r.st}/${r.stg}${r.fail !== 'none' ? ' lỗi=' + r.fail : ''} thử ${r.att}/${r.max} wake=${r.wake} ecm=${r.ecm || '-'} bố cục=${r.lay || '-'} (${r.verdict})`;
    case 'lay': return `${t} BỐ CỤC ${r.id}: ${r.f.map((f) => `${f[0]}=d[${f[1]}${f[2] === 2 ? '..' + (f[1] + 1) : ''}]×${f[3]}${f[4] ? (f[4] > 0 ? '+' : '') + f[4] : ''}${f[5]}`).join(' ')}`;
    case 'val': return `${t} VAL  ${Object.entries(r.s || {}).map(([n, [v, c]]) => `${n}=${num(v, 2)}${c}`).join(' ')}  [${r.p}]`;
    case 'drop': return `${t} MẤT ${r.n} bản ghi`;
    case 'start': return `        --- bắt đầu vết (đồng hồ ${r.clock}${r.sim ? ', ECU MÔ PHỎNG' : ''}) ---`;
    default: return JSON.stringify(r);
  }
}
