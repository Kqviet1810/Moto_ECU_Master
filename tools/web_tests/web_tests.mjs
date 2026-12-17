// Kiểm thử phần lõi của trang web (không cần trình duyệt): giao thức, phiên, thiết bị ảo, kho, phát lại.
// Chạy: node tools/web_tests/web_tests.mjs
import assert from 'node:assert/strict';
import { LineJsonCodec, DEFAULT_METRICS, CMDS } from '../../web/js/core/protocol.js';
import { Session } from '../../web/js/core/session.js';
import { Store } from '../../web/js/store/store.js';
import { SimTransport, SimDevice } from '../../web/js/transports/sim.js';
import { ReplayTransport } from '../../web/js/transports/replay.js';
import { level, fmt, setLimits, metricInfo } from '../../web/js/core/metrics.js';
import { AlarmMonitor } from '../../web/js/core/alarm.js';
import { TILE_IDS, normalizeLayout, visibleTiles, moveTile } from '../../web/js/core/layout.js';
import { CONF, PROTOCOL, gensFor, findByEcm, normEcm, yearsOf } from '../../web/js/core/library.js';
import { buildReport } from '../../web/js/core/report.js';
import { Recorder, MemoryBackend, sessionToJsonl, sessionToCsv, series } from '../../web/js/store/sessions.js';
import { Vehicles } from '../../web/js/store/vehicles.js';
import fs from 'node:fs';
import { execFileSync } from 'node:child_process';
import zlib from 'node:zlib';
import { LineJsonDecoder, encodeLiveBin, DEFAULT_SCALE } from '../../web/js/core/protocol.js';
import { parsePairing, pairingUrl, wifiQrText, saveDevice, savedDevices, forgetDevice } from '../../web/js/core/pairing.js';
import { qrMatrix, qrPath } from '../../web/js/core/qr.js';
import { LatencyMeter } from '../../web/js/core/latency.js';
import { pack7, unpack7 } from '../../web/js/transports/midi.js';
import { crc32, makeZip } from '../../web/js/core/zip.js';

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
test('luồng ECU: có các bước dò rõ ràng (đánh thức nhiều lần, bảng tăng dần) và tình huống ECU không trả lời kết thúc bằng lỗi', async () => {
  const a = await connectSim('normal');
  const seen = new Set(), wakes = new Set();
  const poll = setInterval(() => { const L = a.st.link; if (L) { seen.add(L.stage); if (L.wake) wakes.add(L.wake); } }, 20);
  await a.s.command('ecu_connect', { backend: 'sim' });
  await until(() => a.st.link?.state === 'connected', 8000);
  clearInterval(poll); seen.add(a.st.link.stage);
  for (const k of ['pre', 'wake', 'identify', 'tables', 'layout', 'done']) assert.ok(seen.has(k), 'thiếu bước ' + k);
  assert.ok(wakes.size >= 2, 'đánh thức nhiều kiểu');
  await a.s.disconnect();
  const b = await connectSim('noecu');
  await b.s.command('ecu_connect', { backend: 'sim' });
  await until(() => b.st.link?.state === 'failed', 12000);
  assert.equal(b.st.link.fail, 'noresp'); assert.equal(b.st.link.attempt, 8);
  await b.s.disconnect();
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
  assert.deepEqual(st.dtc.cur, ['12-1', '21-1']); assert.deepEqual(st.dtc.sto, ['8-1']);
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

const WEB = new URL('../../web/', import.meta.url);
const readText = (p) => fs.readFileSync(new URL(p, WEB), 'utf8');
const readJson = (p) => JSON.parse(readText(p));

test('ngưỡng người dùng: đè được, tắt được, trả về mặc định', () => {
  setLimits({ ect: { warnFrom: 95 }, batt: { warnBelow: null, badBelow: null } });
  assert.equal(level('ect', 96), 'warn'); assert.equal(level('batt', 10), 'ok');
  assert.equal(metricInfo('ect').badFrom, 115);
  setLimits({});
  assert.equal(level('ect', 96), 'ok'); assert.equal(level('batt', 10), 'bad');
});
test('báo động: phải giữ đủ lâu, nhắc lại khi nguy hiểm, tự xóa khi bình thường', () => {
  const a = new AlarmMonitor({ hold: 800, rearm: 3000, repeat: 4000 });
  assert.equal(a.update({ ect: 'warn' }, 0), null);
  assert.equal(a.update({ ect: 'ok' }, 400), null);                 // vọt ngắn: bỏ qua
  assert.equal(a.update({ ect: 'warn' }, 1000), null);
  assert.deepEqual(a.update({ ect: 'warn' }, 1900), { level: 'warn', ids: ['ect'] });
  assert.equal(a.update({ ect: 'warn' }, 9000), null);              // mức cảnh báo chỉ kêu một lần
  a.update({ ect: 'bad' }, 10000);
  assert.equal(a.update({ ect: 'bad' }, 10900).level, 'bad');
  assert.equal(a.update({ ect: 'bad' }, 12000), null);
  assert.equal(a.update({ ect: 'bad' }, 15000).level, 'bad');       // nhắc lại
  a.update({ ect: 'ok' }, 16000); a.update({ ect: 'ok' }, 19500);
  a.update({ ect: 'warn' }, 20000);
  assert.equal(a.update({ ect: 'warn' }, 21000).level, 'warn');     // đã xóa nên báo lại
});
test('bố cục: dữ liệu hỏng vẫn ra bố cục đủ ô; kéo đổi chỗ; không lặp ô trên đồng hồ', () => {
  const l = normalizeLayout({ gauge: 'xx', order: ['batt', 'batt', 'khong_co'], wide: ['ect'] });
  assert.equal(l.gauge, 'rpm'); assert.equal(l.order[0], 'batt'); assert.equal(l.order.length, TILE_IDS.length);
  assert.ok(!visibleTiles(l).includes('rpm')); assert.ok(!visibleTiles(l).includes('speed'));
  assert.deepEqual(moveTile(l, 'ect', 'batt').order.slice(0, 2), ['ect', 'batt']);
  assert.ok(visibleTiles(normalizeLayout({ gauge: 'ect', hidden: [] })).includes('rpm'));
});
test('thư viện xe: nguồn, mã ECM, năm và bố cục đều nhất quán', () => {
  const db = readJson('knowledge/vehicles.json');
  const srcs = [];
  const seen = new Set();
  for (const g of db.generations) {
    assert.ok(db.models.some((m) => m.id === g.model), g.id);
    assert.ok(g.to == null || g.to >= g.from, g.id);
    assert.ok(PROTOCOL[g.protocol.status], g.id);
    g.milestones.forEach((x) => srcs.push(...x.src)); g.engines.forEach((x) => srcs.push(...x.src));
    g.service.forEach((x) => srcs.push(...x[2])); srcs.push(...(g.protocol.src || []));
    for (const id of g.protocol.layouts || []) assert.ok(db.layouts[id], id);
    for (const e of g.ecus) {
      assert.ok(CONF[e.conf], e.part); assert.ok(e.src.length, 'ECU phải có nguồn: ' + e.part);
      srcs.push(...e.src);
      if (e.ecmId != null) { assert.equal(normEcm(e.ecmId), e.ecmId, e.part); assert.ok(!seen.has(e.ecmId), 'trùng ' + e.ecmId); seen.add(e.ecmId); }
    }
  }
  Object.values(db.layouts).forEach((l) => srcs.push(...l.src)); db.guides.forEach((x) => srcs.push(...x.src));
  for (const id of srcs) assert.ok(db.sources[id], 'thiếu nguồn ' + id);
  for (const s of Object.values(db.sources)) { assert.match(s.url, /^https?:\/\//); assert.ok(CONF[s.kind], s.kind); }
  assert.equal(findByEcm(db, '01 03 FD 11 01').ecu.part, 'K2CA-V11-V01');
  assert.equal(findByEcm(db, '39 10 K0 5 0'), null);
  assert.deepEqual(gensFor(db, 'vision', 2020).map((g) => g.id), ['vs2', 'vs3']);
  assert.equal(yearsOf(db, 'ab', 2026).at(-1), 2007);
});
test('thư viện xe: bố cục AB2023 và ECM ID khớp với firmware', () => {
  const db = readJson('knowledge/vehicles.json');
  const cpp = fs.readFileSync(new URL('../firmware/MotoECU/src/profiles/profile_db.cpp', WEB), 'utf8');
  const block = cpp.match(/kAb2023\[\] = \{([\s\S]*?)\};/)[1];
  const fw = [...block.matchAll(/SGN_\w+,\s*(\d+),\s*(\d+),[^}]*?CONF_(\w+)/g)].map((m) => ({ off: +m[1], len: +m[2], conf: m[3].toLowerCase() }));
  const rows = db.layouts.ab2023_t17.rows.map(([b, , , conf]) => { const d = b.match(/\d+/g).map(Number); return { off: d[0], len: (d[1] ?? d[0]) - d[0] + 1, conf }; });
  assert.deepEqual(rows, fw);
  for (const m of cpp.matchAll(/\{\{(0x01, 0x0[34][^}]*)\},[^"]*"[^"]*",\s*"(K2C[\w-]+)/g)) {
    const id = m[1].split(',').map((x) => x.trim().slice(2)).join('').toUpperCase();
    assert.equal(findByEcm(db, id).ecu.part, m[2]);
  }
});
test('mã lỗi: mọi mục có tên và nguồn', () => {
  const k = readJson('knowledge/dtc.json');
  for (const [c, x] of Object.entries(k.codes)) {
    assert.match(c, /^\d{1,3}-\d$/); assert.ok(x.name, c); assert.ok(x.src.length, c);
    for (const s of x.src) assert.ok(k.sources[s], s);
  }
});
test('phiên đo: tự lưu khi ECU gửi số liệu, đóng phiên khi ngắt, phát lại được', async () => {
  const backend = new MemoryBackend();
  const s = new Session(), st = new Store(); st.attach(s);
  const rec = new Recorder(backend, { flushMs: 200 });
  rec.attach(s, { vehicle: () => ({ id: 'v1', name: 'Xe thử', model: 'ab', year: 2023 }) });
  await s.connect(SimTransport, { scenario: 'fault' });
  await until(() => s.state === 'ready');
  await wait(300);
  assert.equal((await rec.list()).length, 0);                      // chưa nối ECU thì không lưu
  await s.command('ecu_connect'); await until(() => st.link?.state === 'connected', 5000);
  await wait(1500);
  await s.command('ecu_disconnect'); await until(() => !rec.cur);
  await rec.idle();
  const [meta] = await rec.list();
  const rows = await rec.rows(meta.id);
  assert.equal(rows.length, meta.count); assert.ok(meta.count >= 10);
  assert.equal(meta.sim, true); assert.equal(meta.vehicle.name, 'Xe thử'); assert.deepEqual(meta.dtc.cur, ['12-1', '21-1']);
  assert.ok(meta.stats.rpm.hi >= meta.stats.rpm.lo); assert.ok(meta.ecm);
  assert.equal(series(meta, rows, 'rpm').length, rows.length);
  assert.equal(sessionToCsv(meta, rows).trim().split('\n').length, rows.length + 1);
  await s.disconnect();

  const s2 = new Session(), st2 = new Store(); st2.attach(s2);
  const rec2 = new Recorder(backend); rec2.attach(s2);
  let live = 0; s2.on('live', () => live++);
  await s2.connect(ReplayTransport, { text: sessionToJsonl(meta, rows), name: 'x', speed: 20 });
  await until(() => s2.state === 'closed', 5000);
  assert.equal(live, rows.length);
  assert.equal((await rec2.list()).length, 1);                     // phát lại không tạo phiên mới
  await rec2.remove(meta.id);
  assert.equal((await rec2.list()).length, 0); assert.equal((await backend.rows(meta.id)).length, 0);
});
test('hồ sơ xe: thêm, chọn, sửa, xóa và còn lại sau khi mở lại', () => {
  const mem = new Map(), storage = { getItem: (k) => mem.get(k) ?? null, setItem: (k, v) => mem.set(k, v) };
  const v = new Vehicles(storage);
  const a = v.save({ name: 'A', model: 'ab', year: 2023 }), b = v.save({ name: 'B', model: 'vision', year: 2021 });
  assert.equal(v.active().id, a.id);
  v.setActive(b.id); v.save({ ...a, name: 'A2' });
  const again = new Vehicles(storage);
  assert.equal(again.list.length, 2); assert.equal(again.active().name, 'B'); assert.equal(again.list[0].name, 'A2');
  again.remove(b.id); assert.equal(again.active().id, a.id);
});
test('báo cáo: ghi rõ dữ liệu mô phỏng, mã lỗi và giá trị chưa kiểm chứng', () => {
  const rep = buildReport({
    hello: { sim: true, dev: 'x', fw: '1' }, link: { state: 'connected' }, dtc: { read: true, cur: ['12-1'], sto: [] },
    latest: { o2: { ok: true, v: 0.5, cand: true }, batt: { ok: true, v: 10.5 } }, metrics: ['o2', 'batt'], kb: readJson('knowledge/dtc.json'), note: 'thử',
  });
  const flat = JSON.stringify(rep);
  assert.equal(rep.simulated, true);
  assert.match(flat, /Mạch kim phun/); assert.match(flat, /chưa kiểm chứng/); assert.match(flat, /nguy hiểm/); assert.match(flat, /Chưa chọn hồ sơ xe/);
});
test('chạy offline: sw.js tải sẵn đủ mọi tệp của trang', () => {
  const sw = readText('sw.js');
  const walk = (d) => fs.readdirSync(new URL(d + '/', WEB), { withFileTypes: true }).flatMap((e) => (e.isDirectory() ? walk(d + '/' + e.name) : [d + '/' + e.name]));
  for (const f of ['js', 'css', 'knowledge', 'icons'].flatMap(walk)) assert.ok(sw.includes(`'${f}'`), 'sw.js thiếu ' + f);
});

const memStore = () => { const m = new Map(); return { getItem: (k) => m.get(k) ?? null, setItem: (k, v) => m.set(k, String(v)) }; };

test('ghép nối: đọc đúng địa chỉ trên mã QR, loại giá trị lạ', () => {
  const info = { name: 'MotoECU-1A2B', key: 'ABCD2345', apSsid: 'MotoECU-1A2B', apPass: 'abcd2345ef' };
  assert.deepEqual(parsePairing(pairingUrl(info)), info);
  assert.deepEqual(parsePairing('http://192.168.4.1/#/pair/n=MotoECU-1A2B&k=ABCD2345'), { name: info.name, key: info.key });
  assert.equal(parsePairing('https://example.com/'), null);
  assert.equal(parsePairing('#/pair/n=<script>&k=1'), null);
  assert.equal(parsePairing('#/pair/n=MotoECU-1A2B&h=evil.example.com').host, undefined, 'chỉ nhận .local hoặc IP');
  assert.equal(wifiQrText('a;b', 'p:w\\z'), String.raw`WIFI:T:WPA;S:a\;b;P:p\:w\\z;;`);
});
test('ghép nối: danh sách thiết bị nhớ, gộp và quên', () => {
  const st = memStore();
  saveDevice({ name: 'MotoECU-1', key: 'AAAA2222' }, st);
  saveDevice({ name: 'MotoECU-2', key: 'BBBB3333' }, st);
  saveDevice({ name: 'MotoECU-1', host: 'motoecu-1.local', key: '' }, st);
  assert.deepEqual(savedDevices(st).map((d) => d.name), ['MotoECU-1', 'MotoECU-2']);
  assert.equal(savedDevices(st)[0].key, 'AAAA2222', 'giá trị rỗng không đè mã cũ');
  forgetDevice('MotoECU-1', st);
  assert.equal(savedDevices(st).length, 1);
});
test('mã QR: đủ cỡ theo độ dài, quá dài thì báo lỗi', () => {
  assert.equal(qrMatrix('a').size, 21);
  assert.equal(qrMatrix('x'.repeat(213)).version, 10);
  assert.throws(() => qrMatrix('x'.repeat(214)));
  assert.match(qrPath('a').d, /^M4 4h7v1h-7z/, 'ô định vị góc trái trên');
});
test('khung nhị phân: giải ra đúng số, hỏng CRC thì bỏ, xen kẽ được với dòng JSON', () => {
  const frame = { ts: 1234, n: 7, q: 3, ok: 0b111, cand: 0b100, v: [8500, 92.4, 31.5] };
  const bin = encodeLiveBin(frame, DEFAULT_SCALE);
  const feed = (bytes) => { const d = new LineJsonDecoder(); d.push('{"t":"hello","proto":1,"scale":' + JSON.stringify(DEFAULT_SCALE) + '}\n'); return d.push(bytes); };
  const [m] = feed(bin);
  assert.equal(m.t, 'live'); assert.equal(m.n, 7); assert.equal(m.v[0], 8500); assert.equal(m.v[1], 92.4);
  const broken = Uint8Array.from(bin); broken[broken.length - 3] ^= 1;
  assert.equal(feed(broken).length, 0);
  const mixed = new Uint8Array([...bin, ...new TextEncoder().encode('{"t":"pong","id":1}\n')]);
  assert.deepEqual(feed(mixed).map((x) => x.t), ['live', 'pong']);
});
test('đo trễ: tính từ đồng hồ thiết bị sau khi ước lượng lệch', () => {
  const m = new LatencyMeter();
  m.pong(1000, 1010, 500005);          // đồng hồ thiết bị lệch +499000
  m.frame(2015, { ts: 501000, q: 2 }, 35);
  m.frame(2065, { ts: 501050, q: 2 }, 35);
  const s = m.summary();
  assert.equal(s.rtt, 10); assert.equal(Math.round(s.delay), 17); assert.equal(Math.round(s.hz), 20); assert.equal(s.frame, 35);
});
test('MIDI: đóng gói 7 bit rồi mở ra đúng từng byte', () => {
  const data = Uint8Array.from({ length: 300 }, (_, i) => (i * 73 + 5) & 255);
  const packed = pack7(data);
  assert.ok(packed.every((b) => b < 128));
  assert.deepEqual([...unpack7(packed)], [...data]);
});
test('phiên: mã ghép nối được lưu riêng, không lọt vào thông điệp hello', async () => {
  const s = new Session(), st = memStore();
  s.storage = st;
  let hello = null;
  s.on('hello', (h) => { hello = h; });
  s.codec = new LineJsonCodec(); s.decoder = s.codec.createDecoder();
  s._onHello({ t: 'hello', proto: 1, name: 'MotoECU-9', key: 'SECRET22', auth: true });
  assert.equal(hello.key, undefined);
  assert.equal(savedDevices(st)[0].key, 'SECRET22');
});
test('gói web cho chip: đủ tệp, có đánh dấu thiết bị, không kèm thư viện quét', () => {
  let py = null;
  for (const c of ['python3', 'python', 'py']) { try { execFileSync(c, ['--version'], { stdio: 'ignore' }); py = c; break; } catch { } }
  if (!py) { console.log('       (bỏ qua: không có Python)'); return; }
  execFileSync(py, ['tools/web_pack/pack.py'], { cwd: new URL('../../', import.meta.url), stdio: 'ignore' });
  const h = fs.readFileSync(new URL('../../firmware/MotoECU/src/web/web_assets.h', import.meta.url), 'utf8');
  for (const p of ['/index.html', '/js/main.js', '/js/core/qr.js', '/js/ui/pair.js', '/css/app.css']) assert.ok(h.includes('"' + p + '"'), 'thiếu ' + p);
  assert.ok(!h.includes('jsqr') && !h.includes('"/sw.js"'));
  const at = h.indexOf('// /index.html'), i = h.slice(h.indexOf('\n', at) + 1, h.indexOf('};', at)).split(',').map((x) => +x.trim()).filter((_, k, a) => k < a.length - 1);
  assert.match(zlib.gunzipSync(Buffer.from(i)).toString(), /name="moto-device"/);
});

test('zip: CRC32 chuẩn, gói giải nén được bằng zlib/unzip', () => {
  assert.equal(crc32(new TextEncoder().encode('123456789')), 0xcbf43926);
  assert.equal(crc32(new TextEncoder().encode('6789'), crc32(new TextEncoder().encode('12345'))), 0xcbf43926);   // tính nối tiếp
  const a = new TextEncoder().encode('xin chào'), b = new Uint8Array(1000).map((_, i) => i * 7);
  const z = makeZip([{ name: 'a.txt', data: a }, { name: 'dir/b.bin', data: b }]);
  // đọc lại thủ công: thư mục trung tâm phải có 2 mục và offset đúng
  const dv = new DataView(z.buffer, z.byteOffset, z.byteLength);
  const end = z.length - 22;
  assert.equal(dv.getUint32(end, true), 0x06054b50); assert.equal(dv.getUint16(end + 10, true), 2);
  const cd = dv.getUint32(end + 16, true);
  assert.equal(dv.getUint32(cd, true), 0x02014b50);
  assert.equal(dv.getUint32(0, true), 0x04034b50);
  assert.equal(dv.getUint32(14, true), crc32(a));
  if (process.platform !== 'win32') {
    const tmp = '/tmp/moto_zip_test.zip'; fs.writeFileSync(tmp, z);
    try { execFileSync('unzip', ['-tq', tmp], { stdio: 'pipe' }); } catch (e) { if (e.code !== 'ENOENT') throw e; }
  }
});
test('lưu trữ trên thiết bị: duyệt xe / phiên theo trang, đọc tệp kiểm CRC, ghim, đổi tên, xóa', async () => {
  const { s } = await connectSim();
  assert.ok(s.canStore);
  const info = await s.stCall('info');
  assert.equal(info.media, 'sd'); assert.equal(info.veh, 4); assert.ok(info.total_mb > info.free_mb);
  let veh = [], skip = 0;
  for (;;) { const m = await s.stCall('veh', { skip }); veh.push(...m.v); skip += m.v.length; if (!m.more) break; }
  assert.equal(veh.length, 4); assert.equal(veh[0].id, 'v0001'); assert.equal(veh[0].n, 7);
  const p1 = await s.stCall('ses', { vid: 'v0001', skip: 0 });
  assert.equal(p1.s.length, 5); assert.equal(p1.more, true); assert.ok(p1.s[0].q > p1.s[1].q);   // mới nhất trước
  const p2 = await s.stCall('ses', { vid: 'v0001', skip: 5 });
  assert.equal(p2.s.length, 2); assert.equal(p2.more, false);
  const unm = await s.stCall('ses', { vid: '' }); assert.equal(unm.s[0].r, 'failed');
  const seq = p1.s[0].q;
  const files = (await s.stCall('files', { vid: 'v0001', seq })).f;
  assert.ok(files.some((f) => f.n === 'chat.hex') && files.some((f) => f.n === 'meta.jsn'));
  const chat = await s.stFile('v0001', seq, 'chat.hex');                 // nhiều đoạn 360 byte, ghép + kiểm CRC từng đoạn
  assert.equal(chat.length, files.find((f) => f.n === 'chat.hex').s); assert.ok(chat.length > 1500);
  assert.match(new TextDecoder().decode(chat), /TX FE 04 FF FF/);
  const meta = JSON.parse(new TextDecoder().decode(await s.stFile('v0001', seq, 'meta.jsn')));
  assert.equal(meta.seq, seq);
  await assert.rejects(s.stCall('get', { vid: 'v0001', seq: 9999, f: 'meta.jsn', off: 0 }), (e) => e.code === 'nofile');
  await s.stCall('pin', { vid: 'v0001', seq, on: true });
  assert.equal((await s.stCall('ses', { vid: 'v0001' })).s[0].pin, 1);
  await s.stCall('ren', { vid: 'v0002', name: 'Vision của vợ' });
  assert.equal((await s.stCall('veh', { skip: 0 })).v[1].name, 'Vision của vợ');
  await s.stCall('del', { vid: 'v0001', seq });
  assert.equal((await s.stCall('info')).ses, info.ses - 1);
  await s.stCall('delveh', { vid: 'v0003' });
  assert.equal((await s.stCall('info')).veh, 3);
  await assert.rejects(s.stCall('fmt'), (e) => e.code === 'confirm');
  await s.stCall('sim', { on: true }); assert.equal((await s.stCall('info')).rec_sim, true);
  await s.stCall('fmt', { confirm: 'FORMAT' }); assert.equal((await s.stCall('info')).veh, 0);
  await s.disconnect();
});
test('lưu trữ: ngắt kết nối giữa chừng thì lời gọi đang chờ báo lỗi, không treo', async () => {
  const { s } = await connectSim();
  const pending = s.stCall('info', {}, 60000);
  await s.disconnect();
  await assert.rejects(pending, (e) => e.code === 'closed');
  await assert.rejects(s.stCall('info'), (e) => e.code === 'closed');
});

for (const [name, fn] of tests) {
  try { await fn(); pass++; console.log('  ok   ' + name); }
  catch (e) { fail++; console.log('  LỖI  ' + name + '\n       ' + (e.stack || e).toString().split('\n').slice(0, 4).join('\n       ')); }
}
console.log(`\n${pass} đạt, ${fail} lỗi`);
process.exit(fail ? 1 : 0);
