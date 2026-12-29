import 'package:flutter/foundation.dart';
import 'package:geolocator/geolocator.dart';
import 'package:latlong2/latlong.dart';
import 'route.dart';
import 'services.dart';

/// Trạng thái màn Bản đồ: vị trí hiện tại, điểm đến, tuyến đã tính.
class MapState extends ChangeNotifier {
  MapState({MapServices? services}) : svc = services ?? MapServices();
  final MapServices svc;

  LatLng? me;
  Place? dest;
  RoutePlan? plan;
  Uint8List? packet; // gói tuyến đã nén (sẽ đẩy sang thiết bị)
  List<Place> results = const [];
  bool busy = false;
  String? error;

  Future<void> locate() async {
    error = null;
    try {
      if (!await Geolocator.isLocationServiceEnabled()) throw 'Chưa bật định vị (GPS) trên điện thoại';
      var p = await Geolocator.checkPermission();
      if (p == LocationPermission.denied) p = await Geolocator.requestPermission();
      if (p == LocationPermission.denied || p == LocationPermission.deniedForever) throw 'Chưa cấp quyền vị trí cho app';
      final pos = await Geolocator.getCurrentPosition(locationSettings: const LocationSettings(accuracy: LocationAccuracy.high, timeLimit: Duration(seconds: 15)));
      me = LatLng(pos.latitude, pos.longitude);
    } catch (e) {
      error = e.toString();
    }
    notifyListeners();
  }

  Future<void> search(String q) async {
    busy = true;
    error = null;
    notifyListeners();
    try {
      results = await svc.search(q, near: me);
      if (results.isEmpty && q.trim().length >= 3) error = 'Không tìm thấy "$q"';
    } catch (e) {
      error = 'Không tìm được địa điểm: $e';
    }
    busy = false;
    notifyListeners();
  }

  /// Chọn điểm đến rồi tính tuyến từ vị trí hiện tại.
  Future<void> setDestination(Place p) async {
    dest = p;
    results = const [];
    plan = null;
    packet = null;
    error = null;
    final from = me;
    if (from == null) {
      error = 'Chưa có vị trí hiện tại để tính tuyến. Bấm nút vị trí rồi chọn lại điểm đến.';
      notifyListeners();
      return;
    }
    busy = true;
    notifyListeners();
    try {
      plan = await svc.route(from, p.pos);
      packet = encodeRoute(plan!);
    } catch (e) {
      error = e is FormatException ? e.message : 'Không tính được tuyến: $e';
    }
    busy = false;
    notifyListeners();
  }

  void clear() {
    dest = null;
    plan = null;
    packet = null;
    results = const [];
    error = null;
    notifyListeners();
  }
}
