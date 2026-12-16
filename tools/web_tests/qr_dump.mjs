// qr_dump.mjs - in ma trận QR do qr.js tạo (cho qr_check.py giải mã lại).
import { qrMatrix } from '../../web/js/core/qr.js';

const texts = [
  'A', 'https://kqviet1810.github.io/Moto_ECU_Master/', 'WIFI:T:WPA;S:MotoECU-1A2B;P:abcd2345ef;;',
  'http://192.168.4.1/#/pair/n=MotoECU-1A2B&k=ABCD2345', 'Tiếng Việt có dấu: xe Vision 2021',
];
// đủ mọi phiên bản: dài tăng dần tới mức tối đa
for (const n of [14, 26, 42, 62, 84, 106, 122, 152, 180, 213]) texts.push('x'.repeat(n - 1) + 'Z', Array.from({ length: n }, (_, i) => String.fromCharCode(33 + ((i * 37 + n) % 90))).join(''));

console.log(JSON.stringify(texts.map((text) => {
  const q = qrMatrix(text);
  return { text, size: q.size, version: q.version, rows: q.modules.map((r) => r.map((d) => (d ? '1' : '0')).join('')) };
})));
