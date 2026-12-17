// trace_tests.mjs - kiểm thử phần phân tích vết của tools/dev (trace_tools.mjs) trên vết tổng hợp, không cần thiết bị.
// Chạy:  node --test tools/web_tests/trace_tests.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { analyze, calibrate, check, frameOk, hexBytes, bytesHex, parseKv, parseRefCsv, parseTrace, recompute, selfCheck, sigName, formatAnalysis, formatCheck, liveLine } from '../dev/trace_tools.mjs';

const LAY = { k: 'lay', t: 0, id: 'demo_t17', table: 23, min: 8,
  f: [['RPM', 0, 2, 1, 0, 'K', 0], ['TPS', 2, 1, 0.5, 0, 'C', 0], ['ECT', 3, 1, 1, -40, 'K', 1], ['VBAT', 4, 1, 0.1, 0, 'K', 0]], c: [[6, 0xFF]] };
const mkp = (rpm, tps, ect, vb) => [rpm >> 8, rpm & 255, tps, ect, vb, 0, 0xFF, 0];
const sum = (a) => (256 - (a.reduce((s, x) => s + x, 0) & 255)) & 255;
const frame = (type, body) => { const a = [type, body.length + 3, ...body]; return [...a, sum(a)]; };
const val = (t, p, s, extra = {}) => ({ k: 'val', t, n: 1, lay: 'demo_t17', cf: 1, len: p.length, p: bytesHex(p), s, ...extra });

// vết tổng hợp: TX -> (echo + trả lời trong cùng một bản ghi RX) -> val, mỗi 100 ms, RPM tăng dần
function synth(n = 30, { rpm0 = 1000, step = 20, bad = -1 } = {}) {
  const recs = [{ k: 'start', t: 0, v: 1, clock: 'transport', sim: false }, LAY];
  for (let i = 0; i < n; i++) {
    const t = 1000 + i * 100, rpm = rpm0 + i * step, p = mkp(rpm, 40, 102, 128);
    const tx = [0x72, 5, 0x71, 0x17, 0];
    tx[4] = sum(tx.slice(0, 4));
    const rx = frame(0x02, [0x71, 0x17, ...p]);
    if (i === bad) rx[rx.length - 1] ^= 1;
    recs.push({ k: 'tx', t, n: 2 * i + 1, len: 5, h: bytesHex(tx), w: t });
    recs.push({ k: 'rx', t: t + 6, n: 2 * i + 2, len: 5 + rx.length, h: bytesHex([...tx, ...rx]), w: t });
    recs.push(val(t + 30, p, { RPM: [rpm, 'K'], TPS: [20, 'C'], ECT: [62, 'K'], VBAT: [12.8, 'K'] }, { w: t + 30 }));
  }
  return recs;
}

test('parseTrace: bỏ dòng hỏng, đếm lại', () => {
  const r = parseTrace('{"k":"tx","t":1}\nrác\n\n{"k":"rx","t":2}\n{"x":1}\n');
  assert.equal(r.length, 2);
  assert.equal(r.bad, 2);
});

test('frameOk: độ dài và checksum bù 2', () => {
  assert.ok(frameOk([0x72, 5, 0x71, 0x17, 0x01].slice(0, 4).concat([sum([0x72, 5, 0x71, 0x17])])));
  assert.ok(frameOk([0x72, 5, 0x71, 0x17, 0x01]));   // khung đọc bảng 0x17 thật
  assert.ok(!frameOk([0x72, 5, 0x71, 0x17, 0x02]));
  assert.ok(!frameOk([0x72, 6, 0x71, 0x17, 0x00]));   // độ dài lệch
  assert.ok(!frameOk([1, 2]));
});

test('recompute: hệ số, bias, FF = không có cảm biến, chữ ký lệch', () => {
  const c = recompute(LAY, mkp(1500, 80, 102, 128));
  assert.equal(c.RPM.v, 1500);
  assert.equal(c.TPS.v, 40);
  assert.equal(c.ECT.v, 62);
  assert.ok(Math.abs(c.VBAT.v - 12.8) < 1e-9);
  const na = recompute(LAY, mkp(1500, 80, 0xFF, 128));
  assert.equal(na.ECT.ok, false);
  assert.equal(recompute(LAY, [0, 0, 0, 0, 0, 0, 0x12, 0])._sig, false);   // d[6] phải là FF
  assert.deepEqual(recompute(LAY, [1, 2]), {});                            // quá ngắn
});

test('selfCheck: trùng thì sạch, sửa số của firmware thì bị bắt', () => {
  const r = synth(10);
  const ok = selfCheck(r);
  assert.equal(ok.bad, 0);
  assert.equal(ok.checked, 40);
  const t = synth(10);
  t.find((x) => x.k === 'val').s.RPM[0] += 25;   // firmware "nói dối"
  const bad = selfCheck(t);
  assert.equal(bad.bad, 1);
  assert.equal(bad.mismatches[0].name, 'RPM');
});

test('analyze: tách echo khỏi trả lời, đếm khung sai, bảng, độ trễ, byte', () => {
  const R = analyze(synth(30, { bad: 7 }));
  assert.equal(R.wire.tx, 30);
  assert.equal(R.wire.echo, 30);
  assert.equal(R.wire.badFrames, 1);
  assert.equal(R.wire.noReply, 1);   // khung hỏng không tính là trả lời hợp lệ
  assert.equal(R.wire.latency.median, 6);
  assert.deepEqual(R.tables, [{ id: 0x17, n: 29, len: [8] }]);
  assert.equal(R.vals, 30);
  assert.equal(R.bytes[6].distinct, 1);   // byte hằng
  assert.ok(R.bytes[1].distinct > 1);
  assert.equal(R.bytes[0].map, 'RPM');
  assert.equal(R.self.bad, 0);
  assert.match(formatAnalysis(R), /Tự kiểm giải mã: 120 giá trị.*0 lệch/);
});

test('analyze: TX không có trả lời và mất bản ghi', () => {
  const r = [{ k: 'tx', t: 1, h: '72 05 71 17 01' }, { k: 'tx', t: 50, h: '72 05 71 17 01' }, { k: 'drop', n: 4 }, { k: 'drop', n: 2 }];
  const R = analyze(r);
  assert.equal(R.wire.noReply, 2);
  assert.equal(R.dropped, 6);
  assert.match(formatAnalysis(R), /MẤT 6/);
});

test('parseKv / sigName: bí danh, báo lỗi rõ', () => {
  assert.deepEqual(parseKv('rpm=1500, Batt=12.5,temp=62', 'x'.trim()), parseKv('rpm=1500,batt=12.5,temp=62', 'x'));
  assert.deepEqual(parseKv('rpm=1500,batt=12.5,temp=62', 'x'), { RPM: 1500, VBAT: 12.5, ECT: 62 });
  assert.throws(() => parseKv('rpm', '--ref'), /tên=số/);
  assert.throws(() => parseKv('rpm=abc', '--ref'), /tên=số/);
  assert.throws(() => sigName('xyz'), /Tín hiệu lạ/);
});

test('check: khớp / lệch cố định / sai hệ số, kèm gợi ý', () => {
  const recs = synth(30, { rpm0: 1480, step: 2 });
  const ok = check(recs, { RPM: 1510, ECT: 62, VBAT: 12.8 }, {});
  assert.ok(ok.ok, formatCheck(ok));
  const bad = check(recs, { RPM: 1510, ECT: 70, TPS: 40 }, {});
  assert.ok(!bad.ok);
  const ect = bad.rows.find((r) => r.name === 'ECT'), tps = bad.rows.find((r) => r.name === 'TPS');
  assert.match(ect.hint, /cộng 8 vào bias/);       // lệch cố định +8
  assert.match(tps.hint, /nhân scale với 2/);      // tham chiếu 40 / giải mã 20
  assert.ok(!check(recs, { O2: 0.5 }, {}).ok);     // không có tín hiệu
  assert.ok(check(recs, { RPM: 1530 }, { RPM: 100 }).ok);   // dung sai tự đặt
  const win = check(recs, { RPM: 1480 }, { RPM: 5 }, { toS: 0.45 });   // chỉ nửa đầu vết
  assert.ok(win.ok, formatCheck(win));
});

test('calibrate: tìm đúng byte, hệ số và bias từ chuỗi tham chiếu', () => {
  // ECT thô ở d[3]: ref = raw - 40; RPM ở d[0..1]: ref = raw × 1
  const recs = [LAY];
  const rows = [];
  for (let i = 0; i < 40; i++) {
    const w = 2000 + i * 500, raw = 60 + i, rpm = 900 + ((i * i * 53) % 4100), tps = (i * 29) % 200;   // các đại lượng KHÔNG cùng biến thiên
    recs.push(val(w, mkp(rpm, tps, raw, 128), { ECT: [raw - 40, 'K'] }, { w }));
    rows.push({ t_s: (w - 2000) / 1000 + 0.2, ECT: raw - 40, RPM: rpm });
  }
  const c = calibrate(recs, rows, 'ect');
  assert.equal(c.candidates[0].off, 3);
  assert.equal(c.candidates[0].len, 1);
  assert.ok(Math.abs(c.candidates[0].scale - 1) < 1e-9 && Math.abs(c.candidates[0].bias + 40) < 1e-6);
  assert.ok(c.candidates[0].r2 > 0.9999);
  assert.deepEqual(c.current, { off: 3, len: 1, scale: 1, bias: -40 });
  const r = calibrate(recs, rows, 'rpm');
  assert.equal(r.candidates[0].off, 0);
  assert.equal(r.candidates[0].len, 2);
  assert.ok(!c.ambiguous);
  assert.throws(() => calibrate(recs, rows.map((x) => ({ ...x, ECT: 50 })), 'ect'), /gần như không đổi/);
  // mọi thứ cùng tăng tuyến tính: không thể biết byte nào là của ECT → phải cảnh báo
  const lin = [LAY];
  for (let i = 0; i < 40; i++) lin.push(val(2000 + i * 500, mkp(900 + i * 10, 50 + i, 60 + i, 128), {}, { w: 2000 + i * 500 }));
  assert.ok(calibrate(lin, rows, 'ect').ambiguous);
  assert.throws(() => calibrate(recs, [{ t_s: 1, ECT: 1 }], 'ect'), /ít nhất 3/);
  assert.throws(() => calibrate(recs, rows.map((x) => ({ ...x, t_s: x.t_s + 900 })), 'ect'), /Chỉ ghép được/);
});

test('parseRefCsv: tiêu đề, chú thích, tên tín hiệu', () => {
  const r = parseRefCsv('# máy chẩn đoán\nt_s, rpm, Temp\n1,1200,60\n2,1300,\n');
  assert.deepEqual(r, [{ t_s: 1, RPM: 1200, ECT: 60 }, { t_s: 2, RPM: 1300 }]);
  assert.throws(() => parseRefCsv('rpm\n1\n'), /t_s/);
  assert.throws(() => parseRefCsv('t_s,rpm\n'), /dòng tiêu đề/);
});

test('liveLine: mọi loại bản ghi đều in được', () => {
  for (const r of synth(2)) assert.ok(liveLine(r).length > 0);
  assert.match(liveLine({ k: 'drop', n: 3 }), /MẤT 3/);
  assert.match(liveLine({ k: 'pulse', t: 5, lo: 70, hi: 120 }), /XUNG/);
  assert.deepEqual(hexBytes('0A ff'), [10, 255]);
});
