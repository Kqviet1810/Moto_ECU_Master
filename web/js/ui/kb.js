// kb.js - tải các tệp kiến thức (knowledge/*.json) một lần rồi giữ lại.
const cache = {};
export function loadKb(name) {
  return cache[name] || (cache[name] = fetch(`knowledge/${name}.json`, { cache: 'no-cache' })
    .then((r) => { if (!r.ok) throw new Error('HTTP ' + r.status); return r.json(); })
    .catch((e) => { delete cache[name]; throw e; }));
}
