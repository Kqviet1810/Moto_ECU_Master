// qr.js - tạo mã QR (chế độ byte, mức sửa lỗi M, phiên bản 1-10: tối đa 213 byte). Không phụ thuộc thư viện.
// Theo ISO/IEC 18004; đã đối chiếu bằng bộ giải mã độc lập (tools/web_tests/qr_check.py).

// Theo phiên bản: [byte sửa lỗi mỗi khối, số khối]
const EC = [null, [10, 1], [16, 1], [26, 1], [18, 2], [24, 2], [16, 4], [18, 4], [22, 4], [22, 5], [26, 5]];
const TOTAL = [0, 26, 44, 70, 100, 134, 172, 196, 242, 292, 346];
const ALIGN = [null, [], [6, 18], [6, 22], [6, 26], [6, 30], [6, 34], [6, 22, 38], [6, 24, 42], [6, 26, 46], [6, 28, 50]];

const dataBytes = (v) => TOTAL[v] - EC[v][0] * EC[v][1];

// ---- Reed-Solomon trên GF(256), đa thức 0x11D ----
function mul(a, b) {
  let r = 0;
  for (let i = 7; i >= 0; i--) { r = (r << 1) ^ ((r >>> 7) * 0x11d); r ^= ((b >>> i) & 1) * a; }
  return r & 0xff;
}
function divisor(degree) {
  const d = new Array(degree).fill(0); d[degree - 1] = 1;
  let root = 1;
  for (let i = 0; i < degree; i++) {
    for (let j = 0; j < degree; j++) { d[j] = mul(d[j], root); if (j + 1 < degree) d[j] ^= d[j + 1]; }
    root = mul(root, 2);
  }
  return d;
}
function remainder(data, div) {
  const r = new Array(div.length).fill(0);
  for (const b of data) {
    const f = b ^ r.shift(); r.push(0);
    div.forEach((c, i) => { r[i] ^= mul(c, f); });
  }
  return r;
}

// ---- chuỗi bit dữ liệu ----
function codewords(bytes, v) {
  const bits = [];
  const put = (val, len) => { for (let i = len - 1; i >= 0; i--) bits.push((val >>> i) & 1); };
  put(4, 4); put(bytes.length, v < 10 ? 8 : 16);
  bytes.forEach((b) => put(b, 8));
  const cap = dataBytes(v) * 8;
  put(0, Math.min(4, cap - bits.length));
  put(0, (8 - (bits.length % 8)) % 8);
  const data = [];
  for (let i = 0; i < bits.length; i += 8) data.push(parseInt(bits.slice(i, i + 8).join(''), 2));
  for (let p = 0xec; data.length < dataBytes(v); p ^= 0xec ^ 0x11) data.push(p);

  // chia khối, thêm sửa lỗi, rồi đan xen
  const [ecLen, n] = EC[v], shortLen = Math.floor(dataBytes(v) / n), longBlocks = dataBytes(v) % n, div = divisor(ecLen);
  const blocks = [];
  for (let i = 0, at = 0; i < n; i++) {
    const len = shortLen + (i >= n - longBlocks ? 1 : 0);
    const d = data.slice(at, at + len); at += len;
    blocks.push({ d, e: remainder(d, div) });
  }
  const out = [];
  for (let i = 0; i <= shortLen; i++) for (const b of blocks) if (i < b.d.length) out.push(b.d[i]);
  for (let i = 0; i < ecLen; i++) for (const b of blocks) out.push(b.e[i]);
  return out;
}

// ---- ma trận ----
const MASKS = [
  (x, y) => (x + y) % 2 === 0, (x, y) => y % 2 === 0, (x) => x % 3 === 0, (x, y) => (x + y) % 3 === 0,
  (x, y) => (Math.floor(x / 3) + Math.floor(y / 2)) % 2 === 0, (x, y) => ((x * y) % 2) + ((x * y) % 3) === 0,
  (x, y) => (((x * y) % 2) + ((x * y) % 3)) % 2 === 0, (x, y) => (((x + y) % 2) + ((x * y) % 3)) % 2 === 0,
];

function frame(v) {
  const size = v * 4 + 17;
  const m = Array.from({ length: size }, () => new Array(size).fill(false));
  const fixed = Array.from({ length: size }, () => new Array(size).fill(false));
  const set = (x, y, dark) => { if (x >= 0 && y >= 0 && x < size && y < size) { m[y][x] = dark; fixed[y][x] = true; } };
  for (let i = 0; i < size; i++) { set(6, i, i % 2 === 0); set(i, 6, i % 2 === 0); }
  for (const [cx, cy] of [[3, 3], [size - 4, 3], [3, size - 4]]) {
    for (let dy = -4; dy <= 4; dy++) for (let dx = -4; dx <= 4; dx++) {
      const d = Math.max(Math.abs(dx), Math.abs(dy));
      set(cx + dx, cy + dy, d !== 2 && d !== 4);
    }
  }
  const al = ALIGN[v], last = al.length - 1;
  al.forEach((cy, i) => al.forEach((cx, j) => {
    if ((i === 0 && j === 0) || (i === 0 && j === last) || (i === last && j === 0)) return;
    for (let dy = -2; dy <= 2; dy++) for (let dx = -2; dx <= 2; dx++) set(cx + dx, cy + dy, Math.max(Math.abs(dx), Math.abs(dy)) !== 1);
  }));
  if (v >= 7) {
    let rem = v;
    for (let i = 0; i < 12; i++) rem = (rem << 1) ^ ((rem >>> 11) * 0x1f25);
    const bits = (v << 12) | rem;
    for (let i = 0; i < 18; i++) {
      const bit = !!((bits >>> i) & 1), a = size - 11 + (i % 3), b = Math.floor(i / 3);
      set(a, b, bit); set(b, a, bit);
    }
  }
  return { size, m, fixed, set };
}

function formatBits(f, mask) {
  const data = mask;                       // mức M mang mã 00
  let rem = data;
  for (let i = 0; i < 10; i++) rem = (rem << 1) ^ ((rem >>> 9) * 0x537);
  const bits = ((data << 10) | rem) ^ 0x5412;
  const b = (i) => !!((bits >>> i) & 1), n = f.size;
  for (let i = 0; i <= 5; i++) f.set(8, i, b(i));
  f.set(8, 7, b(6)); f.set(8, 8, b(7)); f.set(7, 8, b(8));
  for (let i = 9; i < 15; i++) f.set(14 - i, 8, b(i));
  for (let i = 0; i < 8; i++) f.set(n - 1 - i, 8, b(i));
  for (let i = 8; i < 15; i++) f.set(8, n - 15 + i, b(i));
  f.set(8, n - 8, true);
}

function place(f, words) {
  let i = 0;
  for (let right = f.size - 1; right >= 1; right -= 2) {
    if (right === 6) right = 5;
    for (let vert = 0; vert < f.size; vert++) {
      for (let j = 0; j < 2; j++) {
        const x = right - j, up = ((right + 1) & 2) === 0, y = up ? f.size - 1 - vert : vert;
        if (f.fixed[y][x] || i >= words.length * 8) continue;
        f.m[y][x] = !!((words[i >>> 3] >>> (7 - (i & 7))) & 1);
        i++;
      }
    }
  }
}

function penalty(m) {
  const n = m.length;
  let p = 0, dark = 0;
  const line = (get) => {
    let run = 1, s = get(0) ? '1' : '0';
    for (let i = 1; i < n; i++) {
      s += get(i) ? '1' : '0';
      if (get(i) === get(i - 1)) { run++; if (run === 5) p += 3; else if (run > 5) p += 1; } else run = 1;
    }
    const padded = '0000' + s + '0000';
    for (let i = 0; i + 11 <= padded.length; i++) {
      const w = padded.substr(i, 11);
      if (w === '10111010000' || w === '00001011101') p += 40;
    }
  };
  for (let a = 0; a < n; a++) { line((i) => m[a][i]); line((i) => m[i][a]); }
  for (let y = 0; y < n; y++) for (let x = 0; x < n; x++) {
    if (m[y][x]) dark++;
    if (x + 1 < n && y + 1 < n && m[y][x] === m[y][x + 1] && m[y][x] === m[y + 1][x] && m[y][x] === m[y + 1][x + 1]) p += 3;
  }
  return p + (Math.ceil(Math.abs(dark * 20 - n * n * 10) / (n * n)) - 1) * 10;
}

// Trả { size, version, modules[y][x] } (true = ô đen).
export function qrMatrix(text) {
  const bytes = [...new TextEncoder().encode(String(text))];
  let v = 1;
  while (v <= 10 && 4 + (v < 10 ? 8 : 16) + bytes.length * 8 > dataBytes(v) * 8) v++;
  if (v > 10) throw new Error('Chuỗi quá dài cho mã QR');
  const words = codewords(bytes, v);
  let best = null;
  for (let mask = 0; mask < 8; mask++) {
    const f = frame(v);
    formatBits(f, mask);
    place(f, words);
    for (let y = 0; y < f.size; y++) for (let x = 0; x < f.size; x++) if (!f.fixed[y][x] && MASKS[mask](x, y)) f.m[y][x] = !f.m[y][x];
    const score = penalty(f.m);
    if (!best || score < best.score) best = { score, m: f.m, size: f.size };
  }
  return { size: best.size, version: v, modules: best.m };
}

// Đường vẽ SVG (đơn vị = một ô, đã gồm viền trắng 4 ô trong viewBox).
export function qrPath(text) {
  const q = qrMatrix(text);
  let d = '';
  for (let y = 0; y < q.size; y++) {
    for (let x = 0; x < q.size; x++) {
      if (!q.modules[y][x]) continue;
      let w = 1;
      while (x + w < q.size && q.modules[y][x + w]) w++;
      d += `M${x + 4} ${y + 4}h${w}v1h-${w}z`;
      x += w - 1;
    }
  }
  return { d, box: q.size + 8 };
}
