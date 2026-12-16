// midi.js - USB MIDI (Web MIDI). Đường dự phòng cho máy mà Web Serial/WebUSB không dùng được.
// Chỉ có khi thiết bị đặt USB sang chế độ "MIDI" (trang Thiết bị). Mỗi gói: F0 7D <byte đã gói 7 bit> F7.
import { Transport } from './base.js';

const HEAD = [0xf0, 0x7d];

// 7 byte dữ liệu -> 1 byte bit cao + 7 byte 7 bit (MIDI SysEx không cho byte >= 0x80).
export function pack7(bytes) {
  const out = [];
  for (let i = 0; i < bytes.length; i += 7) {
    const part = bytes.slice(i, i + 7);
    let high = 0;
    part.forEach((b, k) => { high |= (b >> 7) << k; });
    out.push(high, ...Array.from(part, (b) => b & 0x7f));
  }
  return out;
}
export function unpack7(bytes) {
  const out = [];
  for (let i = 0; i < bytes.length; i += 8) {
    const high = bytes[i];
    for (let k = 1; k < 8 && i + k < bytes.length; k++) out.push(bytes[i + k] | (((high >> (k - 1)) & 1) << 7));
  }
  return new Uint8Array(out);
}
export const sysex = (bytes) => [...HEAD, ...pack7(bytes), 0xf7];

export class MidiTransport extends Transport {
  static id = 'midi';
  static label = 'Cáp USB (MIDI)';
  static summary = 'Dự phòng cho cáp USB. Đặt thiết bị sang chế độ USB "MIDI" trước.';
  static badge = 'Thử nghiệm';
  static supported() {
    if (!('requestMIDIAccess' in navigator)) return { ok: false, why: 'Trình duyệt chưa hỗ trợ Web MIDI.' };
    if (!window.isSecureContext) return { ok: false, why: 'Cần trang HTTPS.' };
    return { ok: true, why: '' };
  }

  async open() {
    const access = await navigator.requestMIDIAccess({ sysex: true });
    const match = (p) => /motoecu|tinyusb|espressif/i.test(`${p.name} ${p.manufacturer}`);
    const input = [...access.inputs.values()].find(match), output = [...access.outputs.values()].find(match);
    if (!input || !output) throw new Error('Không thấy thiết bị MIDI. Kiểm tra cáp và chế độ USB của thiết bị.');
    let pending = [];
    input.onmidimessage = (e) => {
      for (const b of e.data) {
        if (b === 0xf0) pending = [b];
        else if (b === 0xf7) {
          if (pending[0] === HEAD[0] && pending[1] === HEAD[1]) this.emit('data', unpack7(pending.slice(2)));
          pending = [];
        } else if (b < 0x80 && pending.length) { pending.push(b); if (pending.length > 2048) pending = []; }
      }
    };
    await input.open(); await output.open();
    access.onstatechange = (e) => { if (e.port === input && e.port.state === 'disconnected') this._closed('Rút cáp'); };
    this.access = access; this.input = input; this.output = output;
    this.opened = true; this.name = output.name || 'USB MIDI';
  }

  async write(bytes) { this.output.send(sysex(bytes)); }
  reopenOptions() { return {}; }
  async close() {
    const was = this.opened; this.opened = false;
    if (this.input) this.input.onmidimessage = null;
    try { await this.input?.close(); await this.output?.close(); } catch { }
    if (was) this.emit('close', 'Đã ngắt');
  }
}
