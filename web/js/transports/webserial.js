// webserial.js - cáp USB qua Web Serial (Chrome/Edge trên máy tính; Chrome Android bản mới).
// Đường nhanh nhất: USB CDC của ESP32-S3 là full-speed 12 Mb/s, độ trễ cỡ vài ms.
import { Transport } from './base.js';

const ESPRESSIF = 0x303a;
const KNOWN_FILTERS = [{ usbVendorId: ESPRESSIF }, { usbVendorId: 0x10c4 }, { usbVendorId: 0x1a86 }, { usbVendorId: 0x0403 }];

export class WebSerialTransport extends Transport {
  static id = 'serial';
  static label = 'Cáp USB (Serial)';
  static summary = 'Cắm cáp USB-C vào máy tính. Nhanh nhất, ổn định nhất.';
  static badge = 'Nhanh nhất';
  static supported() {
    if (!('serial' in navigator)) return { ok: false, why: 'Trình duyệt chưa hỗ trợ Web Serial (dùng Chrome hoặc Edge).' };
    if (!window.isSecureContext) return { ok: false, why: 'Cần trang HTTPS.' };
    return { ok: true, why: '' };
  }

  async open({ baudRate = 115200, reuse = false } = {}) {
    let port;
    if (reuse) {
      const ports = await navigator.serial.getPorts();
      port = ports.find((p) => p.getInfo().usbVendorId === ESPRESSIF) || ports[0];
      if (!port) throw new Error('Chưa có cổng đã cấp quyền');
    } else {
      port = await navigator.serial.requestPort({ filters: KNOWN_FILTERS });
    }
    await port.open({ baudRate, bufferSize: 16384 });
    // Mở cổng có thể kéo DTR/RTS: với ESP32-S3 tổ hợp này có thể làm chip reset hoặc vào chế độ nạp.
    // Ép RTS=0 (EN không bị kéo), DTR=1 (báo cho firmware biết có máy chủ).
    try { await port.setSignals({ dataTerminalReady: true, requestToSend: false }); } catch { /* một số bộ chuyển không hỗ trợ */ }
    this.port = port;
    const info = port.getInfo();
    this.name = info.usbVendorId === ESPRESSIF ? 'ESP32-S3 (USB)' : 'Cổng nối tiếp';
    this.opened = true;
    this.writer = port.writable.getWriter();
    this._readLoop();
    port.addEventListener?.('disconnect', () => this._closed('Rút cáp'));
  }

  async _readLoop() {
    try {
      while (this.port.readable) {
        this.reader = this.port.readable.getReader();
        try {
          for (;;) {
            const { value, done } = await this.reader.read();
            if (done) break;
            if (value) this.emit('data', value);
          }
        } finally { this.reader.releaseLock(); }
      }
    } catch (e) { this._closed(e?.message || 'Lỗi đọc'); return; }
    this._closed('Cổng đã đóng');
  }

  async write(bytes) { await this.writer.write(bytes); }
  reopenOptions() { return { reuse: true }; }

  async close() {
    const was = this.opened;
    this.opened = false;
    try { await this.reader?.cancel(); } catch { }
    try { this.writer?.releaseLock(); } catch { }
    try { await this.port?.close(); } catch { }
    if (was) this.emit('close', 'Đã ngắt');
  }
}
