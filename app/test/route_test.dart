import 'dart:convert';
import 'dart:math' as math;
import 'dart:typed_data';
import 'package:flutter_test/flutter_test.dart';
import 'package:http/http.dart' as http;
import 'package:http/testing.dart';
import 'package:latlong2/latlong.dart';
import 'package:ocddos_app/map/route.dart';
import 'package:ocddos_app/map/services.dart';

String osrmJson(List<List<double>> coords, List<Map<String, dynamic>> steps) => jsonEncode({
      'code': 'Ok',
      'routes': [
        {
          'distance': 1234.5,
          'duration': 321.0,
          'geometry': {'coordinates': coords},
          'legs': [
            {'steps': steps}
          ],
        }
      ]
    });

Map<String, dynamic> step(String type, String? mod, double lon, double lat, String name, double d) => {
      'maneuver': {'type': type, 'modifier': ?mod, 'location': [lon, lat]},
      'name': name,
      'distance': d,
    };

/// Đường giả: ~10 km chạy về phía đông-bắc, nhiều điểm nhiễu nhỏ như dữ liệu thật.
RoutePlan longRoute() {
  final rnd = math.Random(7);
  final pts = <LatLng>[];
  for (var i = 0; i < 2500; i++) {
    final t = i / 2499;
    pts.add(LatLng(21.0 + 0.06 * t + (rnd.nextDouble() - .5) * 2e-6 + 0.01 * math.sin(t * 9) * 0.1, 105.8 + 0.07 * t + (rnd.nextDouble() - .5) * 2e-6));
  }
  return RoutePlan(pts, 10000, 900, [
    const Maneuver(0, TurnKind.depart, 'Phố Huế', 100),
    const Maneuver(800, TurnKind.left, 'Đường Láng', 500),
    const Maneuver(1700, TurnKind.right, 'Phố Tây Sơn có tên rất dài đến mức phải cắt bớt', 500),
    const Maneuver(2499, TurnKind.arrive, '', 0),
  ]);
}

void main() {
  test('parseOsrm: điểm, ngã rẽ, khoảng cách', () {
    final plan = parseOsrm(osrmJson([
      [105.80, 21.00], [105.81, 21.00], [105.81, 21.01]
    ], [
      step('depart', null, 105.80, 21.00, 'A', 1000),
      step('turn', 'left', 105.81, 21.00, 'B', 1100),
      step('arrive', null, 105.81, 21.01, '', 0),
    ]));
    expect(plan.points.length, 3);
    expect(plan.points[1].longitude, 105.81);
    expect(plan.maneuvers.map((m) => m.kind), [TurnKind.depart, TurnKind.left, TurnKind.arrive]);
    expect(plan.maneuvers.map((m) => m.index), [0, 1, 2]);
    expect(plan.distanceM, 1234.5);
    expect(plan.maneuvers[1].text, 'Rẽ trái');
  });

  test('parseOsrm: không có đường → FormatException có lý do', () {
    expect(() => parseOsrm('{"code":"NoRoute","routes":[]}'), throwsA(isA<FormatException>().having((e) => e.message, 'message', contains('NoRoute'))));
    expect(() => parseOsrm('khong phai json'), throwsFormatException);
  });

  test('simplify: giữ điểm bắt buộc, sai lệch không quá epsilon', () {
    final plan = longRoute();
    final keep = {for (final m in plan.maneuvers) m.index};
    final idx = simplify(plan.points, 8, keep: keep);
    expect(idx.first, 0);
    expect(idx.last, plan.points.length - 1);
    expect(idx, containsAll(keep));
    expect(idx.length, lessThan(plan.points.length ~/ 5));
    // mọi điểm gốc cách đường đã đơn giản hóa tối đa ~epsilon
    for (var i = 0; i < plan.points.length; i += 7) {
      var best = double.infinity;
      for (var k = 0; k + 1 < idx.length; k++) {
        if (i >= idx[k] && i <= idx[k + 1]) {
          best = math.min(best, const Distance().distance(plan.points[i], _closest(plan.points[idx[k]], plan.points[idx[k + 1]], plan.points[i])));
        }
      }
      expect(best, lessThan(9));
    }
  });

  test('encodeRoute/decodeRoute: vòng khứ hồi, gói nhỏ, tên UTF-8 không bị cắt hỏng', () {
    final plan = longRoute();
    final bytes = encodeRoute(plan);
    expect(bytes.length, lessThan(3000)); // tuyến ~10 km: vài KB (docs/21)
    final r = decodeRoute(bytes);
    expect(r.points.first.latitude, closeTo(plan.points.first.latitude, 1e-5));
    expect(r.points.last.longitude, closeTo(plan.points.last.longitude, 1e-5));
    expect(r.maneuvers.map((m) => m.kind), [TurnKind.depart, TurnKind.left, TurnKind.right, TurnKind.arrive]);
    expect(r.maneuvers[0].name, 'Phố Huế');
    final longName = r.maneuvers[2].name;
    expect(utf8.encode(longName).length, lessThanOrEqualTo(maxNameBytes));
    expect(longName, startsWith('Phố Tây Sơn'));
    expect(longName.contains('\uFFFD'), isFalse);
    // ngã rẽ nằm đúng vị trí trên tuyến đã nén
    for (final m in r.maneuvers) {
      expect(m.index, lessThan(r.points.length));
    }
  });

  test('decodeRoute: sai CRC, sai đầu, cụt → FormatException', () {
    final bytes = encodeRoute(longRoute());
    final bad = Uint8List.fromList(bytes)..[10] ^= 0xFF;
    expect(() => decodeRoute(bad), throwsFormatException);
    expect(() => decodeRoute(Uint8List.fromList([1, 2, 3])), throwsFormatException);
    expect(() => decodeRoute(Uint8List.fromList(bytes.sublist(0, 6))), throwsFormatException);
  });

  test('encodeRoute: đoạn dài hơn 16 bit được chèn điểm giữa', () {
    final plan = RoutePlan(const [LatLng(10, 100), LatLng(14, 104)], 600000, 36000, const [Maneuver(0, TurnKind.depart, '', 0), Maneuver(1, TurnKind.arrive, '', 0)]);
    final r = decodeRoute(encodeRoute(plan));
    expect(r.points.length, greaterThan(2));
    expect(r.points.last.latitude, closeTo(14, 1e-4));
  });

  test('MapServices: tìm địa điểm và tính tuyến, có User-Agent', () async {
    final seen = <http.BaseRequest>[];
    final svc = MapServices(client: MockClient((req) async {
      seen.add(req);
      if (req.url.path == '/search') {
        return http.Response(jsonEncode([{'display_name': 'Hồ Gươm, Hà Nội', 'lat': '21.0285', 'lon': '105.8522'}]), 200, headers: {'content-type': 'application/json; charset=utf-8'});
      }
      return http.Response(osrmJson([[105.80, 21.00], [105.81, 21.01]], [step('depart', null, 105.80, 21.00, 'A', 1), step('arrive', null, 105.81, 21.01, '', 0)]), 200);
    }));
    expect(await svc.search('ab'), isEmpty); // quá ngắn: không gọi mạng
    expect(seen, isEmpty);
    final places = await svc.search('Hồ Gươm');
    expect(places.single.name, contains('Hồ Gươm'));
    expect(places.single.pos.latitude, 21.0285);
    final plan = await svc.route(const LatLng(21.0, 105.8), places.single.pos);
    expect(plan.points.length, 2);
    expect(seen.every((r) => r.headers['User-Agent'] == userAgent), isTrue);
    expect(seen.last.url.path, contains('105.8,21.0;105.8522,21.0285'));
  });

  test('MapServices: máy chủ lỗi → ngoại lệ rõ ràng', () async {
    final svc = MapServices(client: MockClient((_) async => http.Response('', 503)));
    expect(() => svc.search('Hà Nội'), throwsA(isA<Exception>()));
    expect(() => svc.route(const LatLng(0, 0), const LatLng(1, 1)), throwsA(isA<Exception>()));
  });
}

LatLng _closest(LatLng a, LatLng b, LatLng p) {
  final k = math.cos(a.latitudeInRad);
  final ax = a.longitude * k, ay = a.latitude, bx = b.longitude * k, by = b.latitude, px = p.longitude * k, py = p.latitude;
  final dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
  final t = l2 == 0 ? 0.0 : (((px - ax) * dx + (py - ay) * dy) / l2).clamp(0.0, 1.0);
  return LatLng(ay + t * dy, (ax + t * dx) / k);
}
