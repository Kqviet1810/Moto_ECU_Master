// vehicle.js - "Xe của tôi": danh sách hồ sơ xe và biểu mẫu chọn dòng xe, đời xe, mẫu ECU.
import { h, fill, badge } from './dom.js';
import { loadKb } from './kb.js';
import { genYears, gensOf, gensFor, genById, modelById, yearsOf } from '../core/library.js';

export function mountVehicles(root, ctx, args) {
  let alive = true, off = null;
  fill(root, h('div', { class: 'card empty' }, 'Đang tải...'));
  loadKb('vehicles').then((db) => {
    if (!alive) return;
    const [sub, genId] = args;
    if (sub === 'new') fill(root, form(db, ctx, null, genById(db, genId)));
    else if (sub) fill(root, form(db, ctx, ctx.vehicles.list.find((v) => v.id === sub) || null, null));
    else {
      const paint = () => fill(root, list(db, ctx));
      off = ctx.vehicles.on('change', paint);
      paint();
    }
  }).catch((e) => { if (alive) fill(root, h('div', { class: 'card empty' }, 'Không tải được thư viện: ' + e.message)); });
  return () => { alive = false; off?.(); };
}

function list(db, ctx) {
  const { vehicles } = ctx;
  const active = vehicles.active();
  const add = h('a', { class: 'btn primary', href: '#/ecu/xe/new' }, 'Thêm xe');
  if (!vehicles.list.length) {
    return h('div', { class: 'card empty' }, badge('gauge'), h('div', null, h('b', null, 'Chưa có xe nào')),
      h('div', { class: 'hint' }, 'Chọn dòng xe và đời xe để phiên đo, báo cáo và thư viện hiện đúng thông tin. Hồ sơ chỉ lưu trên máy này.'), add);
  }
  return h('div', { class: 'stack' }, vehicles.list.map((v) => {
    const m = modelById(db, v.model), g = genById(db, v.gen), on = v.id === active?.id;
    return h('div', { class: 'card car-card' + (on ? ' on' : '') },
      h('div', { class: 'row' }, badge('gauge', on ? 'good' : ''),
        h('div', { class: 'grow' }, h('b', null, v.name), h('div', { class: 'hint' }, [m?.name, v.year, g?.name].filter(Boolean).join(' · '))),
        on ? h('span', { class: 'tag good' }, 'Đang dùng') : h('button', { class: 'btn', onclick: () => vehicles.setActive(v.id) }, 'Dùng xe này')),
      v.ecu ? h('div', { class: 'hint' }, 'ECU: ' + v.ecu) : null,
      v.odo ? h('div', { class: 'hint' }, 'Số km: ' + v.odo) : null,
      v.notes ? h('div', { class: 'notes' }, v.notes) : null,
      h('div', { class: 'row wraprow' },
        g ? h('a', { class: 'btn grow', href: `#/ecu/lib/${g.model}/${g.id}` }, 'Xem trong thư viện') : null,
        h('a', { class: 'btn', href: '#/ecu/xe/' + v.id }, 'Sửa'),
        h('button', { class: 'btn danger', onclick: () => { if (confirm(`Xóa hồ sơ "${v.name}"?`)) vehicles.remove(v.id); } }, 'Xóa')));
  }), h('div', { class: 'row' }, add));
}

function form(db, ctx, existing, presetGen) {
  const v = existing ? { ...existing } : {
    name: '', model: presetGen?.model || db.models[0].id, year: '', gen: presetGen?.id || '', ecu: '', odo: '', notes: '',
  };
  const yearSel = h('select', { onchange: (e) => { v.year = +e.target.value || ''; v.gen = ''; v.ecu = ''; paintGen(); } });
  const genSel = h('select', { onchange: (e) => { v.gen = e.target.value; v.ecu = ''; paintEcu(); } });
  const ecuSel = h('select', { onchange: (e) => { v.ecu = e.target.value; } });
  const modelSel = h('select', { onchange: (e) => { v.model = e.target.value; v.year = ''; v.gen = ''; v.ecu = ''; paintYears(); paintGen(); } },
    db.models.map((m) => h('option', { value: m.id, selected: m.id === v.model }, `${m.maker} ${m.name}`)));
  const hint = h('div', { class: 'hint' });

  function paintYears() {
    fill(yearSel, h('option', { value: '' }, 'Chưa rõ'), yearsOf(db, v.model).map((y) => h('option', { value: y, selected: y === +v.year }, String(y))));
  }
  function paintGen() {
    const list = v.year ? gensFor(db, v.model, +v.year) : gensOf(db, v.model);
    if (!list.some((g) => g.id === v.gen)) v.gen = list.length === 1 ? list[0].id : '';
    fill(genSel, h('option', { value: '' }, 'Chưa rõ'), list.map((g) => h('option', { value: g.id, selected: g.id === v.gen }, `${genYears(g)} · ${g.name}`)));
    hint.textContent = v.year && list.length > 1 ? 'Năm này giao giữa hai thế hệ. Xem "Cách nhận biết" trong thư viện để chọn đúng.' : '';
    paintEcu();
  }
  function paintEcu() {
    const g = genById(db, v.gen);
    const items = g ? g.ecus : [];
    fill(ecuSel, h('option', { value: '' }, 'Chưa biết'), items.map((e) => h('option', { value: e.part, selected: e.part === v.ecu },
      `${e.part} (${e.years}${e.key === 'smart' ? ', Smart Key' : e.key === 'none' ? ', khóa cơ' : ''})`)));
    if (v.ecu && !items.some((e) => e.part === v.ecu)) v.ecu = '';
  }
  paintYears(); paintGen();

  const text = (key, label, attrs = {}) => h('div', { class: 'field' }, h('label', null, label),
    h('input', { type: 'text', value: v[key] || '', maxlength: '60', ...attrs, oninput: (e) => { v[key] = e.target.value; } }));
  const notes = h('textarea', { rows: '4', maxlength: '1000', 'aria-label': 'Ghi chú', oninput: (e) => { v.notes = e.target.value; } });
  notes.value = v.notes || '';

  return h('div', { class: 'card stack' },
    h('h3', { class: 'h' }, existing ? 'Sửa hồ sơ xe' : 'Thêm xe'),
    text('name', 'Tên gọi', { placeholder: 'Ví dụ: Vision của nhà' }),
    h('div', { class: 'two' }, h('div', { class: 'field' }, h('label', null, 'Dòng xe'), modelSel), h('div', { class: 'field' }, h('label', null, 'Năm sản xuất'), yearSel)),
    h('div', { class: 'field' }, h('label', null, 'Thế hệ'), genSel), hint,
    h('div', { class: 'field' }, h('label', null, 'Mã ECU (ghi trên nhãn hộp ECU)'), ecuSel),
    text('odo', 'Số km', { inputmode: 'numeric' }),
    h('div', { class: 'field' }, h('label', null, 'Ghi chú'), notes),
    h('div', { class: 'hint' }, 'Hồ sơ chỉ lưu trên máy này, không gửi đi đâu.'),
    h('div', { class: 'row' }, h('a', { class: 'btn', href: '#/ecu/xe' }, 'Hủy'),
      h('button', { class: 'btn primary grow', onclick: () => {
        if (!v.name.trim()) v.name = [modelById(db, v.model).name, v.year].filter(Boolean).join(' ');
        const saved = ctx.vehicles.save(v);
        if (!existing) ctx.vehicles.setActive(saved.id);
        ctx.toast('Đã lưu hồ sơ xe'); ctx.go('ecu/xe');
      } }, 'Lưu')));
}
