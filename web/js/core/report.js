// report.js - dựng nội dung báo cáo chẩn đoán (dữ liệu thuần); phần vẽ ra màn hình/ảnh nằm ở ui/report.js.
import { isSimData } from './protocol.js';
import { metricInfo, fmt, unitOf, level } from './metrics.js';
import { genYears } from './library.js';

const two = (n) => String(n).padStart(2, '0');
export function fmtDateTime(ms) {
  const d = new Date(ms);
  return `${two(d.getDate())}/${two(d.getMonth() + 1)}/${d.getFullYear()} ${two(d.getHours())}:${two(d.getMinutes())}`;
}

export function buildReport({ now = Date.now(), vehicle = null, model = null, gen = null, hello = null, link = null, dtc = null,
  latest = {}, range = {}, metrics = [], kb = { codes: {} }, note = '', fahrenheit = false } = {}) {
  const F = fahrenheit, sections = [];
  const val = (id, v) => `${fmt(id, v, F)} ${unitOf(id, F)}`.trim();

  const veh = [];
  if (vehicle) {
    veh.push(['Tên xe', vehicle.name || '-']);
    veh.push(['Dòng xe', model ? `${model.maker} ${model.name}` : '-']);
    veh.push(['Đời', vehicle.year ? String(vehicle.year) : '-']);
    if (gen) veh.push(['Thế hệ', `${gen.name} (${genYears(gen)})`]);
    if (vehicle.ecu) veh.push(['Mã ECU', vehicle.ecu]);
    if (vehicle.odo) veh.push(['Số km', String(vehicle.odo)]);
    if (vehicle.notes) veh.push(['Ghi chú xe', vehicle.notes]);
  } else veh.push(['Xe', 'Chưa chọn hồ sơ xe']);
  sections.push({ title: 'Xe', rows: veh });

  const connected = link?.state === 'connected';
  sections.push({ title: 'ECU', rows: [
    ['Trạng thái', connected ? 'Đã nối' : 'Chưa nối'],
    ['Mã ECM', link?.ecm || '-'],
    ['Thiết bị đọc', hello ? `${hello.dev} ${hello.fw}` : '-'],
  ] });

  const codeRows = (arr) => arr.map((c) => [c, kb.codes?.[c]?.name || 'Chưa có mô tả']);
  if (!dtc?.read) sections.push({ title: 'Mã lỗi', rows: [['Kết quả', 'Chưa đọc được mã lỗi']] });
  else {
    sections.push({ title: 'Mã lỗi đang có', rows: dtc.cur.length ? codeRows(dtc.cur) : [['Kết quả', 'Không có']] });
    sections.push({ title: 'Mã lỗi đã lưu', rows: dtc.sto.length ? codeRows(dtc.sto) : [['Kết quả', 'Không có']] });
  }

  const readings = [];
  for (const id of metrics) {
    if (id === 'dtc') continue;
    const x = latest[id], mm = range[id];
    if (!x?.ok && !mm) continue;
    const lv = x?.ok ? level(id, x.v) : 'ok';
    let text = x?.ok ? val(id, x.v) : '--';
    if (mm) text += ` (thấp ${fmt(id, mm[0], F)}, cao ${fmt(id, mm[1], F)})`;
    if (x?.ok && x.cand) text += ' [chưa kiểm chứng]';
    if (lv === 'warn') text += ' [cần chú ý]';
    if (lv === 'bad') text += ' [nguy hiểm]';
    readings.push([metricInfo(id).name, text]);
  }
  sections.push({ title: 'Số liệu', rows: readings.length ? readings : [['Kết quả', 'Không có số liệu']] });
  if (note.trim()) sections.push({ title: 'Mô tả của chủ xe', rows: [['', note.trim()]] });

  return {
    title: 'Báo cáo chẩn đoán xe máy',
    date: fmtDateTime(now),
    simulated: isSimData(hello, link),
    sections,
    footer: 'Tạo bằng Moto ECU Master. Thiết bị chỉ đọc dữ liệu, không ghi hay xóa gì trong ECU.',
  };
}
