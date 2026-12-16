// sheet.js - tấm trượt từ dưới lên, dùng cho giải thích chỉ số và các lựa chọn nhỏ.
import { h } from './dom.js';

let open = null;
export function closeSheet() {
  if (!open) return;
  document.removeEventListener('keydown', open.key);
  const done = open.onClose;
  open.el.remove(); open.back?.focus?.(); open = null;
  done?.();
}
// Việc cần làm khi tấm đang mở bị đóng (ví dụ tắt camera).
export function onSheetClose(fn) { if (open) open.onClose = fn; }
export function openSheet(title, ...body) {
  closeSheet();
  const back = document.activeElement;
  const x = h('button', { class: 'icon-btn', type: 'button', 'aria-label': 'Đóng', onclick: closeSheet }, '✕');
  const el = h('div', { class: 'sheet-back', onclick: (e) => { if (e.target === el) closeSheet(); } },
    h('div', { class: 'sheet', role: 'dialog', 'aria-modal': 'true', 'aria-label': title },
      h('div', { class: 'sheet-head' }, h('h2', { class: 'h grow' }, title), x), ...body));
  const key = (e) => { if (e.key === 'Escape') closeSheet(); };
  document.addEventListener('keydown', key);
  document.body.append(el); x.focus();
  open = { el, key, back };
}
