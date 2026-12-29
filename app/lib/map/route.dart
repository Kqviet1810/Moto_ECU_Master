// Tuyến đường: đọc kết quả OSRM, đơn giản hóa (Douglas-Peucker), nén gọn để đẩy sang thiết bị qua BLE.
// Thiết kế theo docs/21 mục 7: tọa độ dịch delta 16 bit + danh sách ngã rẽ, vài KB cho tuyến 10 km.
import 'dart:convert';
import 'dart:math' as math;
import 'dart:typed_data';
import 'package:latlong2/latlong.dart';

enum TurnKind { depart, straight, left, right, slightLeft, slightRight, sharpLeft, sharpRight, uturn, roundabout, arrive }

class Maneuver {
  const Maneuver(this.index, this.kind, this.name, this.distanceM);
  final int index; // chỉ số điểm trên tuyến
  final TurnKind kind;
  final String name; // tên đường sau ngã rẽ
  final double distanceM; // quãng đường của bước này

  String get text => switch (kind) {
        TurnKind.depart => 'Xuất phát',
        TurnKind.straight => 'Đi thẳng',
        TurnKind.left => 'Rẽ trái',
        TurnKind.right => 'Rẽ phải',
        TurnKind.slightLeft => 'Chếch trái',
        TurnKind.slightRight => 'Chếch phải',
        TurnKind.sharpLeft => 'Ngoặt trái',
        TurnKind.sharpRight => 'Ngoặt phải',
        TurnKind.uturn => 'Quay đầu',
        TurnKind.roundabout => 'Vào vòng xuyến',
        TurnKind.arrive => 'Đến nơi',
      };
}

class RoutePlan {
  const RoutePlan(this.points, this.distanceM, this.durationS, this.maneuvers);
  final List<LatLng> points;
  final double distanceM, durationS;
  final List<Maneuver> maneuvers;
}

TurnKind _kind(String type, String? mod) {
  if (type == 'depart') return TurnKind.depart;
  if (type == 'arrive') return TurnKind.arrive;
  if (type == 'roundabout' || type == 'rotary' || type == 'exit roundabout') return TurnKind.roundabout;
  return switch (mod) {
    'left' => TurnKind.left,
    'right' => TurnKind.right,
    'slight left' => TurnKind.slightLeft,
    'slight right' => TurnKind.slightRight,
    'sharp left' => TurnKind.sharpLeft,
    'sharp right' => TurnKind.sharpRight,
    'uturn' => TurnKind.uturn,
    _ => TurnKind.straight,
  };
}

/// Đọc phản hồi OSRM (`geometries=geojson&steps=true`). Ném FormatException nếu không có tuyến.
RoutePlan parseOsrm(String body) {
  final j = jsonDecode(body);
  if (j is! Map || j['code'] != 'Ok' || j['routes'] is! List || (j['routes'] as List).isEmpty) {
    throw FormatException('Không tìm được đường đi (${j is Map ? j['code'] : 'phản hồi lạ'})');
  }
  final r = (j['routes'] as List).first as Map;
  final pts = [for (final c in (r['geometry']['coordinates'] as List)) LatLng((c[1] as num).toDouble(), (c[0] as num).toDouble())];
  if (pts.length < 2) throw const FormatException('Tuyến quá ngắn');
  final ms = <Maneuver>[];
  for (final leg in (r['legs'] as List)) {
    for (final s in (leg['steps'] as List)) {
      final m = s['maneuver'] as Map;
      final loc = m['location'] as List;
      final at = LatLng((loc[1] as num).toDouble(), (loc[0] as num).toDouble());
      ms.add(Maneuver(_nearest(pts, at), _kind(m['type'] as String, m['modifier'] as String?), (s['name'] as String?) ?? '', (s['distance'] as num).toDouble()));
    }
  }
  return RoutePlan(pts, (r['distance'] as num).toDouble(), (r['duration'] as num).toDouble(), ms);
}

int _nearest(List<LatLng> pts, LatLng p) {
  var best = 0;
  var bd = double.infinity;
  for (var i = 0; i < pts.length; i++) {
    final d = _sq(pts[i], p);
    if (d < bd) {
      bd = d;
      best = i;
    }
  }
  return best;
}

double _sq(LatLng a, LatLng b) {
  final dy = a.latitude - b.latitude, dx = (a.longitude - b.longitude) * math.cos(a.latitudeInRad);
  return dx * dx + dy * dy;
}

/// Khoảng cách điểm p tới đoạn a–b, tính bằng mét (xấp xỉ phẳng, đủ cho vài km).
double _distToSegM(LatLng p, LatLng a, LatLng b) {
  const mPerDeg = 111320.0;
  final k = math.cos(a.latitudeInRad);
  final ax = a.longitude * k * mPerDeg, ay = a.latitude * mPerDeg;
  final bx = b.longitude * k * mPerDeg, by = b.latitude * mPerDeg;
  final px = p.longitude * k * mPerDeg, py = p.latitude * mPerDeg;
  final dx = bx - ax, dy = by - ay, len2 = dx * dx + dy * dy;
  final t = len2 == 0 ? 0.0 : (((px - ax) * dx + (py - ay) * dy) / len2).clamp(0.0, 1.0);
  final cx = ax + t * dx, cy = ay + t * dy;
  return math.sqrt((px - cx) * (px - cx) + (py - cy) * (py - cy));
}

/// Douglas-Peucker, luôn giữ các chỉ số trong `keep` (ngã rẽ, điểm đầu, điểm cuối). Trả về chỉ số được giữ, tăng dần.
List<int> simplify(List<LatLng> pts, double epsilonM, {Set<int> keep = const {}}) {
  final must = {0, pts.length - 1, ...keep.where((i) => i >= 0 && i < pts.length)}.toList()..sort();
  final out = <int>{...must};
  void dp(int lo, int hi) {
    var worst = -1;
    var wd = epsilonM;
    for (var i = lo + 1; i < hi; i++) {
      final d = _distToSegM(pts[i], pts[lo], pts[hi]);
      if (d > wd) {
        wd = d;
        worst = i;
      }
    }
    if (worst >= 0) {
      out.add(worst);
      dp(lo, worst);
      dp(worst, hi);
    }
  }

  for (var k = 0; k + 1 < must.length; k++) {
    dp(must[k], must[k + 1]);
  }
  return out.toList()..sort();
}

int _crc16(List<int> d) {
  var crc = 0xFFFF;
  for (final b in d) {
    crc ^= b << 8;
    for (var i = 0; i < 8; i++) {
      crc = (crc & 0x8000) != 0 ? ((crc << 1) ^ 0x1021) & 0xFFFF : (crc << 1) & 0xFFFF;
    }
  }
  return crc;
}

const _scale = 100000; // 1e-5 độ ≈ 1,1 m
const maxNameBytes = 24;

/// Nén tuyến: 'R1' | u16 n | i32 lat0 | i32 lon0 | (n-1)×(i16 dlat, i16 dlon) | u8 m | m×(u16 idx, u8 kind, u8 len, tên) | u16 CRC (CCITT).
/// Điểm cách nhau quá xa so với 16 bit được chèn thêm điểm giữa. Số điểm tối đa 65535.
Uint8List encodeRoute(RoutePlan plan, {double epsilonM = 8}) {
  final keepIdx = {for (final m in plan.maneuvers) m.index};
  final idx = simplify(plan.points, epsilonM, keep: keepIdx);
  // sau khi lọc, chỉ số cũ → chỉ số mới
  final pts = <LatLng>[];
  final remap = <int, int>{};
  for (final i in idx) {
    final p = plan.points[i];
    if (pts.isNotEmpty) {
      final last = pts.last;
      final steps = (math.max((p.latitude - last.latitude).abs(), (p.longitude - last.longitude).abs()) * _scale / 30000).ceil();
      for (var s = 1; s < steps; s++) {
        final t = s / steps;
        pts.add(LatLng(last.latitude + (p.latitude - last.latitude) * t, last.longitude + (p.longitude - last.longitude) * t));
      }
    }
    remap[i] = pts.length;
    pts.add(p);
  }
  if (pts.length > 65535) throw StateError('Tuyến quá dài để nén (${pts.length} điểm)');
  final ms = plan.maneuvers.take(255).toList();
  final b = BytesBuilder();
  final bd = ByteData(8);
  b.add([0x52, 0x31]);
  bd.setUint16(0, pts.length, Endian.little);
  b.add(bd.buffer.asUint8List(0, 2));
  int q(double deg) => (deg * _scale).round();
  var la = q(pts[0].latitude), lo = q(pts[0].longitude);
  bd.setInt32(0, la, Endian.little);
  bd.setInt32(4, lo, Endian.little);
  b.add(bd.buffer.asUint8List(0, 8));
  for (var i = 1; i < pts.length; i++) {
    final nla = q(pts[i].latitude), nlo = q(pts[i].longitude);
    final d = ByteData(4)..setInt16(0, nla - la, Endian.little)..setInt16(2, nlo - lo, Endian.little);
    b.add(d.buffer.asUint8List());
    la = nla;
    lo = nlo;
  }
  b.addByte(ms.length);
  for (final m in ms) {
    var name = utf8.encode(m.name);
    if (name.length > maxNameBytes) {
      name = name.sublist(0, maxNameBytes);
      while (name.isNotEmpty && (name.last & 0xC0) == 0x80) {
        name = name.sublist(0, name.length - 1); // không cắt giữa ký tự UTF-8
      }
      if (name.isNotEmpty && name.last >= 0xC0) name = name.sublist(0, name.length - 1);
    }
    final h = ByteData(4)..setUint16(0, remap[m.index] ?? 0, Endian.little)..setUint8(2, m.kind.index)..setUint8(3, name.length);
    b.add(h.buffer.asUint8List());
    b.add(name);
  }
  final body = b.toBytes();
  final crc = ByteData(2)..setUint16(0, _crc16(body), Endian.little);
  return Uint8List.fromList([...body, ...crc.buffer.asUint8List()]);
}

/// Giải nén để kiểm tra vòng khứ hồi (và để dùng trong mô phỏng phía thiết bị). Sai CRC/định dạng → FormatException.
({List<LatLng> points, List<Maneuver> maneuvers}) decodeRoute(Uint8List data) {
  if (data.length < 14 || data[0] != 0x52 || data[1] != 0x31) throw const FormatException('Không phải gói tuyến R1');
  final crc = ByteData.sublistView(data, data.length - 2).getUint16(0, Endian.little);
  if (crc != _crc16(data.sublist(0, data.length - 2))) throw const FormatException('Sai CRC');
  final d = ByteData.sublistView(data);
  var o = 2;
  final n = d.getUint16(o, Endian.little);
  o += 2;
  var la = d.getInt32(o, Endian.little), lo = d.getInt32(o + 4, Endian.little);
  o += 8;
  final pts = [LatLng(la / _scale, lo / _scale)];
  for (var i = 1; i < n; i++) {
    la += d.getInt16(o, Endian.little);
    lo += d.getInt16(o + 2, Endian.little);
    o += 4;
    pts.add(LatLng(la / _scale, lo / _scale));
  }
  final m = d.getUint8(o++);
  final ms = <Maneuver>[];
  for (var i = 0; i < m; i++) {
    final idx = d.getUint16(o, Endian.little), kind = d.getUint8(o + 2), len = d.getUint8(o + 3);
    o += 4;
    ms.add(Maneuver(idx, TurnKind.values[kind], utf8.decode(data.sublist(o, o + len), allowMalformed: true), 0));
    o += len;
  }
  return (points: pts, maneuvers: ms);
}
