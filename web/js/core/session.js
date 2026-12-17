// session.js - một phiên làm việc: đường truyền + codec + bắt tay + đo độ trễ + canh chừng mất tín hiệu + tự nối lại.
// Giao diện chỉ nói chuyện với Session, không biết đường truyền bên dưới là USB, BLE hay WiFi.
import { Emitter } from './emitter.js';
import { C, T, CMDS, PROTO_VERSION, DEFAULT_METRICS, LineJsonCodec } from './protocol.js';
import { deviceByName, saveDevice } from './pairing.js';
import { LatencyMeter } from './latency.js';
import { crc32 } from './zip.js';

const STALL_MS = 3000;
const PING_MS = 2000;
const RETRY_MS = [1000, 2000, 4000, 8000, 8000, 8000];

export class Session extends Emitter {
  constructor() {
    super();
    this.state = 'idle';        // idle | connecting | handshake | ready | stalled | closed
    this.transport = null; this.hello = null; this.metrics = DEFAULT_METRICS;
    this.rtt = null; this.rttMin = null; this._rtts = [];
    this.stats = { msgs: 0, bytes: 0, rate: 0, rateBytes: 0 };
    this.hz = 10;
    this.codecPref = 'bin1';     // thiết bị không hỗ trợ thì tự dùng JSON
    this.authed = true;
    this.retrying = false;
    this.meter = new LatencyMeter();
    this.codec = new LineJsonCodec();
    this.storage = globalThis.localStorage;
  }

  _set(state, why = '') { if (this.state === state) return; this.state = state; this.emit('state', state, why); }

  async connect(TransportClass, opts = {}) {
    this._cancelRetry();
    await this._open(TransportClass, opts);
  }

  async _open(TransportClass, opts) {
    if (this.transport) await this._drop();
    this.hello = null; this.rtt = null; this._rtts = []; this.metrics = DEFAULT_METRICS; this.meter.reset();
    this.authed = true; this._key = opts.key || ''; this._triedSaved = !!opts.key;
    this._set('connecting');
    const tr = new TransportClass();
    this.transport = tr; this.TransportClass = TransportClass; this.lastOpts = opts;
    this.decoder = this.codec.createDecoder();
    tr.on('data', (d) => { if (this.transport === tr) this._onData(d); });
    tr.on('close', (why) => { if (this.transport === tr) this._onClose(why); });
    try { await tr.open(opts); }
    catch (e) { if (this.transport === tr) { this.transport = null; this._set(this.retrying ? 'closed' : 'idle'); } throw e; }
    this.name = tr.name; this.transportId = TransportClass.id;
    this._set('handshake');
    this._lastRx = performance.now(); this._lastRate = performance.now(); this._cnt = 0; this._bytes = 0;
    this._startTimers();
    this._sendHi(); // gửi lại nếu chưa có hello (thiết bị bật chậm)
    this._hiRetry = setInterval(() => { if (!this.hello) this._sendHi(); else { clearInterval(this._hiRetry); } }, 1000);
    this._hiTimeout = setTimeout(() => { if (!this.hello && this.transport) this.emit('warn', 'Chưa nhận được phản hồi từ thiết bị. Kiểm tra firmware đã bật giao thức web chưa.'); }, 5000);
  }

  _sendHi() {
    const hi = { t: C.HI, proto: PROTO_VERSION, client: 'web/0.4', codec: this.codecPref };
    if (this._key) hi.key = this._key;
    this.send(hi);
  }

  // Người dùng nhập mã ghép nối khi đang nối.
  enterKey(key) { this._key = String(key || '').trim(); this._triedSaved = true; this._sendHi(); }

  async disconnect() {
    this._cancelRetry();
    await this._drop();
    this._set('idle');
  }

  async _drop() {
    this._stopTimers();
    this._stFail('closed', 'Đã ngắt kết nối');
    const tr = this.transport;
    this.transport = null;
    if (tr) { try { await tr.close(); } catch { } }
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
  // Lệnh ECU có kiểm tra danh sách trắng ở phía web (thiết bị cũng kiểm tra lại).
  command(c, extra = {}) {
    if (!CMDS.includes(c)) { this.emit('warn', 'Lệnh không hợp lệ: ' + c); return Promise.resolve(); }
    if (!this.authed) this.emit('needkey');
    return this.send({ t: C.CMD, c, ...extra });
  }
  setRate(hz) { this.hz = hz; if (this.state === 'ready' || this.state === 'stalled') this.send({ t: C.SUB, hz }); }
  setCodec(codec) { this.codecPref = codec; this.meter.reset(); if (this.state === 'ready' || this.state === 'stalled') this.send({ t: C.SUB, hz: this.hz, codec }); }
  get canConfigure() { return !!this.hello?.caps?.includes('cfg'); }
  getConfig() { return this.send({ t: C.CFG_GET }); }
  setConfig(fields) { return this.send({ t: C.CFG_SET, ...fields }); }
  getStat() { return this.send({ t: C.STAT_GET }); }

  // ---- dữ liệu lưu trên thiết bị (thẻ SD / flash), docs/11 mục Lưu trữ ----
  get canStore() { return !!this.hello?.caps?.includes('store'); }
  // Gửi một yêu cầu {t:'st', op, rq, ...} và chờ câu trả lời cùng rq. Thiết bị bận thì tự thử lại vài lần.
  async stCall(op, args = {}, timeout = 6000) {
    for (let attempt = 0; ; attempt++) {
      try { return await this._stOnce(op, args, timeout); }
      catch (e) { if (e.code !== 'busy' || attempt >= 4) throw e; await new Promise((r) => setTimeout(r, 120 * (attempt + 1))); }
    }
  }
  _stOnce(op, args, timeout) {
    if (!this.transport?.opened) return Promise.reject(Object.assign(new Error('Chưa nối thiết bị'), { code: 'closed' }));
    this._rq = (this._rq || 0) + 1;
    const rq = this._rq;
    this._stPending = this._stPending || new Map();
    return new Promise((res, rej) => {
      const t = setTimeout(() => { this._stPending.delete(rq); rej(Object.assign(new Error('Thiết bị không trả lời'), { code: 'timeout' })); }, timeout);
      this._stPending.set(rq, { res, rej, t });
      this.send({ t: C.ST, op, rq, ...args });
    });
  }
  _stFail(code, msg) {
    for (const [rq, p] of this._stPending || []) { clearTimeout(p.t); p.rej(Object.assign(new Error(msg), { code })); this._stPending.delete(rq); }
  }
  // Đọc cả một tệp trên thiết bị (từng đoạn, kiểm CRC từng đoạn). Trả Uint8Array.
  async stFile(vid, seq, f, { onProgress, maxBytes = 4 * 1024 * 1024 } = {}) {
    const first = await this.stCall('get', { vid, seq, f, off: 0 });
    if (first.size > maxBytes) throw Object.assign(new Error('Tệp quá lớn'), { code: 'big' });
    const out = new Uint8Array(first.size);
    const put = (m) => {
      const b = Uint8Array.from(atob(m.b), (c) => c.charCodeAt(0));
      if (b.length !== m.n || crc32(b) !== parseInt(m.crc, 16)) throw Object.assign(new Error('Dữ liệu đọc về bị lỗi (CRC)'), { code: 'crc' });
      out.set(b, m.off);
    };
    put(first);
    const step = first.n;
    const offs = [];
    for (let o = step; step && o < first.size; o += step) offs.push(o);
    let next = 0, done = first.n;
    const worker = async () => {
      while (next < offs.length) {
        const off = offs[next++];
        const m = await this.stCall('get', { vid, seq, f, off });
        put(m);
        done += m.n;
        if (onProgress) onProgress(done, first.size);
      }
    };
    await Promise.all([worker(), worker(), worker()]);
    return out;
  }

  _onData(d) {
    const now = performance.now();
    this._lastRx = now;
    this._bytes += typeof d === 'string' ? d.length : d.byteLength;
    for (const m of this.decoder.push(d)) { this._cnt++; this._dispatch(m, now); }
    if (this.state === 'stalled') this._set('ready');
  }

  _onHello(m) {
    if (m.proto !== PROTO_VERSION) this.emit('warn', `Thiết bị dùng giao thức v${m.proto}, trang này hiểu v${PROTO_VERSION}.`);
    // Mã ghép nối chỉ được lưu riêng, không để lọt vào bản ghi / tệp xuất.
    const key = m.key;
    delete m.key;
    if (key && m.name) saveDevice({ name: m.name, key }, this.storage);
    const auth = m.auth !== false;
    // Chưa có quyền nhưng máy này đã ghép với thiết bị: gửi lại mã đã lưu (một lần).
    if (!auth && !this._triedSaved && m.name) {
      this._triedSaved = true;
      const saved = deviceByName(m.name, this.storage)?.key;
      if (saved) { this._key = saved; this._sendHi(); return; }
    }
    const first = !this.hello;
    this.hello = m; this.authed = auth;
    if (!first) { this.emit('auth', auth); return; }
    if (Array.isArray(m.metrics) && m.metrics.length) this.metrics = m.metrics;
    this.retrying = false; this._retry = 0;
    this._set('ready');
    this.emit('hello', m);
    this.send({ t: C.SUB, hz: this.hz, what: ['live', 'link', 'dtc'] });
    this._ping();
  }

  _dispatch(m, now) {
    switch (m.t) {
      case T.HELLO: this._onHello(m); break;
      case T.LIVE: {
        const values = {};
        const v = m.v || [];
        this.metrics.forEach((id, i) => {
          const ok = !!((m.ok >>> i) & 1);
          values[id] = { v: ok ? v[i] : null, ok, cand: ok && !!((m.cand >>> i) & 1) };
        });
        this.meter.frame(now, m, m.bin || JSON.stringify(m).length + 1);
        delete m.bin;
        this.emit('live', { ts: m.ts, n: m.n, values, raw: m, at: Date.now() });
        break;
      }
      case T.LINK: this.emit('link', m); break;
      case T.DTC: this.emit('dtc', m); break;
      case T.CFG: this.emit('cfg', m); break;
      case T.STAT: this.emit('stat', m); break;
      case T.ST: {
        const p = this._stPending?.get(m.rq);
        if (!p) break;
        this._stPending.delete(m.rq); clearTimeout(p.t);
        if (m.ok === false) p.rej(Object.assign(new Error('Thiết bị báo lỗi: ' + m.err), { code: m.err })); else p.res(m);
        break;
      }
      case T.PONG: {
        const t0 = this._pt?.[m.id];
        if (t0 != null) {
          delete this._pt[m.id];
          const r = now - t0;
          this._rtts.push(r); if (this._rtts.length > 20) this._rtts.shift();
          const sorted = this._rtts.slice().sort((a, b) => a - b);
          this.rtt = sorted[sorted.length >> 1]; this.rttMin = sorted[0];
          this.meter.pong(t0, now, m.dts);
          this.emit('rtt', this.rtt, r);
        }
        break;
      }
      case T.LOG: this.emit('log', m); break;
      case T.ERR:
        if (['busy', 'need_key', 'bad_key', 'unsupported'].includes(m.code)) this._stFail(m.code, m.msg || m.code);
        if (m.code === 'need_key' || m.code === 'bad_key') { this.authed = false; this.emit('needkey', m.code === 'bad_key'); }
        this.emit('err', m);
        break;
      default: break;     // loại lạ: bỏ qua để tương thích về sau
    }
    this.emit('message', m);
  }

  _onClose(why) {
    const wasReady = !!this.hello;
    this._stopTimers();
    const tr = this.transport;
    this.transport = null;
    this._set('closed', why);
    this.emit('closed', why);
    const opts = tr?.reopenOptions?.();
    if (opts && (wasReady || this.retrying)) this._scheduleRetry(tr.constructor, { ...this.lastOpts, ...opts, key: this._key });
  }

  // Đứt ngoài ý muốn (rút cáp rồi cắm lại, đi xa rồi quay lại): thử nối lại mà không cần bấm gì.
  _scheduleRetry(TransportClass, opts) {
    if (!this.retrying) { this.retrying = true; this._retry = 0; }
    const n = this._retry++;
    if (n >= RETRY_MS.length) { this.retrying = false; this.emit('retry', 0); return; }
    this.emit('retry', n + 1);
    this._retryTimer = setTimeout(async () => {
      try { await this._open(TransportClass, opts); }
      catch { if (this.retrying) this._scheduleRetry(TransportClass, opts); }
    }, RETRY_MS[n]);
  }
  _cancelRetry() { clearTimeout(this._retryTimer); this.retrying = false; this._retry = 0; }
}
