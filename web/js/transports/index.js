// index.js - đăng ký các đường truyền. Thêm đường mới: import lớp rồi gọi registerTransport(Lop).
import { WebSerialTransport } from './webserial.js';
import { WebBluetoothTransport } from './webbluetooth.js';
import { WebSocketTransport } from './websocket.js';
import { WebUsbTransport } from './webusb.js';
import { SimTransport } from './sim.js';
import { MidiTransport } from './midi.js';
import { ReplayTransport } from './replay.js';

const registry = [];
export function registerTransport(cls) { if (!registry.includes(cls)) registry.push(cls); }
export function transports() { return registry.slice(); }
export function transportById(id) { return registry.find((c) => c.id === id); }

// Thứ tự = thứ tự hiện trên màn hình Kết nối.
[WebSerialTransport, WebBluetoothTransport, WebSocketTransport, WebUsbTransport, MidiTransport, SimTransport, ReplayTransport].forEach(registerTransport);
