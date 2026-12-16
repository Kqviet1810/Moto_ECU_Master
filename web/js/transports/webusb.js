// webusb.js - USB trực tiếp qua WebUSB (Chrome trên Android). Dùng khi Web Serial không có.
// Nói chuyện với giao diện CDC-ACM của ESP32-S3 bằng endpoint bulk. KHÔNG chạy được nếu hệ điều hành đã chiếm
// giao diện CDC (Chrome báo "Access denied"): khi đó dùng BLE hoặc WiFi. Chưa kiểm chứng trên máy thật.
import { Transport } from './base.js';

export class WebUsbTransport extends Transport {
  static id = 'webusb';
  static label = 'Cáp USB (WebUSB)';
  static summary = 'Điện thoại Android cắm cáp USB-C trực tiếp vào thiết bị.';
  static badge = 'Thử nghiệm';
  static supported() {
    if (!('usb' in navigator)) return { ok: false, why: 'Trình duyệt chưa hỗ trợ WebUSB.' };
    if (!window.isSecureContext) return { ok: false, why: 'Cần trang HTTPS.' };
    return { ok: true, why: '' };
  }

  async open({ reuse = false } = {}) {
    const dev = reuse ? (await navigator.usb.getDevices()).find((d) => d.vendorId === 0x303a)
      : await navigator.usb.requestDevice({ filters: [{ vendorId: 0x303a }] });
    if (!dev) throw new Error('Chưa thấy thiết bị USB đã cấp quyền');
    await dev.open();
    if (!dev.configuration) await dev.selectConfiguration(1);
    // Tìm giao diện dữ liệu CDC (class 0x0A) có endpoint bulk vào/ra, và giao diện điều khiển (class 0x02).
    let data = null, ctrl = null;
    for (const itf of dev.configuration.interfaces) {
      const alt = itf.alternates[0];
      if (alt.interfaceClass === 0x0a) data = { itf, alt };
      if (alt.interfaceClass === 0x02) ctrl = { itf, alt };
    }
    if (!data) { await dev.close(); throw new Error('Không thấy giao diện CDC trên thiết bị'); }
    if (ctrl) { try { await dev.claimInterface(ctrl.itf.interfaceNumber); } catch { } }
    await dev.claimInterface(data.itf.interfaceNumber);
    this.epIn = data.alt.endpoints.find((e) => e.direction === 'in' && e.type === 'bulk');
    this.epOut = data.alt.endpoints.find((e) => e.direction === 'out' && e.type === 'bulk');
    if (!this.epIn || !this.epOut) throw new Error('Thiếu endpoint bulk');
    if (ctrl) {
      try {   // SET_CONTROL_LINE_STATE: DTR=1, RTS=0
        await dev.controlTransferOut({ requestType: 'class', recipient: 'interface', request: 0x22, value: 0x01, index: ctrl.itf.interfaceNumber });
      } catch { }
    }
    this.dev = dev; this.opened = true; this.name = dev.productName || 'ESP32-S3 (WebUSB)';
    navigator.usb.addEventListener('disconnect', (e) => { if (e.device === dev) this._closed('Rút cáp'); });
    this._loop();
  }

  async _loop() {
    try {
      while (this.opened) {
        const r = await this.dev.transferIn(this.epIn.endpointNumber, 512);
        if (r.status === 'ok' && r.data.byteLength) this.emit('data', new Uint8Array(r.data.buffer, r.data.byteOffset, r.data.byteLength));
      }
    } catch (e) { this._closed(e?.message || 'Lỗi USB'); }
  }

  async write(bytes) { await this.dev.transferOut(this.epOut.endpointNumber, bytes); }
  reopenOptions() { return { reuse: true }; }

  async close() {
    const was = this.opened; this.opened = false;
    try { await this.dev?.close(); } catch { }
    if (was) this.emit('close', 'Đã ngắt');
  }
}
