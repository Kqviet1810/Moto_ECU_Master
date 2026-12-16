// library.js - tra cứu trong thư viện đời xe / ECU (knowledge/vehicles.json). Không đụng tới DOM.
export const CONF = {
  official: { label: 'Chính hãng', tone: 'good' },
  tested: { label: 'Đã thử trên xe', tone: 'good' },
  thirdparty: { label: 'Bên thứ ba', tone: 'hot' },
  community: { label: 'Cộng đồng', tone: '' },
  unclear: { label: 'Chưa rõ', tone: 'warn' },
};
export const PROTOCOL = {
  tested: { label: 'Đã đọc thử trên xe thật', tone: 'good' },
  hypothesis: { label: 'Giả thuyết, chưa thử', tone: 'warn' },
  unknown: { label: 'Chưa có dữ liệu', tone: '' },
};

export const genYears = (g) => `${g.from}–${g.to ?? 'nay'}`;
export const gensOf = (db, model) => db.generations.filter((g) => g.model === model);
export const genById = (db, id) => db.generations.find((g) => g.id === id) || null;
export const modelById = (db, id) => db.models.find((m) => m.id === id) || null;
export const gensFor = (db, model, year) => gensOf(db, model).filter((g) => year >= g.from && year <= (g.to ?? 9999));
export function yearsOf(db, model, now = new Date().getFullYear()) {
  const gs = gensOf(db, model);
  if (!gs.length) return [];
  const lo = Math.min(...gs.map((g) => g.from)), hi = Math.max(now, ...gs.map((g) => g.to ?? now));
  return Array.from({ length: hi - lo + 1 }, (_, i) => hi - i);
}
export function normEcm(s) {
  const x = String(s || '').replace(/[^0-9a-f]/gi, '').toUpperCase();
  return x.length === 10 ? x : '';
}
export function findByEcm(db, ecm) {
  const key = normEcm(ecm);
  if (!key) return null;
  for (const g of db.generations) for (const e of g.ecus) if (normEcm(e.ecmId) === key) return { gen: g, ecu: e };
  return null;
}
