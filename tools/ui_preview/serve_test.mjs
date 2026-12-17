#!/usr/bin/env node
// serve_test.mjs - thử luồng trang ↔ máy chủ ↔ mô phỏng: node tools/ui_preview/serve_test.mjs [cổng]   (cần serve.mjs đang chạy)
const port = process.argv[2] || 8090;
const ws = new WebSocket(`ws://127.0.0.1:${port}/ws`);
ws.binaryType = 'arraybuffer';
const screen = new Uint8Array(480 * 320 * 3);
let status = null, frames = 0, fullSeen = false;
ws.onmessage = (ev) => {
  const v = new DataView(ev.data);
  if (v.getUint8(0) === 0x53) { status = { page: v.getUint8(1), demo: v.getUint8(2), ecu: v.getUint8(3), bl: v.getUint8(4), req: v.getUint8(5) }; return; }
  const n = v.getUint16(1, true);
  let at = 3;
  for (let i = 0; i < n; i++) {
    const x = v.getUint16(at, true), y = v.getUint16(at + 2, true), w = v.getUint16(at + 4, true), h = v.getUint16(at + 6, true);
    at += 8;
    if (w === 480 && h === 320) fullSeen = true;
    for (let r = 0; r < h; r++) for (let c = 0; c < w * 3; c++) screen[((y + r) * 480 + x) * 3 + c] = v.getUint8(at + r * w * 3 + c);
    at += w * h * 3;
  }
  frames++;
};
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
let fails = 0;
const check = (ok, what) => { console.log((ok ? 'ok: ' : 'FAIL: ') + what); if (!ok) fails++; };
const tap = async (x, y) => { ws.send(new Uint8Array([0x44, x & 255, x >> 8, y & 255, y >> 8])); await sleep(120); ws.send(new Uint8Array([0x55])); await sleep(200); };

await new Promise((r) => (ws.onopen = r));
ws.send(new Uint8Array([0x52]));
for (let i = 0; i < 80 && frames < 6; i++) await sleep(100);   // lần đầu WSL khởi động có thể mất vài giây
await sleep(300);
check(fullSeen && frames >= 1, 'nhận khung hình đầu (toàn màn hình)');
const px = (x, y) => [...screen.subarray((y * 480 + x) * 3, (y * 480 + x) * 3 + 3)];
// nền chính 0x0C0D0F (RGB565 → 8 bit)
const bg = px(240, 8);
check(bg[0] <= 14 && bg[1] <= 16 && bg[2] <= 18 && (bg[0] + bg[1] + bg[2]) > 0, `nền màn hình mở đầu gần #0C0D0F: ${bg}`);
check(status && status.page === 4 && status.demo === 0 && status.ecu === 0, "trạng thái khi bật: màn hình mở đầu, chưa dò, DEMO tắt");
await tap(135, 292);
check(status && status.page === 0 && status.demo === 1, "bấm Xem thử → trang số liệu, DEMO bật");
await tap(455, 17);
check(status && status.page === 1, "chạm bánh răng → Cài đặt");
await tap(40, 17);
check(status && status.page === 0, "chạm Quay lại → trang số liệu");
await tap(140, 17);
check(status && status.page === 3, "chạm chip trạng thái → Kết nối ECU");
await tap(180, 294);
check(status && status.page === 4 && status.demo === 0, "bấm Trang đầu → màn hình mở đầu");
await tap(135, 233);
check(status && status.page === 3 && status.ecu === 1, "bấm BẮT ĐẦU → trang Kết nối, đang dò");
ws.send(new Uint8Array([0x4f, 1, 1, ...new Uint8Array(new Float32Array([118]).buffer)]));   // ép ECT = 118
ws.close();
await sleep(200);
console.log(fails ? `STREAM TEST FAIL (${fails})` : 'STREAM TEST OK');
process.exit(fails ? 1 : 0);
