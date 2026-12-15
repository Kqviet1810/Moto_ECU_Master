// emitter.js - bộ phát sự kiện tối giản.
export class Emitter {
  constructor() { this._h = new Map(); }
  on(ev, fn) { (this._h.get(ev) || this._h.set(ev, new Set()).get(ev)).add(fn); return () => this.off(ev, fn); }
  off(ev, fn) { this._h.get(ev)?.delete(fn); }
  emit(ev, ...a) { this._h.get(ev)?.forEach((fn) => { try { fn(...a); } catch (e) { console.error(e); } }); }
}
