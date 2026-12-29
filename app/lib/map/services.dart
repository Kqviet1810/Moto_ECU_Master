// Tìm địa điểm (Nominatim) và tính tuyến (OSRM). Cả hai là máy chủ DEMO công cộng của cộng đồng OSM:
// chỉ để phát triển, giới hạn ~1 yêu cầu/giây, KHÔNG dùng cho bản phát hành (cần máy chủ riêng hoặc nhà cung cấp có hợp đồng).
import 'dart:convert';
import 'package:http/http.dart' as http;
import 'package:latlong2/latlong.dart';
import 'route.dart';

const userAgent = 'OCDDOS-app/0.1 (vn.ocddos.ocddos_app)';

class Place {
  const Place(this.name, this.pos);
  final String name;
  final LatLng pos;
}

class MapServices {
  MapServices({http.Client? client, this.nominatim = 'https://nominatim.openstreetmap.org', this.osrm = 'https://router.project-osrm.org'})
      : _http = client ?? http.Client();
  final http.Client _http;
  final String nominatim, osrm;

  Future<List<Place>> search(String query, {LatLng? near}) async {
    final q = query.trim();
    if (q.length < 3) return const [];
    final uri = Uri.parse('$nominatim/search').replace(queryParameters: {
      'q': q,
      'format': 'jsonv2',
      'limit': '6',
      'accept-language': 'vi',
      if (near != null) 'viewbox': '${near.longitude - 0.5},${near.latitude + 0.5},${near.longitude + 0.5},${near.latitude - 0.5}',
    });
    final r = await _http.get(uri, headers: {'User-Agent': userAgent}).timeout(const Duration(seconds: 10));
    if (r.statusCode != 200) throw Exception('Tìm địa điểm lỗi (${r.statusCode})');
    final list = jsonDecode(utf8.decode(r.bodyBytes)) as List;
    return [
      for (final e in list)
        Place(e['display_name'] as String, LatLng(double.parse(e['lat'] as String), double.parse(e['lon'] as String))),
    ];
  }

  Future<RoutePlan> route(LatLng from, LatLng to) async {
    final uri = Uri.parse('$osrm/route/v1/driving/${from.longitude},${from.latitude};${to.longitude},${to.latitude}')
        .replace(queryParameters: {'overview': 'full', 'geometries': 'geojson', 'steps': 'true'});
    final r = await _http.get(uri, headers: {'User-Agent': userAgent}).timeout(const Duration(seconds: 15));
    if (r.statusCode != 200 && r.statusCode != 400) throw Exception('Tính tuyến lỗi (${r.statusCode})');
    return parseOsrm(utf8.decode(r.bodyBytes));
  }
}
