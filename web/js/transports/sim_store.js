// sim_store.js - "thẻ nhớ" ảo của thiết bị ảo: cùng giao thức lưu trữ như firmware (docs/11), dữ liệu là MÔ PHỎNG.
// Cách chia trang (3 xe / 5 phiên mỗi lần) và độ dài đoạn tệp (360 byte) giống firmware để giao diện được thử đúng như thật.
import { crc32 } from '../core/zip.js';

const enc = new TextEncoder();
const VEH_PAGE = 3, SES_PAGE = 5, CHUNK = 360;
const pad6 = (n) => String(n).padStart(6, '0');

function chatText(seq, n) {
  const lines = ['# MotoECU chat (mo phong)', '# t_ms dir hex'];
  let t = 120 + seq * 7;
  for (let i = 0; i < n; i++) {
    lines.push(`${t} TX FE 04 FF FF`); t += 38;
    lines.push(`${t} RX 02 04 00 FA`); t += 120;
    lines.push(`${t} TX 72 05 71 00 17`); t += 25;
    lines.push(`${t} RX 02 0A 71 00 ${(i * 11 % 256).toString(16).toUpperCase().padStart(2, '0')} 00 12 34 5A 0B`); t += 140;
  }
  return lines.join('\n') + '\n';
}
function samplesText(seq, secs) {
  const rows = ['t_ms,rpm,ect,iat,tps,map,o2,batt,speed,inj,ign,dtc'];
  for (let s = 0; s < secs; s++) {
    const r = 1700 + Math.round(900 * Math.sin((s + seq) / 5)), e = Math.min(92, 40 + s);
    rows.push(`${s * 1000},${r},${e},33,${(8 + 4 * Math.sin(s / 3)).toFixed(1)},36,0.45,13.8,${Math.max(0, Math.round(r / 90 - 12))},1.9,12,0`);
  }
  return rows.join('\n') + '\n';
}

export class SimStorage {
  constructor() {
    this.recSim = false;
    this.seq = 0;
    this.veh = [];      // { id, name, ecm, lab, ses: [seq...] }
    this.ses = new Map(); // seq -> { vid, result, dur, pin, red, sim, files: Map(name -> Uint8Array) }
    this._seed();
  }
  _addSession(vid, result, dur, opts = {}) {
    const seq = ++this.seq, ok = result === 'ended';
    const files = new Map();
    const meta = { fmt: 1, seq, vid, result, fail: ok ? 'none' : 'noresp', verdict: ok ? 'confident' : 'none', ecm: vid ? this.veh.find((v) => v.id === vid).ecm : '',
      layout: ok ? 'ab2023_t17' : '', frames: ok ? dur * 9 : 0, dur_ms: dur * 1000, sim: 1, fw: 'sim-0.4', decoder: 'dec-1', clock: 0 };
    files.set('meta.jsn', enc.encode(JSON.stringify(meta)));
    const red = !!opts.red;
    if (!red) {
      files.set('chat.hex', enc.encode(chatText(seq, ok ? 24 : 6)));
      if (ok) files.set('samples.csv', enc.encode(samplesText(seq, dur)));
      files.set('extra.jsn', enc.encode(JSON.stringify({ fmt: 1, hint_year: 2023, real_kline: 0 })));
    } else files.set('reduced', new Uint8Array(0));
    files.set('dtc.jsn', enc.encode(JSON.stringify({ fmt: 1, read: ok, cur: [], sto: [] })));
    this.ses.set(seq, { vid, result, dur, pin: !!opts.pin, red, sim: true, files });
    if (vid) this.veh.find((v) => v.id === vid).ses.push(seq);
    return seq;
  }
  _seed() {
    this.veh.push({ id: 'v0001', name: 'Air Blade của tôi', ecm: '39 10 4B 05 00', lab: 'AB125-2023', ses: [] });
    this.veh.push({ id: 'v0002', name: '', ecm: '39 11 4B 05 00', lab: 'Vision', ses: [] });
    this.veh.push({ id: 'v0003', name: 'Xe của bạn', ecm: '39 12 4B 05 00', lab: 'SH Mode', ses: [] });
    this.veh.push({ id: 'v0004', name: '', ecm: '39 13 4B 05 00', lab: '', ses: [] });
    for (let i = 0; i < 7; i++) this._addSession('v0001', 'ended', 60 + i * 13, { red: i < 2, pin: i === 3 });
    this._addSession('v0002', 'ended', 95);
    this._addSession('v0003', 'lost', 40);
    this._addSession('v0004', 'ended', 22);
    this._addSession('', 'failed', 6);
    this._files('v0001').set('vehicle.jsn', enc.encode(JSON.stringify({ fmt: 1, name: 'Air Blade của tôi', ecm: '39 10 4B 05 00', sessions: 7 })));
  }
  _files(vid) {
    this._vf = this._vf || new Map();
    if (!this._vf.has(vid)) {
      const v = this.veh.find((x) => x.id === vid);
      this._vf.set(vid, new Map([
        ['vehicle.jsn', enc.encode(JSON.stringify({ fmt: 1, name: v?.name || '', ecm: v?.ecm || '' }))],
        ['profile.jsn', enc.encode(JSON.stringify({ fmt: 1, seen: v?.ses.length || 0, layout: 'ab2023_t17', profile: 'honda_a' }))],
        ['changes.log', enc.encode('')],
      ]));
    }
    return this._vf.get(vid);
  }
  _unm() { return [...this.ses.entries()].filter(([, s]) => !s.vid).map(([q]) => q); }
  _rowsFor(vid) { return (vid ? this.veh.find((v) => v.id === vid)?.ses || [] : this._unm()).slice().sort((a, b) => b - a); }
  _totalBytes() { let n = 0; for (const s of this.ses.values()) for (const f of s.files.values()) n += f.length; return n; }

  // Trả thông điệp trả lời cho yêu cầu m (đã có op, rq).
  handle(m) {
    const fail = (err) => ({ t: 'st', op: m.op, rq: m.rq, ok: false, err });
    const okMsg = (extra = {}) => ({ t: 'st', op: m.op, rq: m.rq, ok: true, ...extra });
    const vid = m.vid || '';
    switch (m.op) {
      case 'info': {
        const total = 7580, used = Math.round(this._totalBytes() / 1048576) + 2310;
        return okMsg({ media: 'sd', total_mb: total, free_mb: total - used, veh: this.veh.length, ses: this.ses.size, unm: this._unm().length, rec: false,
          saved: this.ses.size, rec_sim: this.recSim, save_fail: false });
      }
      case 'veh': {
        const skip = +m.skip || 0, page = this.veh.slice(skip, skip + VEH_PAGE);
        return okMsg({ skip, more: skip + VEH_PAGE < this.veh.length, v: page.map((v) => ({ id: v.id, name: v.name, ecm: v.ecm, lab: v.lab, n: v.ses.length, last: Math.max(0, ...v.ses) })) });
      }
      case 'ses': {
        const all = this._rowsFor(vid), skip = +m.skip || 0;
        return okMsg({ vid, skip, more: skip + SES_PAGE < all.length, s: all.slice(skip, skip + SES_PAGE).map((q) => { const s = this.ses.get(q); return { q, r: s.result, d: s.dur, pin: s.pin ? 1 : 0, red: s.red ? 1 : 0, sim: s.sim ? 1 : 0 }; }) });
      }
      case 'files': {
        const s = this.ses.get(+m.seq);
        if (!s || s.vid !== vid) return fail('nofile');
        return okMsg({ f: [...s.files.entries()].filter(([n]) => n !== 'reduced' && n !== 'pin').map(([n, d]) => ({ n, s: d.length })) });
      }
      case 'get': {
        const seq = +m.seq || 0;
        const files = seq > 0 ? (this.ses.get(seq)?.vid === vid ? this.ses.get(seq).files : null) : (vid ? this._files(vid) : null);
        const data = files?.get(m.f);
        if (!data) return fail('nofile');
        const off = +m.off || 0, chunk = data.slice(off, off + CHUNK);
        let bin = ''; for (const b of chunk) bin += String.fromCharCode(b);
        return okMsg({ f: m.f, off, n: chunk.length, size: data.length, eof: off + chunk.length >= data.length, crc: crc32(chunk).toString(16).toUpperCase().padStart(8, '0'), b: btoa(bin) });
      }
      case 'pin': { const s = this.ses.get(+m.seq); if (!s || s.vid !== vid) return fail('io'); s.pin = m.on !== false; return okMsg(); }
      case 'del': {
        const s = this.ses.get(+m.seq);
        if (!s || s.vid !== vid) return fail('io');
        this.ses.delete(+m.seq);
        const v = this.veh.find((x) => x.id === vid);
        if (v) v.ses = v.ses.filter((q) => q !== +m.seq);
        return okMsg();
      }
      case 'delveh': {
        const v = this.veh.find((x) => x.id === vid);
        if (!v) return fail('io');
        for (const q of v.ses) this.ses.delete(q);
        this.veh = this.veh.filter((x) => x !== v);
        return okMsg();
      }
      case 'ren': { const v = this.veh.find((x) => x.id === vid); if (!v) return fail('io'); v.name = String(m.name || '').slice(0, 27); return okMsg(); }
      case 'fmt':
        if (m.confirm !== 'FORMAT') return fail('confirm');
        this.veh = []; this.ses.clear(); this._vf = null;
        return okMsg();
      case 'sim': this.recSim = !!m.on; return okMsg();
      default: return fail('unknown');
    }
  }
}
