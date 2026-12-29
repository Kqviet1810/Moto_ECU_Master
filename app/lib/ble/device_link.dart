import 'dart:async';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';
import 'link_source.dart';
import 'nus.dart';

/// Kết nối một thiết bị OCDDOS qua BLE NUS. Chỉ nhận (notify) và ghi gói do lớp trên đưa vào.
class DeviceLink implements LinkSource {
  DeviceLink(this.device);
  final BluetoothDevice device;
  BluetoothCharacteristic? _rx;
  StreamSubscription<List<int>>? _sub;
  final _data = StreamController<List<int>>.broadcast();
  @override
  Stream<List<int>> get onData => _data.stream;

  @override
  Future<void> open() async {
    await device.connect(timeout: const Duration(seconds: 15));
    final services = await device.discoverServices();
    final svc = services.firstWhere(
      (s) => s.uuid == Guid(nusService),
      orElse: () => throw StateError('Thiết bị không có dịch vụ NUS'),
    );
    final tx = svc.characteristics.firstWhere((c) => c.uuid == Guid(nusTx));
    _rx = svc.characteristics.firstWhere((c) => c.uuid == Guid(nusRx));
    await tx.setNotifyValue(true);
    _sub = tx.lastValueStream.listen(_data.add);
  }

  @override
  Future<void> write(List<int> bytes) async {
    final rx = _rx;
    if (rx == null) throw StateError('Chưa kết nối');
    final mtuChunk = (device.mtuNow - 3).clamp(20, 244);
    for (final part in chunkBytes(bytes, chunk: mtuChunk)) {
      await rx.write(part, withoutResponse: true);
    }
  }

  @override
  Future<void> close() async {
    await _sub?.cancel();
    await device.disconnect();
  }
}
