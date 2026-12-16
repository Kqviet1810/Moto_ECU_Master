// vehicles.js - hồ sơ "xe của tôi", lưu trong trình duyệt.
import { Emitter } from '../core/emitter.js';

const KEY = 'moto.vehicles.v1';
const FIELDS = ['name', 'model', 'year', 'gen', 'ecu', 'odo', 'notes'];

export class Vehicles extends Emitter {
  constructor(storage = globalThis.localStorage) {
    super();
    this.storage = storage;
    try { this.data = JSON.parse(storage?.getItem(KEY) || 'null'); } catch { this.data = null; }
    if (!this.data || !Array.isArray(this.data.list)) this.data = { list: [], active: null };
  }
  _save() { try { this.storage?.setItem(KEY, JSON.stringify(this.data)); } catch { } this.emit('change'); }
  get list() { return this.data.list; }
  active() { return this.data.list.find((v) => v.id === this.data.active) || null; }
  save(v) {
    const clean = {}; for (const k of FIELDS) clean[k] = v[k] ?? '';
    let cur = this.data.list.find((x) => x.id === v.id);
    if (cur) Object.assign(cur, clean);
    else {
      cur = { id: 'v' + Date.now().toString(36) + Math.floor(Math.random() * 1e4).toString(36), ...clean };
      this.data.list.push(cur);
      if (!this.data.active) this.data.active = cur.id;
    }
    this._save();
    return cur;
  }
  setActive(id) { this.data.active = id; this._save(); }
  remove(id) {
    this.data.list = this.data.list.filter((v) => v.id !== id);
    if (this.data.active === id) this.data.active = this.data.list[0]?.id || null;
    this._save();
  }
}
