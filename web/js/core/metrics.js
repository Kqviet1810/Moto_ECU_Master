// metrics.js - mô tả từng chỉ số: tên, đơn vị, thang đo, ngưỡng cảnh báo. Thêm chỉ số mới = thêm một dòng ở đây.
// Ngưỡng ECT khớp firmware (alarm ECT 105/115).
export const METRICS = {
  rpm:   { name: 'Vòng tua',          short: 'RPM',   unit: 'vòng/phút', min: 0,   max: 10000, dec: 0, redFrom: 8500 },
  ect:   { name: 'Nhiệt độ động cơ',  short: 'ECT',   unit: '°C',        min: 0,   max: 150,   dec: 0, warnFrom: 105, badFrom: 115, temp: true },
  iat:   { name: 'Nhiệt độ khí nạp',  short: 'IAT',   unit: '°C',        min: -20, max: 100,   dec: 0, temp: true },
  tps:   { name: 'Bướm ga',           short: 'TPS',   unit: '%',         min: 0,   max: 100,   dec: 0 },
  map:   { name: 'Áp suất đường nạp', short: 'MAP',   unit: 'kPa',       min: 0,   max: 110,   dec: 0 },
  o2:    { name: 'Cảm biến oxy',      short: 'O2',    unit: 'V',         min: 0,   max: 1.2,   dec: 2 },
  batt:  { name: 'Điện áp ắc-quy',    short: 'ACQ',   unit: 'V',         min: 9,   max: 16,    dec: 1, warnBelow: 12.0, badBelow: 11.0 },
  speed: { name: 'Tốc độ xe',         short: 'KM/H',  unit: 'km/h',      min: 0,   max: 200,   dec: 0 },
  inj:   { name: 'Thời gian phun',    short: 'INJ',   unit: 'ms',        min: 0,   max: 10,    dec: 1 },
  ign:   { name: 'Góc đánh lửa sớm',  short: 'IGN',   unit: '°',         min: 0,   max: 50,    dec: 0 },
  dtc:   { name: 'Số mã lỗi',         short: 'DTC',   unit: '',          min: 0,   max: 10,    dec: 0 },
};

// Ngưỡng do người dùng chỉnh trong Cài đặt; null = tắt ngưỡng đó.
let limits = {};
export const LIMIT_METRICS = ['ect', 'batt', 'rpm', 'speed', 'iat'];
export function setLimits(o) { limits = o || {}; }

export function metricInfo(id) {
  const base = METRICS[id] || { name: id, short: id.toUpperCase(), unit: '', min: 0, max: 100, dec: 1 };
  const o = limits[id];
  return o ? { ...base, ...o } : base;
}

export function level(id, v) {
  const m = metricInfo(id);
  if (v == null || Number.isNaN(v)) return 'none';
  if (m.badFrom != null && v >= m.badFrom) return 'bad';
  if (m.warnFrom != null && v >= m.warnFrom) return 'warn';
  if (m.badBelow != null && v < m.badBelow) return 'bad';
  if (m.warnBelow != null && v < m.warnBelow) return 'warn';
  if (id === 'dtc' && v > 0) return 'bad';
  return 'ok';
}

export function fmt(id, v, fahrenheit = false) {
  if (v == null || Number.isNaN(v)) return '--';
  const m = metricInfo(id);
  if (fahrenheit && m.temp) v = v * 1.8 + 32;
  return v.toFixed(m.dec);
}
export function unitOf(id, fahrenheit = false) {
  const m = metricInfo(id);
  return fahrenheit && m.temp ? '°F' : m.unit;
}
