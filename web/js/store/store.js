// store.js - trạng thái dùng chung: giá trị mới nhất, lịch sử cho biểu đồ, nhật ký, bản ghi để xuất, cài đặt.
import { Emitter } from '../core/emitter.js';
import { DEFAULT_METRICS } from '../core/protocol.js';
import { setLimits } from '../core/metrics.js';
import { normalizeLayout } from '../core/layout.js';

const HIST_CAP = 6000;      // 10 phút ở 10 Hz
const LOG_CAP = 600;
const REC_CAP = 40000;

const DEFAULTS = { fahrenheit: false, hz: 10, wakeLock: true, theme: 'light', chart: ['rpm', 'tps', 'ect'], chartSpan: 60,
  layout: null, big: ['rpm', 'ect', 'batt', 'speed'], limits: {}, sound: true, vibrate: true, autoSave: true, backend: 'kline' };

class Ring {
  constructor(n) { this.t = new Float64Array(n); this.v = new Float32Array(n); this.n = n; this.head = 0; this.len = 0; }
  push(t, v) { this.t[this.head] = t; this.v[this.head] = v; this.head = (this.head + 1) % this.n; if (this.len < this.n) this.len++; }
  // Duyệt từ cũ đến mới.
  each(fn) { const s = (this.head - this.len + this.n) % this.n; for (let i = 0; i < this.len; i++) { const k = (s + i) % this.n; fn(this.t[k], this.v[k]); } }
  clear() { this.head = 0; this.len = 0; }
}

export class Store extends Emitter {
  constructor() {
    super();
    this.metrics = DEFAULT_METRICS;
    this.latest = {};      // id -> {v, ok, cand}
    this.lastTs = 0;
    this.link = null; this.dtc = null; this.hello = null;
    this.hist = {};
    this.logs = []; this.rec = [];
    this.recording = true;
    this.settings = { ...DEFAULTS, ...this._load() };
    this.settings.layout = normalizeLayout(this.settings.layout);
    setLimits(this.settings.limits);
    this._resetHist();
  }
  _load() { try { return JSON.parse(localStorage.getItem('moto.settings.v2') || '{}'); } catch { return {}; } }
  set(k, v) { this.settings[k] = v; if (k === 'limits') setLimits(v); try { localStorage.setItem('moto.settings.v2', JSON.stringify(this.settings)); } catch { } this.emit('settings', k, v); }

  _resetHist() { this.hist = {}; this.range = {}; this.metrics.forEach((id) => { this.hist[id] = new Ring(HIST_CAP); }); }

  attach(session) {
    session.on('hello', (h) => {
      this.hello = h; this.metrics = session.metrics; this._resetHist();
      this.latest = {}; this.link = null; this.dtc = null;
      this._record(h); this.emit('hello', h);
    });
    session.on('live', (f) => {
      this.latest = f.values; this.lastTs = f.ts;
      const t = f.ts / 1000;
      for (const id of this.metrics) { const x = f.values[id]; if (!x?.ok) continue; this.hist[id]?.push(t, x.v); const r = this.range[id]; if (!r) this.range[id] = [x.v, x.v]; else { r[0] = Math.min(r[0], x.v); r[1] = Math.max(r[1], x.v); } }
      this._record(f.raw); this.emit('live', f);
    });
    session.on('link', (m) => { this.link = m; this._record(m); this.emit('link', m); });
    session.on('dtc', (m) => { this.dtc = m; this._record(m); this.emit('dtc', m); });
    session.on('log', (m) => this.log(m.bad ? 'warn' : 'dev', m.msg));
    session.on('err', (m) => this.log('err', `[${m.code}] ${m.msg}`));
    session.on('warn', (w) => this.log('warn', w));
    session.on('state', (s, why) => this.log('app', 'Trạng thái: ' + s + (why ? ' (' + why + ')' : '')));
  }

  log(level, msg) {
    this.logs.push({ at: Date.now(), level, msg });
    if (this.logs.length > LOG_CAP) this.logs.splice(0, this.logs.length - LOG_CAP);
    this.emit('log');
  }
  _record(m) { if (!this.recording) return; this.rec.push(m); if (this.rec.length > REC_CAP) this.rec.splice(0, 5000); }
  clearRec() { this.rec = []; this.logs = []; this.emit('log'); }

  // ---- xuất ----
  exportJsonl() { return this.rec.map((m) => JSON.stringify(m)).join('\n') + '\n'; }
  exportCsv() {
    const ids = this.metrics;
    const rows = [['t_s', ...ids].join(',')];
    for (const m of this.rec) {
      if (m.t !== 'live' || !m.ok) continue;
      rows.push([(m.ts / 1000).toFixed(3), ...ids.map((_, i) => ((m.ok >>> i) & 1 ? m.v[i] : ''))].join(','));
    }
    return rows.join('\n') + '\n';
  }
}
