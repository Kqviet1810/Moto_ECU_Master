// pair.js - trang mở ra sau khi quét mã QR (#/pair/...): nhớ thiết bị và đưa đúng nút nối cho máy đang dùng.
import { h, fill, icon, badge } from './dom.js';
import { parsePairing, savedDevices, saveDevice, forgetDevice } from '../core/pairing.js';
import { transportById } from '../transports/index.js';
import { openScanner, canUseCamera } from './scan.js';

export const DEVICE_HOSTED = typeof document !== 'undefined' && !!document.querySelector('meta[name="moto-device"]');

// Mở trang ghép nối từ một chuỗi vừa quét/dán. Trả false nếu không phải mã của thiết bị.
export function handleScanned(ctx, text) {
  const info = parsePairing(text);
  if (!info) {
    ctx.toast(/^WIFI:/.test(text) ? 'Đây là mã vào WiFi: quét bằng máy ảnh của điện thoại, rồi quét mã thứ hai.' : 'Không phải mã ghép nối của Moto ECU', true);
    return false;
  }
  remember(info);
  ctx.go('pair/' + encodeURIComponent(info.name));
  return true;
}
const remember = (info) => saveDevice(info);

export const isIos = () => /iPad|iPhone|iPod/.test(navigator.userAgent) || (navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1);

export const pairPage = {
  id: 'pair', label: 'Ghép nối', hidden: true,
  mount(root, ctx) {
    const { session } = ctx;
    const wrap = h('div', { class: 'wrap narrow stack' });
    root.append(wrap);

    // Mã QR mở thẳng "#/pair/n=..&k=..": đọc, nhớ, rồi xóa mã khỏi thanh địa chỉ (không để lại trong lịch sử).
    let name = ctx.args[0] || '';
    const fromUrl = parsePairing(location.hash);
    if (fromUrl) {
      remember(fromUrl);
      name = fromUrl.name;
      history.replaceState(null, '', location.pathname + location.search + '#/pair/' + encodeURIComponent(name));
    }

    const connect = (id, dev, extra = {}) => ctx.connect(transportById(id), { key: dev.key, ...extra });
    const way = (id, dev, label, note, primary, extra) => {
      const T = transportById(id), sup = T?.supported();
      if (!sup?.ok) return null;
      return h('button', { class: 'btn block way' + (primary ? ' primary' : ''), onclick: () => connect(id, dev, extra) },
        icon(id === 'ble' ? 'bluetooth' : id === 'ws' ? 'wifi' : 'usb'), h('span', null, h('b', null, label), h('small', null, note)));
    };
    const copy = (label, value) => h('div', { class: 'copyrow' }, h('span', { class: 'hint' }, label), h('code', null, value),
      h('button', { class: 'btn small-btn', onclick: () => navigator.clipboard?.writeText(value).then(() => ctx.toast('Đã chép ' + label.toLowerCase())) }, 'Chép'));

    function deviceCard(dev) {
      const ready = (session.state === 'ready' || session.state === 'stalled') && session.hello?.name === dev.name;
      const card = h('div', { class: 'card stack' },
        h('div', { class: 'row' }, badge(ready ? 'check' : 'link', ready ? 'good' : ''),
          h('div', { class: 'grow' }, h('b', null, dev.name), h('div', { class: 'hint' }, ready ? 'Đang nối' : 'Đã ghép với máy này'))));
      if (ready) {
        card.append(h('button', { class: 'btn primary block', onclick: () => ctx.go('live') }, icon('gauge'), 'Xem số liệu'),
          h('button', { class: 'btn block', onclick: () => ctx.go('device') }, icon('gear'), 'Cài đặt thiết bị'));
        return card;
      }
      const ways = DEVICE_HOSTED
        ? [way('ws', dev, 'Nối ngay', 'Qua WiFi đang dùng', true, {})]
        : [way('ble', dev, 'Bluetooth', 'Không phải đổi WiFi', true, { name: dev.name }),
          way('serial', dev, 'Cáp USB', 'Ổn định nhất', false), way('webusb', dev, 'Cáp USB (Android)', 'Cắm cáp USB-C vào điện thoại', false)];
      card.append(...ways.filter(Boolean));

      if (!DEVICE_HOSTED && isIos() && !transportById('ble')?.supported().ok) {
        card.append(h('div', { class: 'notes' }, h('b', null, 'Trên iPhone / iPad'),
          h('p', { class: 'hint' }, 'Safari không có Bluetooth cho trang web. Cách dễ nhất: cài trình duyệt Bluefy từ App Store, mở trang này trong đó rồi chọn Bluetooth. Hoặc dùng WiFi của thiết bị ở dưới.')));
      }
      if (!DEVICE_HOSTED && dev.apSsid) {
        const url = `http://${dev.host || '192.168.4.1'}/#/pair/n=${dev.name}&k=${dev.key || ''}`;
        card.append(h('details', { class: 'fold' }, h('summary', null, 'Nối qua WiFi do thiết bị phát'),
          h('ol', { class: 'steps' }, h('li', null, 'Vào WiFi dưới đây (hoặc quét mã "Vào WiFi" trên màn hình thiết bị).'), h('li', null, 'Mở trang do chính thiết bị phát.')),
          copy('Tên WiFi', dev.apSsid), dev.apPass ? copy('Mật khẩu', dev.apPass) : null,
          h('a', { class: 'btn block', href: url }, icon('wifi'), 'Mở trang của thiết bị')));
      }
      return card;
    }

    function render() {
      const list = savedDevices();
      const main = list.find((d) => d.name === name) || (name ? null : list[0]);
      const others = list.filter((d) => d !== main);
      fill(wrap,
        main ? deviceCard(main) : h('div', { class: 'card empty' }, badge('link'), h('h2', { class: 'h' }, 'Chưa ghép thiết bị nào'),
          h('div', { class: 'hint' }, 'Nhấn nhanh nút nguồn trên thiết bị để hiện mã QR, rồi quét bằng máy ảnh của điện thoại.')),
        h('div', { class: 'card stack' }, h('h2', { class: 'h' }, 'Ghép thiết bị'),
          h('button', { class: 'btn primary block', onclick: () => openScanner((t) => handleScanned(ctx, t)) }, icon('file'), canUseCamera() ? 'Quét mã QR' : 'Đọc mã QR từ ảnh'),
          h('div', { class: 'field' }, h('label', null, 'Hoặc dán đường dẫn ghép nối'),
            h('input', { type: 'text', autocapitalize: 'off', spellcheck: 'false', placeholder: '.../#/pair/n=MotoECU-...',
              onchange: (e) => { if (e.target.value.trim() && handleScanned(ctx, e.target.value)) e.target.value = ''; } }))),
        others.length ? h('div', { class: 'card stack' }, h('h2', { class: 'h' }, 'Thiết bị khác đã ghép'), others.map((d) => h('div', { class: 'row' },
          h('button', { class: 'btn grow', onclick: () => ctx.go('pair/' + encodeURIComponent(d.name)) }, d.name),
          h('button', { class: 'btn danger small-btn', onclick: () => { forgetDevice(d.name); render(); } }, 'Quên')))) : null,
        main ? h('button', { class: 'btn block', onclick: () => { forgetDevice(main.name); name = ''; render(); } }, 'Quên ' + main.name) : null,
        h('div', { class: 'hint' }, 'Mã ghép nối chỉ lưu trong trình duyệt này, không gửi lên máy chủ nào.'));
    }

    render();
    const off = [session.on('state', render), session.on('hello', render)];
    return () => off.forEach((f) => f());
  },
};
