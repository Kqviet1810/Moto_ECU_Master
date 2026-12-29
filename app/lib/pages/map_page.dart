import 'package:flutter/material.dart';
import 'package:flutter_map/flutter_map.dart';
import 'package:latlong2/latlong.dart';
import '../map/map_controller.dart';
import '../map/route.dart';
import '../map/services.dart';
import '../theme.dart';
import '../widgets/common.dart';

/// Màn Bản đồ: bản đồ OSM, tìm địa điểm, chọn đích (tìm kiếm hoặc giữ lâu trên bản đồ), vẽ tuyến, hiện gói tuyến sẽ đẩy sang thiết bị.
class MapPage extends StatefulWidget {
  const MapPage({super.key, this.state});
  final MapState? state;
  @override
  State<MapPage> createState() => _MapPageState();
}

class _MapPageState extends State<MapPage> {
  late final MapState st = widget.state ?? MapState();
  final _map = MapController();
  final _q = TextEditingController();
  static const _hanoi = LatLng(21.0285, 105.8542);

  @override
  void initState() {
    super.initState();
    st.addListener(_onChange);
    st.locate();
  }

  void _onChange() {
    if (!mounted) return;
    setState(() {});
  }

  @override
  void dispose() {
    st.removeListener(_onChange);
    if (widget.state == null) st.dispose();
    _q.dispose();
    super.dispose();
  }

  void _fitRoute() {
    final p = st.plan;
    if (p == null) return;
    _map.fitCamera(CameraFit.bounds(bounds: LatLngBounds.fromPoints(p.points), padding: const EdgeInsets.fromLTRB(40, 110, 40, 360)));
  }

  Future<void> _pick(Place p) async {
    FocusScope.of(context).unfocus();
    await st.setDestination(p);
    _fitRoute();
  }

  String _dist(double m) => m >= 1000 ? '${(m / 1000).toStringAsFixed(1)} km' : '${m.round()} m';
  String _dur(double s) {
    final min = (s / 60).round();
    return min >= 60 ? '${min ~/ 60} giờ ${min % 60} phút' : '$min phút';
  }

  @override
  Widget build(BuildContext context) {
    final c = context.c;
    final plan = st.plan;
    return Stack(children: [
      FlutterMap(
        mapController: _map,
        options: MapOptions(
          initialCenter: st.me ?? _hanoi,
          initialZoom: 14,
          onLongPress: (_, p) => _pick(Place('Điểm đã chọn (${p.latitude.toStringAsFixed(5)}, ${p.longitude.toStringAsFixed(5)})', p)),
        ),
        children: [
          TileLayer(urlTemplate: 'https://tile.openstreetmap.org/{z}/{x}/{y}.png', userAgentPackageName: 'vn.ocddos.ocddos_app'),
          if (plan != null) PolylineLayer(polylines: [Polyline(points: plan.points, strokeWidth: 6, color: c.accent, borderStrokeWidth: 2, borderColor: Colors.white)]),
          MarkerLayer(markers: [
            if (st.me != null) Marker(point: st.me!, width: 22, height: 22, child: Container(decoration: BoxDecoration(color: c.accent, shape: BoxShape.circle, border: Border.all(color: Colors.white, width: 3), boxShadow: c.shadow))),
            if (st.dest != null) Marker(point: st.dest!.pos, width: 40, height: 40, alignment: Alignment.topCenter, child: Icon(Icons.location_on, color: c.bad, size: 40)),
          ]),
          const Padding(padding: EdgeInsets.only(top: 70), child: SimpleAttributionWidget(source: Text('OpenStreetMap contributors'), alignment: Alignment.topLeft)),
        ],
      ),
      // ô tìm kiếm
      Positioned(
        left: 14,
        right: 14,
        top: 8,
        child: Column(children: [
          Container(
            decoration: BoxDecoration(color: c.card, borderRadius: BorderRadius.circular(99), boxShadow: c.shadow),
            padding: const EdgeInsets.symmetric(horizontal: 16),
            child: Row(children: [
              Icon(Icons.search, color: c.dim),
              const SizedBox(width: 8),
              Expanded(
                child: TextField(
                  controller: _q,
                  textInputAction: TextInputAction.search,
                  onSubmitted: st.search,
                  style: TextStyle(color: c.text),
                  decoration: InputDecoration(hintText: 'Tìm địa điểm, địa chỉ', hintStyle: TextStyle(color: c.dim), border: InputBorder.none),
                ),
              ),
              if (st.dest != null || st.results.isNotEmpty)
                IconButton(
                  icon: Icon(Icons.close, color: c.dim),
                  onPressed: () {
                    _q.clear();
                    st.clear();
                  },
                ),
            ]),
          ),
          if (st.results.isNotEmpty)
            Container(
              margin: const EdgeInsets.only(top: 8),
              decoration: BoxDecoration(color: c.card, borderRadius: BorderRadius.circular(rMd), boxShadow: c.shadow),
              child: Column(children: [
                for (final p in st.results)
                  ListTile(
                    dense: true,
                    leading: Icon(Icons.place_outlined, color: c.accent),
                    title: Text(p.name, maxLines: 2, overflow: TextOverflow.ellipsis, style: TextStyle(color: c.text)),
                    onTap: () => _pick(p),
                  ),
              ]),
            ),
        ]),
      ),
      // nút vị trí
      Positioned(
        right: 14,
        bottom: plan != null || st.error != null ? 230 : 24,
        child: FloatingActionButton.small(
          heroTag: 'loc',
          backgroundColor: c.card,
          foregroundColor: c.accent,
          onPressed: () async {
            await st.locate();
            if (st.me != null) _map.move(st.me!, 15);
          },
          child: const Icon(Icons.my_location),
        ),
      ),
      if (st.busy) const Positioned(top: 76, left: 0, right: 0, child: Center(child: CircularProgressIndicator())),
      // thẻ tuyến / lỗi
      Positioned(left: 14, right: 14, bottom: 14, child: _bottomCard(context, plan)),
    ]);
  }

  Widget _bottomCard(BuildContext context, RoutePlan? plan) {
    final c = context.c;
    if (plan == null) {
      final msg = st.error ?? (st.dest == null ? 'Tìm địa điểm hoặc giữ lâu trên bản đồ để chọn điểm đến.' : null);
      if (msg == null) return const SizedBox.shrink();
      return AppCard(child: Row(children: [
        BadgeIcon(st.error != null ? Icons.info_outline : Icons.touch_app_outlined, tone: st.error != null ? Tone.warn : Tone.accent, size: 36),
        const SizedBox(width: 12),
        Expanded(child: Text(msg, style: TextStyle(color: c.muted, fontSize: 13.5))),
      ]));
    }
    final turns = plan.maneuvers.where((m) => m.kind != TurnKind.depart).take(3).toList();
    return AppCard(
      radius: rLg,
      child: Column(mainAxisSize: MainAxisSize.min, crossAxisAlignment: CrossAxisAlignment.start, children: [
        Row(children: [
          Text(_dur(plan.durationS), style: numStyle(c.text, 26)),
          const SizedBox(width: 10),
          Text(_dist(plan.distanceM), style: TextStyle(fontSize: 16, color: c.muted, fontWeight: FontWeight.w600)),
          const Spacer(),
          Tag('${st.packet?.length ?? 0} byte', tone: Tone.good),
        ]),
        const SizedBox(height: 4),
        Text(st.dest?.name ?? '', maxLines: 1, overflow: TextOverflow.ellipsis, style: TextStyle(fontSize: 13, color: c.muted)),
        const SizedBox(height: 10),
        for (final m in turns)
          Padding(
            padding: const EdgeInsets.symmetric(vertical: 2),
            child: Row(children: [
              Icon(_icon(m.kind), size: 18, color: c.accent),
              const SizedBox(width: 8),
              Expanded(child: Text('${m.text}${m.name.isEmpty ? '' : ' · ${m.name}'}', maxLines: 1, overflow: TextOverflow.ellipsis, style: TextStyle(fontSize: 13.5, color: c.text))),
            ]),
          ),
        const SizedBox(height: 12),
        PillButton('Đẩy sang thiết bị', icon: Icons.bluetooth, primary: true, onPressed: () => ScaffoldMessenger.of(context).showSnackBar(
          const SnackBar(content: Text('Chưa có: thiết bị cần phần mềm nhận tuyến và GPS (docs/21, giai đoạn 1).')),
        )),
      ]),
    );
  }

  IconData _icon(TurnKind k) => switch (k) {
        TurnKind.left || TurnKind.sharpLeft => Icons.turn_left,
        TurnKind.right || TurnKind.sharpRight => Icons.turn_right,
        TurnKind.slightLeft => Icons.turn_slight_left,
        TurnKind.slightRight => Icons.turn_slight_right,
        TurnKind.uturn => Icons.u_turn_left,
        TurnKind.roundabout => Icons.roundabout_left,
        TurnKind.arrive => Icons.flag,
        _ => Icons.straight,
      };
}
