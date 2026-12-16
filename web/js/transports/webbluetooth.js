// webbluetooth.js - BLE (Web Bluetooth). Không cáp, không phải đổi WiFi.
// Dùng dịch vụ kiểu Nordic UART (NUS) để các công cụ BLE thông dụng cũng đọc được:
//   service 6e400001-..., RX (web ghi vào thiết bị) 6e400002-..., TX (thiết bị gửi, notify) 6e400003-...
// Chrome (Android, máy tính) có Web Bluetooth. Safari trên iPhone KHÔNG có: dùng trình duyệt Bluefy.
import { Transport } from './base.js';

export const NUS = {
  service: '6e400001-b5a3-f393-e0a9-e50e24dcca9e',
  rx: '6e400002-b5a3-f393-e0a9-e50e24dcca9e',
  tx: '6e400003-b5a3-f393-e0a9-e50e24dcca9e',
};

export class WebBluetoothTransport extends Transport {
  static id = 'ble';
  static label = 'Bluetooth (BLE)';
  static summary = 'Không cáp, không đổi WiFi. Android và iPhone (qua Bluefy).';
  static badge = 'Không cáp';
  static supported() {
    if (!('bluetooth' in navigator)) {
      return { ok: false, why: 'Trình duyệt chưa có Web Bluetooth. Trên iPhone hãy mở trang này bằng trình duyệt Bluefy.' };
    }
    if (!window.isSecureContext) return { ok: false, why: 'Cần trang HTTPS.' };
    return { ok: true, why: '' };
  }

  // name: tên thiết bị từ mã QR (hộp chọn chỉ hiện đúng thiết bị đó). device: dùng lại để tự nối lại.
  async open({ chunk = 20, name = '', device = null } = {}) {
    this.chunk = chunk;
    const dev = device || await navigator.bluetooth.requestDevice({
      filters: name ? [{ name }] : [{ services: [NUS.service] }, { namePrefix: 'MotoECU' }],
      optionalServices: [NUS.service],
    });
    this._onGone = () => this._closed('Mất kết nối Bluetooth');
    dev.addEventListener('gattserverdisconnected', this._onGone);
    const server = await dev.gatt.connect();
    const svc = await server.getPrimaryService(NUS.service);
    this.rx = await svc.getCharacteristic(NUS.rx);
    this.tx = await svc.getCharacteristic(NUS.tx);
    this.tx.addEventListener('characteristicvaluechanged', (e) => {
      const v = e.target.value;
      this.emit('data', new Uint8Array(v.buffer, v.byteOffset, v.byteLength));
    });
    await this.tx.startNotifications();
    this.dev = dev; this.opened = true; this.name = dev.name || 'Thiết bị BLE';
  }

  async write(bytes) {
    for (let i = 0; i < bytes.length; i += this.chunk) {
      const part = bytes.slice(i, i + this.chunk);
      if (this.rx.writeValueWithoutResponse) await this.rx.writeValueWithoutResponse(part);
      else await this.rx.writeValue(part);
    }
  }

  reopenOptions() { return { device: this.dev }; }

  async close() {
    const was = this.opened; this.opened = false;
    try { this.dev?.removeEventListener('gattserverdisconnected', this._onGone); this.dev?.gatt?.disconnect(); } catch { }
    if (was) this.emit('close', 'Đã ngắt');
  }
}
