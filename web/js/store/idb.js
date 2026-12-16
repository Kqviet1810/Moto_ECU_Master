// idb.js - backend IndexedDB cho Recorder. Trình duyệt chặn IndexedDB thì dùng bộ nhớ tạm (mất khi đóng trang).
import { MemoryBackend } from './sessions.js';

const done = (req) => new Promise((res, rej) => { req.onsuccess = () => res(req.result); req.onerror = () => rej(req.error); });
const commit = (tx) => new Promise((res, rej) => { tx.oncomplete = () => res(); tx.onerror = () => rej(tx.error); tx.onabort = () => rej(tx.error); });
const range = (sid) => IDBKeyRange.bound([sid, 0], [sid, Number.MAX_SAFE_INTEGER]);

class IdbBackend {
  constructor(db) { this.db = db; }
  async putMeta(m) { const tx = this.db.transaction('meta', 'readwrite'); tx.objectStore('meta').put(m); await commit(tx); }
  async putChunk(c) { const tx = this.db.transaction('chunks', 'readwrite'); tx.objectStore('chunks').put(c); await commit(tx); }
  async list() { const all = await done(this.db.transaction('meta').objectStore('meta').getAll()); return all.sort((a, b) => b.start - a.start); }
  async rows(sid) { const all = await done(this.db.transaction('chunks').objectStore('chunks').getAll(range(sid))); return all.flatMap((c) => c.rows); }
  async remove(sid) {
    const tx = this.db.transaction(['meta', 'chunks'], 'readwrite');
    tx.objectStore('meta').delete(sid); tx.objectStore('chunks').delete(range(sid));
    await commit(tx);
  }
}

export async function openBackend() {
  try {
    const req = indexedDB.open('moto-sessions', 1);
    req.onupgradeneeded = () => {
      req.result.createObjectStore('meta', { keyPath: 'id' });
      req.result.createObjectStore('chunks', { keyPath: ['sid', 'seq'] });
    };
    const backend = new IdbBackend(await done(req));
    backend.persistent = true;
    return backend;
  } catch { return new MemoryBackend(); }
}
