// library.js - thư viện đời xe và ECU (mục "Thư viện" trong trang ECU). Dữ liệu ở knowledge/vehicles.json.
import { h, fill, badge } from './dom.js';
import { loadKb } from './kb.js';
import { CONF, PROTOCOL, genYears, gensOf, gensFor, genById, modelById, yearsOf } from '../core/library.js';

const ext = (url, text, cls) => h('a', { href: url, target: '_blank', rel: 'noopener noreferrer', class: cls }, text);
const tag = (x) => h('span', { class: 'tag ' + (x?.tone || '') }, x?.label || '-');
const confTag = (c) => tag(CONF[c] || CONF.unclear);

export const genCard = (db, g) => h('a', { class: 'card gen', href: `#/ecu/lib/${g.model}/${g.id}` },
  h('div', { class: 'row' }, h('span', { class: 'years' }, genYears(g)), h('span', { class: 'grow' }), tag(PROTOCOL[g.protocol.status])),
  h('b', null, `${modelById(db, g.model).name}: ${g.name}`),
  h('div', { class: 'hint' }, g.summary),
  h('div', { class: 'hint' }, `${g.ecus.length} mã ECU`));

export function mountLibrary(root, ctx, args) {
  let alive = true;
  fill(root, h('div', { class: 'card empty' }, 'Đang tải thư viện...'));
  loadKb('vehicles').then((db) => {
    if (!alive) return;
    const [model, genId] = args;
    const gen = genId ? genById(db, genId) : null;
    if (gen) fill(root, genView(db, gen, ctx));
    else if (model && modelById(db, model)) fill(root, modelView(db, modelById(db, model)));
    else fill(root, indexView(db, ctx));
  }).catch((e) => { if (alive) fill(root, h('div', { class: 'card empty' }, 'Không tải được thư viện: ' + e.message)); });
  return () => { alive = false; };
}

function indexView(db, ctx) {
  const car = ctx.vehicles.active();
  let model = car?.model || db.models[0].id, year = +car?.year || 0;
  const found = h('div', { class: 'stack' });
  const yearSel = h('select', { 'aria-label': 'Đời xe', onchange: (e) => { year = +e.target.value; paint(); } });
  const modelSel = h('select', { 'aria-label': 'Dòng xe', onchange: (e) => { model = e.target.value; year = 0; paintYears(); paint(); } },
    db.models.map((m) => h('option', { value: m.id, selected: m.id === model }, `${m.maker} ${m.name}`)));
  function paintYears() {
    fill(yearSel, h('option', { value: '0' }, 'Chọn năm'), yearsOf(db, model).map((y) => h('option', { value: y, selected: y === year }, String(y))));
  }
  function paint() {
    if (!year) { fill(found); return; }
    const list = gensFor(db, model, year);
    fill(found, list.length > 1 ? h('div', { class: 'hint' }, `Năm ${year} giao giữa hai thế hệ. Xem mục "Cách nhận biết" để biết xe của bạn thuộc loại nào.`) : null,
      list.length ? list.map((g) => genCard(db, g)) : h('div', { class: 'card empty' }, 'Thư viện chưa có đời này.'));
  }
  paintYears(); paint();

  return h('div', { class: 'stack' },
    h('div', { class: 'two' }, db.models.map((m) => h('a', { class: 'card model', href: '#/ecu/lib/' + m.id }, badge('gauge'),
      h('div', { class: 'grow' }, h('b', null, `${m.maker} ${m.name}`), h('div', { class: 'hint' }, `${gensOf(db, m.id).length} thế hệ · ${m.note}`)), h('span', { class: 'dim' }, '›')))),
    h('div', { class: 'card stack' }, h('h3', { class: 'h' }, 'Tìm theo đời xe'),
      h('div', { class: 'two' }, h('div', { class: 'field' }, h('label', null, 'Dòng xe'), modelSel), h('div', { class: 'field' }, h('label', null, 'Năm'), yearSel)), found),
    h('div', { class: 'card' }, h('h3', { class: 'h' }, 'Hướng dẫn chung'), db.guides.map((g) => h('details', { class: 'fold' },
      h('summary', null, g.title),
      g.rows ? h('dl', { class: 'kv' }, g.rows.flatMap(([a, b]) => [h('dt', null, a), h('dd', null, b)])) : null,
      g.steps ? h('ol', { class: 'steps' }, g.steps.map((s) => h('li', null, s))) : null,
      g.warn ? h('div', { class: 'conn-why' }, g.warn) : null,
      sourceLinks(db, g.src)))),
    h('div', { class: 'card' }, h('h3', { class: 'h' }, 'Mức tin cậy'),
      [['official', 'Lấy từ tài liệu của Honda.'], ['tested', 'Có người đã đọc thử trên xe thật.'], ['thirdparty', 'Từ cửa hàng phụ tùng hoặc công cụ bên thứ ba, có thể có lỗi đánh máy.'], ['unclear', 'Các nguồn mâu thuẫn hoặc ghi thiếu.']]
        .map(([k, t]) => h('div', { class: 'legend-row' }, confTag(k), h('span', { class: 'hint' }, t)))),
    h('div', { class: 'hint' }, `Cập nhật ${db.updated}. Mục nào không tra được thì để trống, không điền đoán.`));
}

function sourceLinks(db, ids) {
  if (!ids?.length) return h('div', { class: 'srcs' }, h('span', { class: 'dim small' }, 'Chưa gắn nguồn chính.'));
  return h('div', { class: 'srcs' }, h('span', { class: 'dim small' }, 'Nguồn:'), ids.map((id) => {
    const s = db.sources[id];
    return s ? ext(s.url, s.title, 'src') : h('span', { class: 'small' }, id);
  }));
}

function modelView(db, m) {
  return h('div', { class: 'stack' },
    h('div', { class: 'row' }, h('a', { class: 'btn', href: '#/ecu/lib' }, '‹ Thư viện'), h('div', { class: 'grow' }, h('b', null, `${m.maker} ${m.name}`), h('div', { class: 'hint' }, m.note))),
    h('div', { class: 'gens' }, gensOf(db, m.id).map((g) => genCard(db, g))));
}

function genView(db, g, ctx) {
  const m = modelById(db, g.model);
  // đánh số nguồn để các bảng chỉ cần ghi [1], [2]
  const order = [];
  const refs = (ids) => h('span', { class: 'refs' }, (ids || []).map((id) => {
    let n = order.indexOf(id);
    if (n < 0) { n = order.length; order.push(id); }
    const s = db.sources[id];
    return s ? ext(s.url, `[${n + 1}]`, 'ref') : null;
  }));
  const kv = (rows) => h('dl', { class: 'kv' }, rows.flatMap(([a, b]) => [h('dt', null, a), h('dd', null, b)]));
  const section = (title, ...kids) => h('div', { class: 'card' }, h('h3', { class: 'h' }, title), ...kids);

  const milestones = section('Mốc thời gian', h('ul', { class: 'miles' }, g.milestones.map((x) =>
    h('li', null, h('b', null, x.date), h('span', null, x.text, ' ', x.src.length ? refs(x.src) : h('span', { class: 'dim small' }, '(chưa gắn nguồn)'))))));

  const engines = g.engines.map((e) => section('Động cơ ' + e.name, kv(e.specs), h('div', { class: 'srcline' }, e.src.length ? ['Nguồn ', refs(e.src)] : 'Số liệu từ nguồn phụ, chưa gắn đường dẫn.')));

  const ecus = section(`Mẫu ECU (${g.ecus.length})`, h('div', { class: 'ecus' }, g.ecus.map((e) => h('div', { class: 'ecu' },
    h('div', { class: 'row' }, h('b', { class: 'mono grow' }, e.part), confTag(e.conf)),
    kv([
      ['ECM ID', e.ecmId ? h('span', { class: 'mono' }, e.ecmId) : 'Chưa rõ'],
      ['Năm ghi trong nguồn', e.years],
      ['Bản', e.engine + (e.key === 'smart' ? ', có Smart Key' : e.key === 'none' ? ', khóa cơ' : '')],
      ...(e.maker ? [['Hãng sản xuất ECU', e.maker]] : []),
      ...(e.also ? [['Mã phụ tùng khác', e.also.join(', ')]] : []),
    ]),
    e.note ? h('div', { class: 'hint' }, e.note) : null,
    h('div', { class: 'srcline' }, 'Nguồn ', refs(e.src))))));

  const service = g.service.length ? section('Bảo dưỡng và thông số kiểm tra', h('dl', { class: 'kv' }, g.service.flatMap(([a, b, src]) => [h('dt', null, a), h('dd', null, b, ' ', refs(src))]))) : null;

  const p = g.protocol;
  const protocol = section('Dữ liệu đọc qua K-line', h('div', { class: 'row' }, tag(PROTOCOL[p.status])), h('p', null, p.text),
    (p.layouts || []).map((id) => {
      const l = db.layouts[id];
      return h('details', { class: 'fold', open: l.status === 'tested' }, h('summary', null, l.name),
        h('table', { class: 'sum bytes' }, h('tr', null, ['Byte', 'Tín hiệu', 'Cách đổi', ''].map((x) => h('th', null, x))),
          l.rows.map(([b, name, f, c]) => h('tr', null, h('td', { class: 'mono' }, b), h('td', null, name), h('td', null, f),
            h('td', null, h('span', { class: 'tag ' + (c === 'confirmed' ? 'good' : 'warn') }, c === 'confirmed' ? 'Đã xác nhận' : 'Ứng viên'))))),
        h('div', { class: 'srcline' }, 'Nguồn ', refs(l.src)));
    }),
    p.src ? h('div', { class: 'srcline' }, 'Nguồn ', refs(p.src)) : null);

  const view = h('div', { class: 'stack' },
    h('div', { class: 'row' }, h('a', { class: 'btn', href: '#/ecu/lib/' + g.model }, '‹ ' + m.name), h('span', { class: 'grow' }),
      h('button', { class: 'btn primary', onclick: () => ctx.go('ecu/xe/new/' + g.id) }, 'Đây là xe của tôi')),
    h('div', { class: 'card' }, h('span', { class: 'years' }, genYears(g)), h('h2', { class: 'title' }, `${m.maker} ${m.name}: ${g.name}`), h('p', null, g.summary),
      g.identify.length ? h('div', null, h('b', { class: 'small' }, 'Cách nhận biết'), h('ul', { class: 'bul' }, g.identify.map((x) => h('li', null, x)))) : null),
    h('div', { class: 'two' }, h('div', { class: 'stack' }, milestones, engines, service), h('div', { class: 'stack' }, ecus)),
    protocol,
    g.gaps.length ? section('Còn thiếu', h('ul', { class: 'bul' }, g.gaps.map((x) => h('li', null, x)))) : null);

  view.append(h('div', { class: 'card' }, h('h3', { class: 'h' }, 'Nguồn đã dùng'), h('ol', { class: 'steps' }, order.map((id) => {
    const s = db.sources[id];
    return h('li', null, ext(s.url, s.title), ' ', confTag(s.kind));
  }))));
  return view;
}
