// alarm.js - quyết định LÚC NÀO cần báo (không phát tiếng ở đây, để kiểm thử được).
// Vượt ngưỡng phải giữ đủ lâu mới báo; mức nguy hiểm được nhắc lại; về bình thường đủ lâu thì xóa.
const RANK = { ok: 0, none: 0, warn: 1, bad: 2 };

export class AlarmMonitor {
  constructor({ hold = 800, rearm = 3000, repeat = 4000 } = {}) {
    this.hold = hold; this.rearm = rearm; this.repeat = repeat;
    this.reset();
  }
  reset() { this.s = {}; this.lastBeep = -Infinity; }

  // levels: { id: 'ok'|'warn'|'bad'|'none' }. Trả về { level, ids } khi cần phát báo, ngược lại null.
  update(levels, now) {
    const fresh = [];
    for (const [id, lv] of Object.entries(levels)) {
      const r = RANK[lv] || 0;
      const x = this.s[id] || (this.s[id] = { since: null, seen: 0, okSince: null, pending: 0 });
      if (r === 0) {
        x.since = null; x.pending = 0;
        if (x.seen) { if (x.okSince == null) x.okSince = now; else if (now - x.okSince >= this.rearm) { x.seen = 0; x.okSince = null; } }
        continue;
      }
      x.okSince = null;
      if (r <= x.seen) continue;
      if (x.since == null || r > x.pending) { x.since = x.since ?? now; x.pending = r; }
      if (now - x.since >= this.hold) { x.seen = r; x.since = null; x.pending = 0; fresh.push(id); }
    }
    const active = Object.entries(this.s).filter(([id, x]) => x.seen && RANK[levels[id]] > 0);
    const badIds = active.filter(([id, x]) => x.seen === 2 && levels[id] === 'bad').map(([id]) => id);
    if (fresh.length) {
      this.lastBeep = now;
      return { level: fresh.some((id) => this.s[id].seen === 2) ? 'bad' : 'warn', ids: fresh };
    }
    if (badIds.length && now - this.lastBeep >= this.repeat) { this.lastBeep = now; return { level: 'bad', ids: badIds }; }
    return null;
  }
}
