import 'dart:async';
import 'dart:convert';
import 'package:flutter/foundation.dart';
import '../widgets/common.dart';
import '../widgets/top_bar.dart';
import 'link_source.dart';
import 'protocol.dart';

/// Giữ một kết nối (thiết bị thật hoặc giả), làm bắt tay `hi → hello → sub`, và đưa số liệu cho giao diện.
class VehicleController extends ChangeNotifier {
  LinkSource? _src;
  StreamSubscription<List<int>>? _sub;
  final _dec = LineJsonDecoder();
  List<String> metrics = const [];
  LiveFrame? live;
  bool sim = false;
  bool connected = false;
  DateTime? _lastLive;
  bool _disposed = false;

  static const historySeconds = 30;
  final Map<String, List<(DateTime, double)>> _hist = {};
  final Map<String, (double, double)> _range = {};

  /// Chỉ số `name` trong khung live mới nhất; null nếu không hợp lệ.
  num? value(String name) => _frameValue(name)?.$1;
  bool candidate(String name) => _frameValue(name)?.$2 ?? false;

  /// 30 giây gần nhất của chỉ số (cho biểu đồ nhỏ).
  List<double> history(String name) => [for (final p in _hist[name] ?? const []) p.$2];
  (double, double)? range(String name) => _range[name];

  (num, bool)? _frameValue(String name) {
    final f = live;
    final i = metrics.indexOf(name);
    if (f == null || i < 0 || i >= f.values.length || !f.valid(i)) return null;
    return (f.values[i], f.candidate(i));
  }

  AppStatus get status => AppStatus(
        device: connected ? LinkState.ok : LinkState.off,
        ecu: live == null ? LinkState.off : (live!.ok == 0 ? LinkState.warn : LinkState.ok),
        gps: LinkState.off,
        sim: sim,
      );

  Future<void> start(LinkSource src, {required bool isSim}) async {
    await stop();
    _src = src;
    sim = isSim;
    await src.open();
    _sub = src.onData.listen(_onData);
    connected = true;
    notifyListeners();
    await src.write(utf8.encode(encodeMsg({'t': 'hi', 'proto': 1, 'client': 'app/0.1'})));
  }

  void _onData(List<int> bytes) {
    for (final m in _dec.push(bytes)) {
      switch (m['t']) {
        case 'hello':
          metrics = (m['metrics'] as List).cast<String>();
          sim = m['sim'] == true;
          _src?.write(utf8.encode(encodeMsg({'t': 'sub', 'hz': 10, 'what': ['live', 'link', 'dtc']})));
        case 'live':
          live = LiveFrame.fromJson(m);
          _lastLive = DateTime.now();
          _record();
      }
    }
    if (!_disposed) notifyListeners();
  }

  void _record() {
    final f = live, now = _lastLive;
    if (f == null || now == null) return;
    for (var i = 0; i < metrics.length && i < f.values.length; i++) {
      if (!f.valid(i)) continue;
      final id = metrics[i], v = f.values[i].toDouble();
      final h = _hist.putIfAbsent(id, () => []);
      h.add((now, v));
      while (h.isNotEmpty && now.difference(h.first.$1).inSeconds >= historySeconds) {
        h.removeAt(0);
      }
      final r = _range[id];
      _range[id] = r == null ? (v, v) : (v < r.$1 ? v : r.$1, v > r.$2 ? v : r.$2);
    }
  }

  bool get stale => _lastLive == null || DateTime.now().difference(_lastLive!) > const Duration(seconds: 3);

  Future<void> stop() async {
    final sub = _sub, src = _src;
    _sub = null;
    _src = null;
    connected = false;
    live = null;
    sim = false;
    metrics = const [];
    _hist.clear();
    _range.clear();
    if (!_disposed) notifyListeners(); // giao diện đổi ngay, dọn kết nối làm sau
    await sub?.cancel();
    await src?.close();
  }

  @override
  void dispose() {
    _disposed = true;
    stop();
    super.dispose();
  }
}
