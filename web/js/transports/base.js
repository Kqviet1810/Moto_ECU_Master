// base.js - giao diện chung cho mọi đường truyền. Thêm đường mới = kế thừa lớp này rồi đăng ký ở index.js.
//
//   static id        định danh ngắn ('serial', 'ble', ...)
//   static label     tên hiện trên màn hình Kết nối
//   static summary   mô tả một dòng
//   static supported()  -> { ok:boolean, why:string }  (kiểm tra tính năng trình duyệt, KHÔNG mở thiết bị)
//   open(opts)       mở (phải gọi từ thao tác người dùng với serial/usb/ble)
//   write(bytes)     gửi byte
//   close()          đóng
//   phát sự kiện: 'data' (Uint8Array | string), 'close' (lý do)
import { Emitter } from '../core/emitter.js';

export class Transport extends Emitter {
  static id = 'base';
  static label = 'Cơ sở';
  static summary = '';
  static badge = '';            // nhãn nhỏ: 'Nhanh nhất', 'Không cáp'...
  static supported() { return { ok: false, why: 'chưa cài đặt' }; }

  constructor() { super(); this.opened = false; this.name = ''; }
  async open(_opts) { throw new Error('open() chưa cài đặt'); }
  async write(_bytes) { throw new Error('write() chưa cài đặt'); }
  async close() { }
  _closed(reason) {
    if (!this.opened) return;
    this.opened = false;
    this.emit('close', reason || '');
  }
}
