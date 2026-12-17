// protocol.js - định dạng khung và thông điệp giữa thiết bị (ESP32) và trang web.
// Đây là NƠI DUY NHẤT biết cách mã hóa.
//
// Giao thức v1: mỗi thông điệp là một đối tượng JSON trên MỘT dòng, kết thúc bằng '\n'.
//   * Dòng không bắt đầu bằng '{' là log gỡ lỗi của firmware: bỏ qua khỏi luồng dữ liệu, chỉ chuyển sang nhật ký.
//   * Khóa "t" là loại thông điệp. Loại lạ bị bỏ qua (tương thích về sau).
//   * Số liệu trực tiếp có thể đi bằng khung nhị phân (codec "bin1"): byte đầu 0xFF, byte này không có trong UTF-8
//     nên khung nằm lẫn được với các dòng chữ. Bộ giải mã đổi nó về đúng dạng thông điệp "live" như JSON.
// Đặc tả đầy đủ: docs/11_web_giao_thuc.md

// Thiết bị ảo trên trang, hoặc phiên ECU đang chạy bằng nguồn mô phỏng trong chip (lúc chưa dò thì chưa tính).
export const isSimData = (hello, link) => !!(hello?.sim || (link?.sim && link.state !== 'idle'));
export const PROTO_VERSION = 1;

// Thiết bị -> web
export const T = Object.freeze({
  HELLO: 'hello', LIVE: 'live', LINK: 'link', DTC: 'dtc', PONG: 'pong', LOG: 'log', ERR: 'err', CFG: 'cfg', STAT: 'stat', ST: 'st',
});
// Web -> thiết bị
export const C = Object.freeze({
  HI: 'hi', SUB: 'sub', PING: 'ping', CMD: 'cmd', CFG_GET: 'cfg_get', CFG_SET: 'cfg_set', STAT_GET: 'stat_get', ST: 'st',
});
// Lệnh ECU được phép (danh sách trắng). Cố ý KHÔNG có lệnh ghi/xóa ECU.
export const CMDS = Object.freeze(['ecu_connect', 'ecu_disconnect', 'ecu_cancel', 'dtc_read']);

export const BIN_MAGIC = 0xff;
const BIN_LIVE = 1;

export function crc16(bytes, from = 0, to = bytes.length) {
  let c = 0xffff;
  for (let i = from; i < to; i++) {
    c ^= bytes[i] << 8;
    for (let k = 0; k < 8; k++) c = (c & 0x8000 ? (c << 1) ^ 0x1021 : c << 1) & 0xffff;
  }
  return c;
}

// Đóng khung số liệu nhị phân (thiết bị ảo và kiểm thử dùng; firmware có bản C++ tương đương).
export function encodeLiveBin({ ts, n, q = 0, v, ok, cand = 0 }, scale) {
  const count = scale.reduce((a, _, i) => a + ((ok >>> i) & 1), 0);
  const len = 16 + 2 * count;
  const out = new Uint8Array(len + 5);
  const d = new DataView(out.buffer);
  out[0] = BIN_MAGIC; out[1] = BIN_LIVE; out[2] = len;
  d.setUint32(3, ts >>> 0, true); d.setUint16(7, n & 0xffff, true); d.setUint16(9, q, true);
  d.setUint32(11, ok >>> 0, true); d.setUint32(15, cand >>> 0, true);
  let p = 19;
  scale.forEach((s, i) => {
    if (!((ok >>> i) & 1)) return;
    d.setInt16(p, Math.max(-32768, Math.min(32767, Math.round(v[i] * s))), true); p += 2;
  });
  d.setUint16(p, crc16(out, 1, p), true);
  return out;
}

const enc = new TextEncoder();

// ---- Codec ----
export class LineJsonCodec {
  static id = 'jsonl';
  encode(msg) { return enc.encode(JSON.stringify(msg) + '\n'); }
  // Bộ giải mã có trạng thái: đẩy byte vào, nhận về danh sách thông điệp + dòng log.
  createDecoder() { return new LineJsonDecoder(); }
}

export class LineJsonDecoder {
  constructor() { this.buf = new Uint8Array(0); this.text = new TextDecoder('utf-8'); this.scale = null; }

  push(data) {
    const bytes = typeof data === 'string' ? enc.encode(data) : data;
    if (this.buf.length) {
      const joined = new Uint8Array(this.buf.length + bytes.length);
      joined.set(this.buf); joined.set(bytes, this.buf.length);
      this.buf = joined;
    } else this.buf = bytes;
    const b = this.buf, out = [];
    let p = 0;
    while (p < b.length) {
      if (b[p] === BIN_MAGIC) {
        if (b.length - p < 3 || b.length - p < b[p + 2] + 5) break;
        const end = p + 3 + b[p + 2];
        if (crc16(b, p + 1, end) !== (b[end] | (b[end + 1] << 8))) { p++; continue; }   // hỏng: trượt tiếp để bắt lại nhịp
        const m = this._binary(b.subarray(p + 3, end), b[p + 1]);
        if (m) out.push(m);
        p = end + 2;
        continue;
      }
      let j = p;
      while (j < b.length && b[j] !== 10 && b[j] !== BIN_MAGIC) j++;
      if (j === b.length) break;
      this._line(b.subarray(p, j), out);
      p = b[j] === 10 ? j + 1 : j;
    }
    this.buf = b.length - p > 65536 ? new Uint8Array(0) : b.slice(p);   // chống tràn khi không có xuống dòng
    return out;
  }

  _line(bytes, out) {
    const line = this.text.decode(bytes).replace(/\r$/, '');
    if (!line) return;
    if (line[0] !== '{') { out.push({ t: T.LOG, msg: line, raw: true }); return; }
    let m;
    try { m = JSON.parse(line); } catch { out.push({ t: T.LOG, msg: line, raw: true, bad: true }); return; }
    if (m.t === T.HELLO) this.scale = Array.isArray(m.scale) ? m.scale : null;
    out.push(m);
  }

  _binary(p, type) {
    if (type !== BIN_LIVE || !this.scale || p.length < 16) return null;
    const d = new DataView(p.buffer, p.byteOffset, p.byteLength);
    const ok = d.getUint32(8, true);
    let at = 16;
    const v = this.scale.map((s, i) => {
      if (!((ok >>> i) & 1) || at + 2 > p.length) return 0;
      const x = d.getInt16(at, true) / s; at += 2;
      return x;
    });
    return { t: T.LIVE, ts: d.getUint32(0, true), n: d.getUint16(4, true), q: d.getUint16(6, true), v, ok, cand: d.getUint32(12, true), bin: p.length + 5 };
  }
}

// ---- Danh sách chỉ số: thứ tự trùng enum ui::Metric trong firmware (ecu_data.h) ----
// Thiết bị có thể gửi danh sách "metrics" trong hello; nếu có thì ưu tiên danh sách đó.
export const DEFAULT_METRICS = ['rpm', 'ect', 'iat', 'tps', 'map', 'o2', 'batt', 'speed', 'inj', 'ign', 'dtc'];
export const DEFAULT_SCALE = [1, 10, 10, 10, 10, 1000, 100, 10, 100, 10, 1];
