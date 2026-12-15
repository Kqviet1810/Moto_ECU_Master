// replay.js - phát lại tệp ghi (JSONL do chính trang xuất ra, hoặc log chụp từ cổng nối tiếp).
// Cho phép xem lại một chuyến chạy, và gửi tệp cho người khác phân tích mà không cần board.
import { Transport } from './base.js';
import { LineJsonCodec } from '../core/protocol.js';

export class ReplayTransport extends Transport {
  static id = 'replay';
  static label = 'Phát lại tệp';
  static summary = 'Mở tệp .jsonl đã ghi để xem lại.';
  static badge = '';
  static supported() { return { ok: true, why: '' }; }

  async open({ text, name = 'tệp ghi', speed = 1 }) {
    if (!text) throw new Error('Chưa chọn tệp');
    const dec = new LineJsonCodec().createDecoder();
    const msgs = dec.push(text.endsWith('\n') ? text : text + '\n').filter((m) => m && m.t);
    this.hello = msgs.find((m) => m.t === 'hello');
    this.items = msgs.filter((m) => m.t === 'live' || m.t === 'link' || m.t === 'dtc');
    if (!this.items.length) throw new Error('Tệp không có dữ liệu');
    this.speed = speed; this.opened = true; this.name = name; this._timers = [];
  }
  async write(bytes) {
    const m = new LineJsonCodec().createDecoder().push(bytes)[0];
    if (!m) return;
    if (m.t === 'hi') {
      this._out(this.hello || { t: 'hello', proto: 1, dev: 'replay', fw: '-', codec: 'jsonl', sim: false, metrics: undefined });
      this._play();
    } else if (m.t === 'ping') this._out({ t: 'pong', id: m.id, dts: 0 });
  }
  _out(o) { this.emit('data', JSON.stringify(o) + '\n'); }
  _play() {
    const t0 = this.items.find((m) => m.t === 'live')?.ts ?? 0;
    this.items.forEach((m) => {
      const at = Math.max(0, ((m.ts ?? t0) - t0) / this.speed);
      this._timers.push(setTimeout(() => this._out(m), at));
    });
    const last = this.items[this.items.length - 1];
    this._timers.push(setTimeout(() => this._closed('Hết tệp'), ((last.ts ?? t0) - t0) / this.speed + 300));
  }
  async close() { const was = this.opened; this._timers?.forEach(clearTimeout); this.opened = false; if (was) this.emit('close', 'Đã ngắt'); }
}
