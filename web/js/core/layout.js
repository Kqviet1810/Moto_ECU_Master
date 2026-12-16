// layout.js - bố cục trang Số liệu do người dùng chỉnh: đồng hồ lớn hiện gì, ô nào hiện, thứ tự, ô nào to.
export const TILE_IDS = ['ect', 'batt', 'tps', 'map', 'iat', 'o2', 'inj', 'ign', 'speed', 'rpm'];
export const GAUGE_IDS = ['rpm', 'speed', 'ect', 'tps', 'batt', 'map'];
export const DEFAULT_LAYOUT = Object.freeze({ gauge: 'rpm', order: TILE_IDS, hidden: ['speed'], wide: [] });

const known = (a) => [...new Set(Array.isArray(a) ? a : [])].filter((id) => TILE_IDS.includes(id));

export function normalizeLayout(l) {
  const order = known(l?.order);
  for (const id of TILE_IDS) if (!order.includes(id)) order.push(id);
  return {
    gauge: GAUGE_IDS.includes(l?.gauge) ? l.gauge : 'rpm',
    order,
    hidden: l?.hidden ? known(l.hidden) : [...DEFAULT_LAYOUT.hidden],
    wide: known(l?.wide),
  };
}
// Các ô đang hiện: theo thứ tự, bỏ ô bị ẩn và chỉ số đang nằm trên đồng hồ lớn.
export function visibleTiles(l) { return l.order.filter((id) => id !== l.gauge && !l.hidden.includes(id)); }
// Đưa ô `id` tới chỗ của ô `target`.
export function moveTile(l, id, target) {
  const order = [...l.order], from = order.indexOf(id), to = order.indexOf(target);
  if (from < 0 || to < 0 || from === to) return l;
  order.splice(from, 1); order.splice(to, 0, id);
  return { ...l, order };
}
export function toggle(list, id) { return list.includes(id) ? list.filter((x) => x !== id) : [...list, id]; }
