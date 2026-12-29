import 'dart:async';
import 'package:flutter/material.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';
import '../ble/device_link.dart';
import '../ble/nus.dart';

/// Màn quét: liệt kê thiết bị có dịch vụ NUS gần đây.
class ScanPage extends StatefulWidget {
  const ScanPage({super.key});
  @override
  State<ScanPage> createState() => _ScanPageState();
}

class _ScanPageState extends State<ScanPage> {
  List<ScanResult> _results = [];
  StreamSubscription<List<ScanResult>>? _sub;
  String _msg = '';

  @override
  void initState() {
    super.initState();
    _sub = FlutterBluePlus.scanResults.listen((r) => setState(() => _results = r));
  }

  Future<void> _scan() async {
    setState(() => _msg = '');
    try {
      await FlutterBluePlus.startScan(
        withServices: [Guid(nusService)],
        timeout: const Duration(seconds: 8),
      );
    } catch (e) {
      setState(() => _msg = 'Không quét được: $e');
    }
  }

  @override
  void dispose() {
    _sub?.cancel();
    FlutterBluePlus.stopScan();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) => Scaffold(
        appBar: AppBar(title: const Text('OCDDOS')),
        body: Column(children: [
          if (_msg.isNotEmpty) Padding(padding: const EdgeInsets.all(12), child: Text(_msg)),
          Expanded(
            child: _results.isEmpty
                ? const Center(child: Text('Bấm "Quét" để tìm thiết bị gần đây'))
                : ListView(children: [
                    for (final r in _results)
                      ListTile(
                        title: Text(r.device.platformName.isEmpty ? '(không tên)' : r.device.platformName),
                        subtitle: Text('${r.device.remoteId}   ${r.rssi} dBm'),
                        onTap: () => Navigator.push(
                          context,
                          MaterialPageRoute(builder: (_) => LogPage(device: r.device)),
                        ),
                      ),
                  ]),
          ),
        ]),
        floatingActionButton: FloatingActionButton.extended(
          onPressed: _scan,
          icon: const Icon(Icons.bluetooth_searching),
          label: const Text('Quét'),
        ),
      );
}

/// Màn nhật ký thô: kết nối và hiện mọi gói nhận được (chưa giải mã, chưa có dẫn đường).
class LogPage extends StatefulWidget {
  const LogPage({super.key, required this.device});
  final BluetoothDevice device;
  @override
  State<LogPage> createState() => _LogPageState();
}

class _LogPageState extends State<LogPage> {
  late final DeviceLink _link = DeviceLink(widget.device);
  final List<String> _lines = [];
  StreamSubscription<List<int>>? _sub;
  String _status = 'Đang kết nối…';

  @override
  void initState() {
    super.initState();
    _connect();
  }

  Future<void> _connect() async {
    try {
      await _link.open();
      _sub = _link.onData.listen((d) => setState(() {
            _lines.add(describeBytes(d));
            if (_lines.length > 500) _lines.removeAt(0);
          }));
      setState(() => _status = 'Đã kết nối');
    } catch (e) {
      setState(() => _status = 'Lỗi: $e');
    }
  }

  @override
  void dispose() {
    _sub?.cancel();
    _link.close();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) => Scaffold(
        appBar: AppBar(title: Text(widget.device.platformName)),
        body: Column(children: [
          Padding(padding: const EdgeInsets.all(12), child: Text(_status)),
          Expanded(
            child: ListView.builder(
              itemCount: _lines.length,
              itemBuilder: (_, i) => Padding(
                padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 2),
                child: Text(_lines[i], style: const TextStyle(fontFamily: 'monospace', fontSize: 12)),
              ),
            ),
          ),
        ]),
      );
}
