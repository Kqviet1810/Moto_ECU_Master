// Dịch vụ BLE kiểu Nordic UART (NUS) trên thiết bị: cùng UUID với web/js/transports/webbluetooth.js
// và firmware net/ble_nus.cpp. App chỉ ĐỌC dữ liệu ECU qua thiết bị, không có lệnh ghi/xóa ECU.
import 'dart:typed_data';

const String nusService = '6e400001-b5a3-f393-e0a9-e50e24dcca9e';
const String nusRx = '6e400002-b5a3-f393-e0a9-e50e24dcca9e'; // app ghi vào thiết bị
const String nusTx = '6e400003-b5a3-f393-e0a9-e50e24dcca9e'; // thiết bị gửi (notify)

/// Cắt dữ liệu thành mảnh theo MTU (mặc định 20 byte như web).
List<Uint8List> chunkBytes(List<int> data, {int chunk = 20}) {
  if (chunk < 1) throw ArgumentError.value(chunk, 'chunk');
  final out = <Uint8List>[];
  for (var i = 0; i < data.length; i += chunk) {
    final end = (i + chunk < data.length) ? i + chunk : data.length;
    out.add(Uint8List.fromList(data.sublist(i, end)));
  }
  return out;
}

/// Hiển thị byte nhận được: chữ nếu toàn ký tự in được, ngược lại hex.
String describeBytes(List<int> data) {
  if (data.isEmpty) return '(rỗng)';
  final printable = data.every((b) => b == 10 || b == 13 || (b >= 32 && b < 127));
  if (printable) return String.fromCharCodes(data).trimRight();
  return data.map((b) => b.toRadixString(16).padLeft(2, '0')).join(' ');
}
