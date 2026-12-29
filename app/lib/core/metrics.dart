// Mô tả từng chỉ số: tên, đơn vị, thang đo, ngưỡng. Khớp web/js/core/metrics.js (ngưỡng ECT khớp firmware 105/115).
import 'package:flutter/material.dart';

enum Level { none, ok, warn, bad }

class Metric {
  const Metric(this.id, this.name, this.unit, this.min, this.max, this.dec, this.icon,
      {this.redFrom, this.warnFrom, this.badFrom, this.warnBelow, this.badBelow});
  final String id, name, unit;
  final double min, max;
  final int dec;
  final IconData icon;
  final double? redFrom, warnFrom, badFrom, warnBelow, badBelow;

  Level level(num? v) {
    if (v == null || v.isNaN) return Level.none;
    if (badFrom != null && v >= badFrom!) return Level.bad;
    if (warnFrom != null && v >= warnFrom!) return Level.warn;
    if (badBelow != null && v < badBelow!) return Level.bad;
    if (warnBelow != null && v < warnBelow!) return Level.warn;
    if (id == 'dtc' && v > 0) return Level.bad;
    return Level.ok;
  }

  String fmt(num? v) => (v == null || v.isNaN) ? '--' : v.toStringAsFixed(dec);

  /// Các ngưỡng đang dùng, để hiện trong bảng giải thích.
  List<String> get limitTexts => [
        if (warnBelow != null) 'cảnh báo khi dưới ${warnBelow!.toStringAsFixed(dec)} $unit',
        if (badBelow != null) 'nguy hiểm khi dưới ${badBelow!.toStringAsFixed(dec)} $unit',
        if (warnFrom != null) 'cảnh báo từ ${warnFrom!.toStringAsFixed(dec)} $unit',
        if (badFrom != null) 'nguy hiểm từ ${badFrom!.toStringAsFixed(dec)} $unit',
      ];
}

const metrics = <String, Metric>{
  'rpm': Metric('rpm', 'Vòng tua', 'vòng/phút', 0, 10000, 0, Icons.speed, redFrom: 8500),
  'ect': Metric('ect', 'Nhiệt độ động cơ', '°C', 0, 150, 0, Icons.thermostat, warnFrom: 105, badFrom: 115),
  'iat': Metric('iat', 'Nhiệt độ khí nạp', '°C', -20, 100, 0, Icons.air),
  'tps': Metric('tps', 'Bướm ga', '%', 0, 100, 0, Icons.tune),
  'map': Metric('map', 'Áp suất đường nạp', 'kPa', 0, 110, 0, Icons.compress),
  'o2': Metric('o2', 'Cảm biến oxy', 'V', 0, 1.2, 2, Icons.graphic_eq),
  'batt': Metric('batt', 'Điện áp ắc-quy', 'V', 9, 16, 1, Icons.battery_charging_full, warnBelow: 12.0, badBelow: 11.0),
  'speed': Metric('speed', 'Tốc độ xe', 'km/h', 0, 200, 0, Icons.speed),
  'inj': Metric('inj', 'Thời gian phun', 'ms', 0, 10, 1, Icons.water_drop),
  'ign': Metric('ign', 'Góc đánh lửa sớm', '°', 0, 50, 0, Icons.bolt),
  'dtc': Metric('dtc', 'Số mã lỗi', '', 0, 10, 0, Icons.warning_amber),
};

Metric metricOf(String id) => metrics[id] ?? Metric(id, id.toUpperCase(), '', 0, 100, 1, Icons.show_chart);

/// Các ô hiển thị dưới đồng hồ (thứ tự mặc định như web).
const tileIds = ['ect', 'batt', 'tps', 'map', 'iat', 'o2', 'inj', 'ign'];
