// sessions.js - tự lưu từng phiên đo để mở lại sau khi tải lại trang.
// Recorder gom khung số liệu và ghi theo đợt vào một "backend": IndexedDB trong trình duyệt, bộ nhớ khi kiểm thử.
import { Emitter } from '../core/emitter.js';

export class MemoryBackend {
  constructor() { this.meta = new Map(); this.chunks = new Map(); }
  async putMeta(m) { this.meta.set(m.id, structuredClone(m)); }
  async putChunk(c) { this.chunks.set(c.sid + ':' + String(c.seq).padStart(6, '0'), structuredClone(c)); }
  async list() { return [...this.meta.values()].sort((a, b) => b.start - a.start); }
  async rows(sid) { return [...this.chunks.keys()].filter((k) => k.startsWith(sid + ':')).sort().flatMap((k) => this.chunks.get(k).rows); }
  async remove(sid) { this.meta.delete(sid); for (const k of [...this.chunks.keys()]) if (k.startsWith(sid + ':')) this.chunks.delete(k); }
}

const MIN_ROWS = 10;     // phiên ngắn hơn (khoảng 1 giây) coi như không có gì để lưu

export class Recorder extends Emitter {
  constructor(backend, { flushMs = 5000, maxSessions = 50, now = () => Date.now() } = {}) {
    super();
    this.backend = backend; this.flushMs = flushMs; this.max = maxSessions; this.now = now;
    this.cur = null; this.enabled = true; this._queue = Promise.resolve();
  }
  // Ghi lần lượt để các đợt không chen nhau.
  _do(fn) { this._queue = this._queue.then(fn).catch((e) => this.emit('error', e)); return this._queue; }
  idle() { return this._queue; }

  attach(session, { vehicle = () => null } = {}) {
    this.session = session;
    let hello = null, dtc = null, linkSim = false, ecm = '';
    session.on('hello', (h) => { this.end(); hello = h; dtc = null; ecm = ''; });
    session.on('dtc', (m) => { dtc = { cur: [...(m.cur || [])], sto: [...(m.sto || [])], read: !!m.read }; if (this.cur && m.read) this.cur.meta.dtc = dtc; });
    session.on('link', (m) => {
      linkSim = !!m.sim;
      if (m.state === 'connected' && m.ecm) { ecm = m.ecm; if (this.cur) this.cur.meta.ecm = ecm; }
      if (m.state === 'idle' || m.state === 'failed') { this.end(); dtc = null; ecm = ''; }
    });
    session.on('state', (s) => { if (s === 'closed' || s === 'idle') this.end(); });
    session.on('live', (f) => {
      if (!this.enabled || session.transportId === 'replay') return;
      if (!f.raw.ok) return;
      if (!this.cur) this._start({ hello, sim: !!hello?.sim || linkSim, metrics: [...session.metrics], vehicle: vehicle(), dtc, ecm });
      this._push(f);
    });
  }
  _start({ hello, sim, metrics, vehicle, dtc, ecm }) {
    const start = this.now();
    this.cur = {
      buf: [], seq: 0, lastFlush: start,
      meta: {
        id: 's' + start.toString(36) + Math.floor(Math.random() * 1e6).toString(36), start, end: start, count: 0, sim,
        dev: hello?.dev || '', fw: hello?.fw || '', ecm: ecm || '', metrics, dtc: dtc?.read ? dtc : null,
        vehicle: vehicle ? { id: vehicle.id, name: vehicle.name, model: vehicle.model, year: vehicle.year } : null,
        stats: {},
      },
    };
  }
  _push(f) {
    const c = this.cur, m = c.meta, raw = f.raw;
    c.buf.push([raw.ts, raw.ok, raw.cand || 0, ...raw.v]);
    m.count++; m.end = this.now();
    m.metrics.forEach((id, i) => {
      if (!((raw.ok >>> i) & 1)) return;
      const v = raw.v[i], s = m.stats[id];
      if (!s) m.stats[id] = { lo: v, hi: v, sum: v, n: 1 };
      else { s.lo = Math.min(s.lo, v); s.hi = Math.max(s.hi, v); s.sum += v; s.n++; }
    });
    if (m.end - c.lastFlush >= this.flushMs) this.flush();
  }
  flush() {
    const c = this.cur;
    if (!c || !c.buf.length || c.meta.count < MIN_ROWS) return this._queue;
    const chunk = { sid: c.meta.id, seq: c.seq++, rows: c.buf };
    c.buf = []; c.lastFlush = this.now();
    const meta = structuredClone(c.meta), first = chunk.seq === 0;
    return this._do(async () => {
      await this.backend.putChunk(chunk); await this.backend.putMeta(meta);
      if (first) await this._trim();
      this.emit('change');
    });
  }
  end() {
    if (!this.cur) return this._queue;
    const p = this.flush();
    this.cur = null;
    return p;
  }
  async _trim() { const all = await this.backend.list(); for (const m of all.slice(this.max)) await this.backend.remove(m.id); }

  async list() { await this.idle(); return this.backend.list(); }
  async rows(id) { await this.idle(); return this.backend.rows(id); }
  async remove(id) { if (this.cur?.meta.id === id) this.cur = null; await this.idle(); await this.backend.remove(id); this.emit('change'); }
}

// ---- chuyển một phiên đã lưu thành tệp ----
export function sessionToJsonl(meta, rows) {
  const out = [{ t: 'hello', proto: 1, dev: meta.dev || 'MotoECU', fw: meta.fw || '-', codec: 'jsonl', sim: meta.sim, metrics: meta.metrics },
    { t: 'link', state: 'connected', stage: 'done', sim: meta.sim, ecm: meta.ecm || '' }];
  if (meta.dtc) out.push({ t: 'dtc', ...meta.dtc });
  rows.forEach((r, n) => out.push({ t: 'live', ts: r[0], n, ok: r[1], cand: r[2], v: r.slice(3) }));
  return out.map((m) => JSON.stringify(m)).join('\n') + '\n';
}
export function sessionToCsv(meta, rows) {
  const lines = [['t_s', ...meta.metrics].join(',')];
  for (const r of rows) lines.push([(r[0] / 1000).toFixed(3), ...meta.metrics.map((_, i) => ((r[1] >>> i) & 1 ? r[3 + i] : ''))].join(','));
  return lines.join('\n') + '\n';
}
// Chuỗi điểm [giây từ đầu phiên, giá trị] của một chỉ số.
export function series(meta, rows, id) {
  const i = meta.metrics.indexOf(id), out = [];
  if (i < 0 || !rows.length) return out;
  const t0 = rows[0][0];
  for (const r of rows) if ((r[1] >>> i) & 1) out.push([(r[0] - t0) / 1000, r[3 + i]]);
  return out;
}
