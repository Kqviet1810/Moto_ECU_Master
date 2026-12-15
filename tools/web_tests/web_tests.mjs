// Kiểm thử phần lõi của trang web (không cần trình duyệt): giao thức, phiên, thiết bị ảo, kho, phát lại.
// Chạy: node tools/web_tests/web_tests.mjs
import assert from 'node:assert/strict';
import { LineJsonCodec, DEFAULT_METRICS, CMDS } from '../../web/js/core/protocol.js';
import { Session } from '../../web/js/core/session.js';
import { Store } from '../../web/js/store/store.js';
import { SimTransport, SimDevice } from '../../web/js/transports/sim.js';
import { ReplayTransport } from '../../web/js/transports/replay.js';
import { level, fmt } from '../../web/js/core/metrics.js';

let pass = 0, fail = 0;
const tests = [];
const test = (name, fn) => tests.push([name, fn]);
const wait = (ms) => new Promise((r) => setTimeout(r, ms));
const until = async (fn, ms = 4000) => { const t = Date.now(); while (!fn()) { if (Date.now() - t > ms) throw new Error('hết giờ chờ'); await wait(10); } };

test('decoder: ghép mảnh, bỏ qua log, chịu JSON hỏng và CRLF', () => {
  const d = new LineJsonCodec().createDecoder();
  const enc = new TextEncoder();
  let out = d.push(enc.encode('{"t":"pong","id":1}\r\nI (123) boot: hello\n{"t":"li'));
  assert.equal(out.length, 2);
  assert.deepEqual(out[0], { t: 'pong', id: 1 });
  assert.equal(out[1].t, 'log'); assert.ok(out[1].raw);
  out = d.push(enc.encode('ve","n":2}\n{hỏng\n'));
  assert.equal(out[0].n, 2);
  assert.equal(out[1].t, 'log'); assert.ok(out[1].bad);
});
test('decoder: ký tự tiếng Việt bị cắt giữa chừng giữa hai mảnh', () => {
  const d = new LineJsonCodec().createDecoder();
  const b = new TextEncoder().encode('{"t":"log","msg":"Đã nối ổn"}\n');
  const out = [...d.push(b.slice(0, 17)), ...d.push(b.slice(17))];
  assert.equal(out[0].msg, 'Đã nối ổn');
});
test('decoder: không có xuống dòng thì không tràn bộ nhớ', () => {
  const d = new LineJsonCodec().createDecoder();
  for (let i = 0; i < 100; i++) d.push('x'.repeat(1000));
  assert.ok(d.buf.length <= 65536 + 1000);
});
test('metrics: ngưỡng cảnh báo', () => {
  assert.equal(level('ect', 90), 'ok'); assert.equal(level('ect', 106), 'warn'); assert.equal(level('ect', 116), 'bad');
  assert.equal(level('batt', 11.5), 'warn'); assert.equal(level('batt', 10.5), 'bad'); assert.equal(level('rpm', null), 'none');
  assert.equal(fmt('ect', 100, true), '212'); assert.equal(fmt('rpm', null), '--');
});

async function connectSim(scenario = 'normal') {
  const s = new Session(), st = new Store();
  st.attach(s);
  await s.connect(SimTransport, { scenario });
  await until(() => s.state === 'ready');
  return { s, st };
}

test('phiên + thiết bị ảo: bắt tay, hello, đo độ trễ', async () => {
  const { s, st } = await connectSim();
  assert.equal(st.hello.sim, true); assert.deepEqual(s.metrics, DEFAULT_METRICS);
  await until(() => s.rtt != null);
  assert.ok(s.rtt >= 0 && s.rtt < 200);
  await s.disconnect();
});
test('thiết bị ảo: chưa nối ECU thì KHÔNG có giá trị nào hợp lệ', async () => {
  const { s, st } = await connectSim();
  await until(() => st.lastTs > 0 || Object.keys(st.latest).length);
  assert.ok(Object.values(st.latest).every((x) => !x.ok && x.v === null));
  await s.disconnect();
});
test('luồng ECU: dò -> nối -> có số liệu, đọc mã lỗi', async () => {
  const { s, st } = await connectSim('fault');
  await s.command('ecu_connect', { backend: 'sim' });
  await until(() => st.link?.state === 'probing');
  await until(() => st.link?.state === 'connected', 5000);
  await until(() => st.latest.rpm?.ok);
  assert.ok(st.latest.rpm.v > 1000 && st.latest.rpm.v < 9000);
  assert.equal(st.latest.o2.cand, true); assert.equal(st.latest.rpm.cand, false);   // ứng viên được gắn cờ
  await until(() => st.dtc?.read);
  assert.deepEqual(st.dtc.cur, ['12-1', '21-1']); assert.deepEqual(st.dtc.sto, ['13-1']);
  assert.ok(st.hist.rpm.len > 0);
  await s.disconnect();
});
test('tần số: đặt 20 Hz thì khung đến nhanh hơn 5 Hz', async () => {
  const { s, st } = await connectSim();
  const count = async (hz) => { s.setRate(hz); await wait(150); let n = 0; const off = s.on('live', () => n++); await wait(1000); off(); return n; };
  const n5 = await count(5), n20 = await count(20);
  assert.ok(n20 > n5 * 2, `n5=${n5} n20=${n20}`);
  await s.disconnect();
});
test('an toàn: lệnh ngoài danh sách trắng bị chặn ở cả web lẫn thiết bị', async () => {
  const { s, st } = await connectSim();
  assert.ok(!CMDS.some((c) => /write|clear|erase|flash/i.test(c)));
  let warn = ''; s.on('warn', (w) => { warn = w; });
  await s.command('ecu_write');
  assert.match(warn, /không hợp lệ/);
  let err = null; s.on('err', (m) => { err = m; });
  await s.send({ t: 'cmd', c: 'ecu_write' });                // bỏ qua kiểm tra phía web
  await until(() => err);
  assert.equal(err.code, 'cmd_denied');
  await s.disconnect();
});
test('mất tín hiệu: ngừng nhận quá 3 giây thì chuyển trạng thái stalled', async () => {
  const { s } = await connectSim();
  s.transport.dev.send = () => {};   // thiết bị ảo im lặng hoàn toàn (kể cả pong)
  await until(() => s.state === 'stalled', 7000);
  await s.disconnect();
});
test('xuất rồi phát lại: số khung live giữ nguyên', async () => {
  const { s, st } = await connectSim();
  await s.command('ecu_connect'); await until(() => st.link?.state === 'connected', 5000);
  await wait(600); await s.disconnect();
  const jsonl = st.exportJsonl();
  const liveCount = st.rec.filter((m) => m.t === 'live').length;
  assert.ok(liveCount > 3);
  assert.ok(st.exportCsv().split('\n')[0].startsWith('t_s,rpm,ect'));
  const s2 = new Session(), st2 = new Store(); st2.attach(s2);
  await s2.connect(ReplayTransport, { text: jsonl, name: 'x', speed: 20 });
  await until(() => s2.state === 'closed', 5000);
  assert.equal(st2.rec.filter((m) => m.t === 'live').length, liveCount);
});
test('SimDevice chạy độc lập, bỏ qua loại thông điệp lạ', () => {
  const out = []; const dev = new SimDevice((x) => out.push(JSON.parse(x)));
  dev.receive('{"t":"tuong_lai","x":1}\n{"t":"hi","proto":1}\n');
  assert.equal(out[0].t, 'hello'); dev.stop();
});

for (const [name, fn] of tests) {
  try { await fn(); pass++; console.log('  ok   ' + name); }
  catch (e) { fail++; console.log('  LỖI  ' + name + '\n       ' + (e.stack || e).toString().split('\n').slice(0, 4).join('\n       ')); }
}
console.log(`\n${pass} đạt, ${fail} lỗi`);
process.exit(fail ? 1 : 0);
