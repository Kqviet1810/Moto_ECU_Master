// e2e_link.mjs - đầu cuối: mã trang web (Session, Store) nói chuyện với mã giao thức của FIRMWARE chạy trên PC.
// Chạy: make -C tools/pc_tests build/device_native && node tools/web_tests/e2e_link.mjs
import assert from 'node:assert/strict';
import { Session } from '../../web/js/core/session.js';
import { Store } from '../../web/js/store/store.js';
import { Transport } from '../../web/js/transports/base.js';
import { available, startDevice } from './native.mjs';

if (!available()) { console.log('Chưa dựng device_native: make -C tools/pc_tests build/device_native'); process.exit(process.env.CI ? 1 : 0); }

const mem = () => { const m = new Map(); return { getItem: (k) => m.get(k) ?? null, setItem: (k, v) => m.set(k, String(v)), removeItem: (k) => m.delete(k) }; };
const wait = (ms) => new Promise((r) => setTimeout(r, ms));
const until = async (fn, ms = 8000, what = '') => { const t = Date.now(); while (!fn()) { if (Date.now() - t > ms) throw new Error('hết giờ chờ ' + what); await wait(10); } };

let flags = [];
class NativeTransport extends Transport {
  static id = 'serial';
  async open() {
    this.proc = startDevice(['link', ...flags]);
    this.proc.stdout.on('data', (d) => this.emit('data', new Uint8Array(d)));
    this.proc.stdin.on('error', () => { });
    this.opened = true; this.name = 'thiết bị C++';
  }
  async write(b) { this.proc.stdin.write(Buffer.from(b)); }
  async close() { this.opened = false; this.proc.kill(); }
}

async function start(extra, opts = {}, storage = mem()) {
  flags = extra;
  const s = new Session(), st = new Store(), errs = [];
  s.storage = storage;
  st.attach(s);
  s.on('err', (e) => errs.push(e.code));
  await s.connect(NativeTransport, opts);
  await until(() => s.state === 'ready', 15000, 'hello');
  return { s, st, errs, storage };
}

let pass = 0, fail = 0;
async function test(name, fn) {
  try { await fn(); pass++; console.log('  ok   ' + name); }
  catch (e) { fail++; console.log('  LỖI  ' + name + '\n       ' + (e.stack || e)); }
}

await test('máy chưa ghép: xem được, không gửi lệnh được; nhập mã thì được', async () => {
  const { s, st, errs, storage } = await start([]);
  assert.equal(s.authed, false);
  assert.equal(st.hello.name, 'MotoECU-PC01');
  s.command('ecu_connect', { backend: 'sim' });
  await until(() => errs.includes('need_key'), 4000, 'need_key');
  assert.equal(st.link.state, 'idle');
  s.enterKey('WRONG999');
  await until(() => errs.includes('bad_key'), 4000, 'bad_key');
  s.enterKey('test2345');
  await until(() => s.authed, 4000, 'auth');
  assert.ok(storage.getItem('moto.devices').includes('TEST2345'));        // được nhớ cho lần sau
  assert.ok(!st.exportJsonl().includes('TEST2345'));                      // nhưng không lọt vào tệp xuất
  s.command('ecu_connect', { backend: 'sim' });
  await until(() => st.link?.state === 'connected', 15000, 'connected');
  await s.disconnect();
});

await test('đã lưu mã: lần sau tự có quyền', async () => {
  const storage = mem();
  storage.setItem('moto.devices', JSON.stringify([{ name: 'MotoECU-PC01', key: 'TEST2345' }]));
  const { s } = await start([], {}, storage);
  assert.equal(s.authed, true);
  await s.disconnect();
});

for (const codec of ['bin1', 'jsonl']) {
  await test(`số liệu qua ${codec}: đúng giá trị, đủ nhịp, có số đo trễ`, async () => {
    flags = ['--trusted'];
    const s = new Session(), st = new Store();
    s.storage = mem(); st.attach(s); s.codecPref = codec; s.hz = 20;
    await s.connect(NativeTransport);
    await until(() => s.state === 'ready', 15000, 'hello');
    s.command('ecu_connect', { backend: 'sim' });
    await until(() => st.link?.state === 'connected', 15000, 'connected');
    assert.equal(st.link.sim, true);
    assert.match(st.link.ecm, /^([0-9A-F]{2} ){4}[0-9A-F]{2}$/);
    await until(() => st.latest.rpm?.ok, 4000, 'rpm');
    assert.ok(st.latest.rpm.v > 1000 && st.latest.rpm.v < 9000, 'rpm ' + st.latest.rpm.v);
    assert.ok(st.latest.batt.v > 12 && st.latest.batt.v < 15, 'batt ' + st.latest.batt.v);
    assert.ok(st.latest.ect.v >= 59 && st.latest.ect.v <= 81, 'ect ' + st.latest.ect.v);
    s.meter.reset(); s._ping();
    await wait(2500);
    const m = s.meter.summary();
    console.log(`       ${codec}: ${m.hz.toFixed(1)} Hz, ${m.frame.toFixed(0)} byte/khung, rtt ${m.rtt?.toFixed(1)} ms, trễ ${m.delay?.toFixed(1)} ms (trên PC, không phải phần cứng)`);
    assert.ok(m.hz > 9, 'nhịp ' + m.hz);
    assert.ok(codec === 'bin1' ? m.frame < 45 : m.frame > 90, 'cỡ khung ' + m.frame);
    s.command('dtc_read');
    await until(() => st.dtc?.read === true, 4000, 'dtc');
    s.command('ecu_disconnect');
    await until(() => st.link.state === 'idle', 4000, 'idle');
    await s.disconnect();
  });
}

await test('cấu hình thiết bị: đọc, đổi, từ chối mật khẩu ngắn', async () => {
  const { s, errs } = await start(['--trusted']);
  let cfg = null;
  s.on('cfg', (c) => { cfg = c; });
  s.getConfig();
  await until(() => cfg, 4000, 'cfg');
  assert.equal(cfg.ap_ssid, 'MotoECU-PC01'); assert.equal(cfg.key, 'TEST2345');
  cfg = null;
  s.setConfig({ wifi: 'sta', ssid: 'Nhà "tôi"', pass: 'matkhau123', ble: false, usb: 'net' });
  await until(() => cfg, 4000, 'cfg2');
  assert.deepEqual([cfg.wifi, cfg.ssid, cfg.pass_set, cfg.ble, cfg.usb, cfg.reboot_needed], ['sta', 'Nhà "tôi"', true, false, 'net', true]);
  assert.ok(!JSON.stringify(cfg).includes('matkhau123'));
  s.setConfig({ pass: '123' });
  await until(() => errs.includes('cfg_bad'), 4000, 'cfg_bad');
  await s.disconnect();
});

console.log(`\n${pass} đạt, ${fail} lỗi`);
process.exit(fail ? 1 : 0);
