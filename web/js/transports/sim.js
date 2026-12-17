// sim.js - thiết bị ẢO nói đúng giao thức v1, để phát triển/giới thiệu giao diện khi chưa có board.
// SimDevice là phía "thiết bị" (chạy được cả trong Node để kiểm thử); SimTransport nối nó vào phiên như một đường truyền.
// Dữ liệu là MÔ PHỎNG (hello.sim = true): giao diện luôn hiện banner nói rõ, KHÔNG phải xe thật.
import { Transport } from './base.js';
import { SimStorage } from './sim_store.js';
import { LineJsonCodec, PROTO_VERSION, DEFAULT_METRICS, DEFAULT_SCALE, CMDS, encodeLiveBin } from '../core/protocol.js';

const SCENARIOS = {
  normal:   { label: 'Chạy bình thường', dtc: [], overheat: false },
  fault:    { label: 'Có mã lỗi',        dtc: ['12-1', '21-1'], sto: ['8-1'], overheat: false },
  overheat: { label: 'Quá nhiệt',        dtc: ['7-1'], overheat: true },
  noecu:    { label: 'ECU không trả lời (để xem màn hình lỗi)', dtc: [], overheat: false, noEcu: true },
};
export const SIM_SCENARIOS = Object.fromEntries(Object.entries(SCENARIOS).map(([k, v]) => [k, v.label]));

const STAGES = ['pre', 'wake', 'identify', 'tables', 'layout', 'done'];

export class SimDevice {
  constructor(send, { scenario = 'normal', now = () => Date.now(), t0 = null } = {}) {
    this.send = send; this.scn = SCENARIOS[scenario] || SCENARIOS.normal; this.now = now;
    this.t0 = t0 ?? now(); this.seq = 0; this.hz = 10; this.timer = null; this.timeouts = [];
    this.link = { state: 'idle', stage: 'none', attempt: 0, attempt_max: 8, tables: [0, 0], frames: 0, reconn: 0 };
    this.dtcRead = false; this.bin = false;
    this.cfg = { ble: true, wifi: 'off', usb: 'serial', ssid: '', pass_set: false };
    this.codec = new LineJsonCodec();
    this.decoder = this.codec.createDecoder();
    this.store = new SimStorage();
  }
  ms() { return this.now() - this.t0; }
  emit(msg) { this.send(JSON.stringify(msg) + '\n'); }
  // Nhận byte/chuỗi từ web.
  receive(data) { for (const m of this.decoder.push(data)) this._handle(m); }
  _handle(m) {
    switch (m.t) {
      case 'hi':
        this.bin = m.codec === 'bin1';
        this.emit({ t: 'hello', proto: PROTO_VERSION, dev: 'MotoECU-SIM', name: 'MotoECU-SIM', fw: 'sim-0.4', codec: this.bin ? 'bin1' : 'jsonl', codecs: ['jsonl', 'bin1'], sim: true,
                    metrics: DEFAULT_METRICS, scale: DEFAULT_SCALE, caps: ['live', 'link', 'dtc', 'stat', 'cfg', 'store'], hz_max: 20, uptime: this.ms(), auth: true });
        this._link();
        break;
      case 'sub':
        if (m.codec) this.bin = m.codec === 'bin1';
        this._setRate(Math.max(1, Math.min(20, +m.hz || this.hz)));
        break;
      case 'cfg_set': {
        for (const k of ['ble', 'wifi', 'usb', 'ssid']) if (m[k] !== undefined) this.cfg[k] = m[k];
        if (m.pass !== undefined) this.cfg.pass_set = !!m.pass;
        this.cfg.changed = true;
        this._cfg();
        break;
      }
      case 'cfg_get': this._cfg(); break;
      case 'stat_get': this.emit({ t: 'stat', heap: 0, heap_min: 0, heap_big: 0, psram: 0, psram_total: 0, uptime: Math.round(this.ms() / 1000), clients: 1 }); break;
      case 'ping': this.emit({ t: 'pong', id: m.id, dts: this.ms() }); break;
      case 'cmd': this._cmd(m); break;
      case 'st': this.emit(this.store.handle(m)); break;
      default: break;   // loại lạ: bỏ qua
    }
  }
  _cmd(m) {
    if (!CMDS.includes(m.c)) { this.emit({ t: 'err', code: 'cmd_denied', msg: 'Lệnh không được phép: ' + m.c }); return; }
    if (m.c === 'ecu_connect') this._probe();
    else if (m.c === 'ecu_disconnect' || m.c === 'ecu_cancel') { this._clear(); this.link.state = 'idle'; this.link.stage = 'none'; this.link.wake = ''; this.link.fail = 'none'; this.dtcRead = false; this._link(); }
    else if (m.c === 'dtc_read') { this.dtcRead = true; this._dtc(); }
  }
  _cfg() {
    const { changed, ...c } = this.cfg;
    this.emit({ t: 'cfg', ...c, ap_ssid: 'MotoECU-SIM', ap_pass: 'moPhong2345', host: 'motoecu-sim.local', ip: '', key: 'MOPHONG2', reboot_needed: !!changed });
  }
  _clear() { this.timeouts.forEach(clearTimeout); this.timeouts = []; }
  _probe() {
    this._clear();
    const L = this.link;
    L.state = 'probing'; L.stage = 'pre'; L.attempt = 0; L.wake = ''; L.fail = 'none'; L.tables = [0, 24]; this.dtcRead = false;
    // Dòng thời gian giống thiết bị thật: kiểm tra đường K → thử vài kiểu đánh thức → nhận diện → kiểm kê bảng → chọn bố cục.
    const steps = [[400, () => { L.stage = 'pre'; }]];
    const wakes = this.scn.noEcu ? 8 : 2;
    for (let a = 1; a <= wakes; a++) steps.push([550, () => { L.stage = 'wake'; L.attempt = a; L.wake = 'ABC'[(a - 1) % 3]; }]);
    if (this.scn.noEcu) steps.push([500, () => { L.state = 'failed'; L.fail = 'noresp'; }]);
    else {
      steps.push([450, () => { L.stage = 'identify'; }]);
      for (let k = 1; k <= 4; k++) steps.push([300, () => { L.stage = 'tables'; L.tables = [k * 6, 24]; }]);
      steps.push([450, () => { L.stage = 'layout'; }]);
      steps.push([450, () => { L.stage = 'done'; L.state = 'connected'; L.tables = [24, 24]; L.reconn = 0; this.dtcRead = true; this._dtc(); }]);
    }
    let at = 0;
    for (const [dt, fn] of steps) { at += dt; this.timeouts.push(setTimeout(() => { fn(); this._link(); }, at)); }
    this._link();
  }
  _setRate(hz) {
    this.hz = hz;
    if (this.timer) clearInterval(this.timer);
    this.timer = setInterval(() => this._live(), Math.round(1000 / hz));
  }
  _link() {
    const L = this.link, ok = L.state === 'connected';
    this.emit({ t: 'link', sim: true, state: L.state, stage: L.stage, fail: L.fail || 'none', attempt: L.attempt, attempt_max: L.attempt_max,
                tables: L.tables, ecm: ok ? '39 10 K0 5 0' : '', ecm_label: ok ? 'SIM-ECM' : '', profile: ok ? 'sim' : '',
                layout: ok ? 'sim_v1' : '', verdict: ok ? 'confident' : 'none', conf: ok ? 7 : 0, cand: ok ? 3 : 0,
                frames: L.frames, reconn: L.reconn, wake: L.wake || (ok ? 'A' : ''), primary: ok ? 17 : 0 });
  }
  _dtc() {
    this.emit({ t: 'dtc', read: this.dtcRead, cur: this.dtcRead ? this.scn.dtc : [], sto: this.dtcRead ? (this.scn.sto || []) : [] });
  }
  _live() {
    const L = this.link, ok = L.state === 'connected', t = this.ms() / 1000;
    this.seq++;
    if (!ok) { this.emit({ t: 'live', ts: this.ms(), n: this.seq, v: DEFAULT_METRICS.map(() => 0), ok: 0, cand: 0 }); return; }
    L.frames++;
    if (this.seq % this.hz === 0) this._link();   // thiết bị thật cũng báo trạng thái liên kết khoảng 1 lần/giây
    const s = 0.5 + 0.5 * Math.sin(t * 0.55), s2 = 0.5 + 0.5 * Math.sin(t * 1.9 + 1);
    const thr = s * s * (0.75 + 0.25 * s2);
    const rpm = 1650 + thr * 6600 + 40 * Math.sin(t * 17);
    const warm = 1 - Math.exp(-t / 60);
    const ect = this.scn.overheat ? 96 + Math.min(24, t * 0.6) : 38 + 52 * warm + 3 * thr;
    const v = [
      rpm, ect, 31 + 6 * warm, thr * 100, 34 + thr * 58, 0.45 + 0.4 * Math.sin(t * 3.1),
      13.7 + 0.25 * Math.sin(t * 0.7) - 0.3 * thr, rpm > 2200 ? (rpm - 2200) * 0.0105 : 0,
      1.4 + thr * 3.4, 10 + (rpm / 8000) * 24, this.scn.dtc.length,
    ].map((x) => Math.round(x * 100) / 100);
    // o2 (bit 5), inj (8), ign (9) giả làm "ứng viên" để thử cách giao diện gắn nhãn.
    const frame = { t: 'live', ts: this.ms(), n: this.seq, v, ok: 0x7ff, cand: (1 << 5) | (1 << 8) | (1 << 9) };
    if (this.bin) this.send(encodeLiveBin(frame, DEFAULT_SCALE)); else this.emit(frame);
  }
  stop() { clearInterval(this.timer); this._clear(); this.timer = null; }
}

export class SimTransport extends Transport {
  static id = 'sim';
  static label = 'Mô phỏng';
  static summary = 'Thiết bị ảo trong trình duyệt. Xem thử giao diện khi chưa có board.';
  static badge = 'Không cần board';
  static supported() { return { ok: true, why: '' }; }
  async open({ scenario = 'normal' } = {}) {
    this.dev = new SimDevice((s) => queueMicrotask(() => this.emit('data', s)), { scenario });
    this.opened = true; this.name = 'Thiết bị ảo (' + (SCENARIOS[scenario]?.label || scenario) + ')';
  }
  async write(bytes) { this.dev.receive(bytes); }
  async close() { const was = this.opened; this.opened = false; this.dev?.stop(); if (was) this.emit('close', 'Đã ngắt'); }
}
