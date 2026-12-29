import 'dart:async';
import 'dart:convert';
import 'link_source.dart';
import 'protocol.dart';

/// Thiết bị GIẢ nói giao thức v1: để làm giao diện và logic khi chưa có thiết bị/xe.
/// Dữ liệu là mô phỏng (hello.sim = true), app phải hiện rõ "không phải xe thật".
class SimSource implements LinkSource {
  SimSource({this.hz = 10, this.chunk = 20});
  final int hz;
  final int chunk; // cắt gói như BLE thật để thử bộ ghép dòng
  final _out = StreamController<List<int>>.broadcast();
  final _dec = LineJsonDecoder();
  Timer? _timer;
  int _n = 0;
  static const metrics = ['rpm', 'ect', 'iat', 'tps', 'map', 'o2', 'batt', 'speed', 'inj', 'ign', 'dtc'];

  @override
  Stream<List<int>> get onData => _out.stream;

  void _emit(Map<String, dynamic> m) {
    final b = utf8.encode('${jsonEncode(m)}\n');
    for (var i = 0; i < b.length; i += chunk) {
      _out.add(b.sublist(i, i + chunk > b.length ? b.length : i + chunk));
    }
  }

  @override
  Future<void> open() async {}

  @override
  Future<void> write(List<int> bytes) async {
    for (final m in _dec.push(bytes)) {
      switch (m['t']) {
        case 'hi':
          _emit({'t': 'hello', 'proto': 1, 'dev': 'MotoECU-SIM', 'fw': 'sim', 'codec': 'jsonl', 'sim': true,
                 'metrics': metrics, 'caps': ['live', 'link', 'dtc'], 'hz_max': 20});
        case 'sub':
          _timer?.cancel();
          _timer = Timer.periodic(Duration(milliseconds: 1000 ~/ hz), (_) => _live());
        case 'ping':
          _emit({'t': 'pong', 'id': m['id']});
        case 'cmd':
          if (!allowedCommands.contains(m['c'])) {
            _emit({'t': 'err', 'code': 'cmd_denied', 'msg': 'Lệnh không được phép: ${m['c']}'});
          }
      }
    }
  }

  void _live() {
    _n++;
    final t = _n / hz;
    final rpm = 1700 + 300 * (1 + _sin(t / 2));
    _emit({'t': 'live', 'ts': _n * 1000 ~/ hz, 'n': _n,
           'v': [rpm.round(), 60 + (t / 4).clamp(0, 30), 31, 3, 34, 0.45, 13.7, (rpm / 100).round(), 1.4, 10, 0],
           'ok': 0x7ff, 'cand': 0});
  }

  double _sin(double x) {
    // sin xấp xỉ, đủ cho dữ liệu giả; tránh phụ thuộc dart:math trong ví dụ nhỏ
    final y = x - (x / 6.283185307).floorToDouble() * 6.283185307;
    final z = y > 3.141592653 ? y - 6.283185307 : y;
    return z - z * z * z / 6 + z * z * z * z * z / 120;
  }

  @override
  Future<void> close() async {
    _timer?.cancel();
    await _out.close();
  }
}
