// protocol.js - định dạng khung và thông điệp giữa thiết bị (ESP32) và trang web.
// Đây là NƠI DUY NHẤT biết cách mã hóa. Muốn đổi sang khung nhị phân sau này: thêm một Codec mới, giữ nguyên phần còn lại.
//
// Giao thức v1: mỗi thông điệp là một đối tượng JSON trên MỘT dòng, kết thúc bằng '\n'.
//   * Dòng không bắt đầu bằng '{' là log gỡ lỗi của firmware: bỏ qua khỏi luồng dữ liệu, chỉ chuyển sang nhật ký.
//   * Khóa "t" là loại thông điệp. Loại lạ bị bỏ qua (tương thích về sau).
// Đặc tả đầy đủ: docs/11_web_giao_thuc.md

export const PROTO_VERSION = 1;

// Thiết bị -> web
export const T = Object.freeze({
  HELLO: 'hello', LIVE: 'live', LINK: 'link', DTC: 'dtc', PONG: 'pong', LOG: 'log', ERR: 'err',
});
// Web -> thiết bị
export const C = Object.freeze({
  HI: 'hi', SUB: 'sub', PING: 'ping', CMD: 'cmd',
});
// Lệnh được phép (danh sách trắng). Cố ý KHÔNG có lệnh ghi/xóa ECU.
export const CMDS = Object.freeze(['ecu_connect', 'ecu_disconnect', 'ecu_cancel', 'dtc_read']);

const enc = new TextEncoder();
const dec = new TextDecoder('utf-8');

// ---- Codec JSON-theo-dòng ----
export class LineJsonCodec {
  static id = 'jsonl';
  encode(msg) { return enc.encode(JSON.stringify(msg) + '\n'); }
  // Bộ giải mã có trạng thái: đẩy byte vào, nhận về danh sách thông điệp + dòng log.
  createDecoder() { return new LineJsonDecoder(); }
}

export class LineJsonDecoder {
  constructor() { this.buf = ''; this.stream = new TextDecoder('utf-8'); }
  push(bytes) {
    const out = [];
    this.buf += typeof bytes === 'string' ? bytes : this.stream.decode(bytes, { stream: true });
    let i;
    while ((i = this.buf.indexOf('\n')) >= 0) {
      const line = this.buf.slice(0, i).replace(/\r$/, '');
      this.buf = this.buf.slice(i + 1);
      if (!line) continue;
      if (line[0] !== '{') { out.push({ t: T.LOG, msg: line, raw: true }); continue; }
      try { out.push(JSON.parse(line)); }
      catch { out.push({ t: T.LOG, msg: line, raw: true, bad: true }); }
    }
    if (this.buf.length > 65536) this.buf = '';   // chống tràn khi không có xuống dòng
    return out;
  }
}

// Chỗ cho codec nhị phân (COBS + CRC16) ở phiên bản sau: tạo lớp cùng giao diện {encode, createDecoder}
// rồi đăng ký ở đây; phiên (session) chọn codec theo trường "codec" trong hello.
export const CODECS = { jsonl: LineJsonCodec };

// ---- Danh sách chỉ số: thứ tự trùng enum ui::Metric trong firmware (ecu_data.h) ----
// Thiết bị có thể gửi danh sách "metrics" trong hello; nếu có thì ưu tiên danh sách đó.
export const DEFAULT_METRICS = ['rpm', 'ect', 'iat', 'tps', 'map', 'o2', 'batt', 'speed', 'inj', 'ign', 'dtc'];
