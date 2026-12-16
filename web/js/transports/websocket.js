// websocket.js - WebSocket qua WiFi.
// LƯU Ý: trang HTTPS (GitHub/Cloudflare) KHÔNG được mở ws:// tới thiết bị trong mạng LAN (trình duyệt chặn nội dung hỗn hợp).
// Đường này chạy tốt khi trang do chính ESP32 phục vụ (http://...), hoặc khi nối tới localhost.
import { Transport } from './base.js';

function isLocalHost(h) { return h === 'localhost' || h === '127.0.0.1' || h === '[::1]'; }

export class WebSocketTransport extends Transport {
  static id = 'ws';
  static label = 'WiFi (WebSocket)';
  static summary = 'Nối qua WiFi. Chạy khi mở trang do thiết bị phát (http://...).';
  static badge = '';
  static supported() {
    if (!('WebSocket' in window)) return { ok: false, why: 'Trình duyệt không có WebSocket.' };
    return { ok: true, why: '' };
  }
  // Địa chỉ gợi ý: nếu trang do thiết bị phát thì dùng chính máy chủ đó.
  static defaultUrl() {
    if (location.protocol === 'http:') return `ws://${location.host}/ws`;
    return 'ws://192.168.4.1/ws';
  }
  // Cảnh báo trước khi nối nếu chắc chắn bị chặn.
  static blockedReason(url) {
    try {
      const u = new URL(url);
      if (location.protocol === 'https:' && u.protocol === 'ws:' && !isLocalHost(u.hostname)) {
        return 'Trang đang ở HTTPS nên trình duyệt chặn ws:// tới thiết bị trong mạng. Hãy mở trang do thiết bị phát (http://...) hoặc dùng USB/BLE.';
      }
    } catch { return 'Địa chỉ không hợp lệ.'; }
    return '';
  }

  open({ url } = {}) {
    url = url || WebSocketTransport.defaultUrl();
    const why = WebSocketTransport.blockedReason(url);
    if (why) return Promise.reject(new Error(why));
    return new Promise((resolve, reject) => {
      const ws = new WebSocket(url);
      ws.binaryType = 'arraybuffer';
      const to = setTimeout(() => { try { ws.close(); } catch { } reject(new Error('Hết thời gian chờ nối')); }, 6000);
      ws.onopen = () => { clearTimeout(to); this.ws = ws; this.url = url; this.opened = true; this.name = new URL(url).host; resolve(); };
      ws.onerror = () => { clearTimeout(to); reject(new Error('Không nối được ' + url)); };
      ws.onmessage = (e) => {
        if (typeof e.data === 'string') this.emit('data', e.data.endsWith('\n') ? e.data : e.data + '\n');
        else this.emit('data', new Uint8Array(e.data));
      };
      ws.onclose = () => this._closed('Mất kết nối WiFi');
    });
  }

  async write(bytes) { this.ws.send(new TextDecoder().decode(bytes)); }
  reopenOptions() { return { url: this.url }; }
  async close() {
    const was = this.opened; this.opened = false;
    try { this.ws?.close(); } catch { }
    if (was) this.emit('close', 'Đã ngắt');
  }
}
