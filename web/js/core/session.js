// session.js - một phiên làm việc: đường truyền + codec + bắt tay + đo độ trễ + canh chừng mất tín hiệu.
// Giao diện chỉ nói chuyện với Session, không biết đường truyền bên dưới là USB, BLE hay WiFi.
import { Emitter } from './emitter.js';
import { C, T, CMDS, PROTO_VERSION, DEFAULT_METRICS, CODECS, LineJsonCodec } from './protocol.js';

const STALL_MS = 3000;
const PING_MS = 2000;

export class Session extends Emitter {
  constructor() {
    super();
    this.state = 'idle';        // idle | connecting | handshake | ready | stalled | closed
    this.transport = null; this.hello = null; this.metrics = DEFAULT_METRICS;
    this.rtt = null; this.rttMin = null; this._rtts = [];
    this.stats = { msgs: 0, bytes: 0, rate: 0, rateBytes: 0 };
    this.hz = 10;
    this.codec = new LineJsonCodec();
  }

  _set(state, why = '') { if (this.state === state) return; this.state = state; this.emit('state', state, why); }

  async connect(TransportClass, opts = {}) {
    if (this.transport) await this.disconnect();
    this.hello = null; this.rtt = null; this._rtts = []; this.metrics = DEFAULT_METRICS;
    this._set('connecting');
    const tr = new TransportClass();
    this.transport = tr; this.TransportClass = TransportClass; this.lastOpts = opts;
    this.decoder = this.codec.createDecoder();
    tr.on('data', (d) => this._onData(d));
    tr.on('close', (why) => this._onClose(why));
    try { await tr.open(opts); }
    catch (e) { this.transport = null; this._set('idle'); throw e; }
    this.name = tr.name; this.transportId = TransportClass.id;
    this._set('handshake');
    this._lastRx = performance.now(); this._lastRate = performance.now(); this._cnt = 0; this._bytes = 0;
    this._startTimers();
    this._sendHi(); // gửi lại nếu chưa có hello (thiết bị bật chậm)
    this._hiRetry = setInterval(() => { if (!this.hello) this._sendHi(); else { clearInterval(this._hiRetry); } }, 1000);
    this._hiTimeout = setTimeout(() => { if (!this.hello && this.transport) this.emit('warn', 'Chưa nhận được phản hồi từ thiết bị. Kiểm tra firmware đã bật giao thức web chưa.'); }, 5000);
  }

  _sendHi() { this.send({ t: C.HI, proto: PROTO_VERSION, client: 'web/0.1' }); }

  async disconnect() {
    this._stopTimers();
    const tr = this.transport;
    this.transport = null;
    if (tr) { try { await tr.close(); } catch { } }
    this._set('idle');
  }

  _startTimers() {
    this._watch = setInterval(() => {
      const now = performance.now();
      if (this.state === 'ready' && now - this._lastRx > STALL_MS) this._set('stalled');
      if (now - this._lastRate >= 1000) {
        const dt = (now - this._lastRate) / 1000;
        this.stats.rate = this._cnt / dt; this.stats.rateBytes = this._bytes / dt;
        this._cnt = 0; this._bytes = 0; this._lastRate = now; this.emit('stats', this.stats);
      }
    }, 500);
    this._pinger = setInterval(() => { if (this.state === 'ready' || this.state === 'stalled') this._ping(); }, PING_MS);
  }
  _stopTimers() {
    [this._watch, this._pinger, this._hiRetry, this._hiTimeout].forEach((t) => { clearInterval(t); clearTimeout(t); });
  }

  _ping() { this._pid = (this._pid || 0) + 1; this._pt = this._pt || {}; this._pt[this._pid] = performance.now(); this.send({ t: C.PING, id: this._pid }); }

  send(msg) {
    const tr = this.transport;
    if (!tr || !tr.opened) return Promise.resolve();
    return tr.write(this.codec.encode(msg)).catch((e) => this.emit('warn', 'Gửi lỗi: ' + (e?.message || e)));
  }
  // Lệnh có kiểm tra danh sách trắng ở phía web (thiết bị cũng kiểm tra lại).
  command(c, extra = {}) {
    if (!CMDS.includes(c)) { this.emit('warn', 'Lệnh không hợp lệ: ' + c); return Promise.resolve(); }
    return this.send({ t: C.CMD, c, ...extra });
  }
  setRate(hz) { this.hz = hz; if (this.state === 'ready' || this.state === 'stalled') this.send({ t: C.SUB, hz }); }

  _onData(d) {
    const now = performance.now();
    this._lastRx = now;
    this._bytes += typeof d === 'string' ? d.length : d.byteLength;
    for (const m of this.decoder.push(d)) { this._cnt++; this._dispatch(m, now); }
    if (this.state === 'stalled') this._set('ready');
  }

  _dispatch(m, now) {
    switch (m.t) {
      case T.HELLO:
        if (m.proto !== PROTO_VERSION) this.emit('warn', `Thiết bị dùng giao thức v${m.proto}, trang này hiểu v${PROTO_VERSION}.`);
        this.hello = m;
        if (Array.isArray(m.metrics) && m.metrics.length) this.metrics = m.metrics;
        if (m.codec && m.codec !== 'jsonl' && CODECS[m.codec]) { /* chỗ chuyển codec nhị phân về sau */ }
        this._set('ready');
        this.emit('hello', m);
        this.send({ t: C.SUB, hz: this.hz, what: ['live', 'link', 'dtc'] });
        this._ping();
        break;
      case T.LIVE: {
        const values = {};
        const v = m.v || [];
        this.metrics.forEach((id, i) => {
          const ok = !!((m.ok >>> i) & 1);
          values[id] = { v: ok ? v[i] : null, ok, cand: ok && !!((m.cand >>> i) & 1) };
        });
        this.emit('live', { ts: m.ts, n: m.n, values, raw: m, at: Date.now() });
        break;
      }
      case T.LINK: this.emit('link', m); break;
      case T.DTC: this.emit('dtc', m); break;
      case T.PONG: {
        const t0 = this._pt?.[m.id];
        if (t0 != null) {
          delete this._pt[m.id];
          const r = now - t0;
          this._rtts.push(r); if (this._rtts.length > 20) this._rtts.shift();
          const sorted = this._rtts.slice().sort((a, b) => a - b);
          this.rtt = sorted[sorted.length >> 1]; this.rttMin = sorted[0];
          this.emit('rtt', this.rtt, r);
        }
        break;
      }
      case T.LOG: this.emit('log', m); break;
      case T.ERR: this.emit('err', m); break;
      default: break;     // loại lạ: bỏ qua để tương thích về sau
    }
    this.emit('message', m);
  }

  _onClose(why) {
    this._stopTimers();
    this.transport = null;
    this._set('closed', why);
    this.emit('closed', why);
  }
}
