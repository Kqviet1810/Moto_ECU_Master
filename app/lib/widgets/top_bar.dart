import 'package:flutter/material.dart';
import 'package:flutter_svg/flutter_svg.dart';
import '../theme.dart';
import 'common.dart';

/// Trạng thái chung của app: cấp từ kết nối thật hoặc thiết bị giả.
class AppStatus {
  const AppStatus({this.device = LinkState.off, this.ecu = LinkState.off, this.gps = LinkState.off, this.sim = false});
  final LinkState device, ecu, gps;
  final bool sim; // dữ liệu mô phỏng: phải hiện banner
}

class _BrandMark extends StatelessWidget {
  const _BrandMark();
  @override
  Widget build(BuildContext context) {
    final c = context.c;
    Widget layer(String file, Color col) =>
        SvgPicture.asset('assets/brand/$file', width: 41, height: 17, colorFilter: ColorFilter.mode(col, BlendMode.srcIn));
    return Stack(children: [layer('brand-m-w.svg', c.text), layer('brand-m-c.svg', c.accent)]);
  }
}

class _Chip extends StatelessWidget {
  const _Chip(this.label, this.state);
  final String label;
  final LinkState state;
  @override
  Widget build(BuildContext context) {
    final c = context.c;
    return Semantics(
      label: '$label: ${state.name}',
      child: Container(
        height: 34,
        padding: const EdgeInsets.symmetric(horizontal: 12),
        decoration: BoxDecoration(color: c.card, borderRadius: BorderRadius.circular(99), boxShadow: c.shadow),
        child: Row(mainAxisSize: MainAxisSize.min, children: [
          Dot(state),
          const SizedBox(width: 8),
          Text(label, style: TextStyle(fontSize: 12.5, fontWeight: FontWeight.w600, color: c.text)),
        ]),
      ),
    );
  }
}

/// Thanh trên cùng như web: logo bên trái, các chip trạng thái bên phải, banner "MÔ PHỎNG" dạng viên thuốc.
class TopBar extends StatelessWidget {
  const TopBar({super.key, required this.status});
  final AppStatus status;
  @override
  Widget build(BuildContext context) {
    final c = context.c;
    return Column(mainAxisSize: MainAxisSize.min, children: [
      Padding(
        padding: const EdgeInsets.fromLTRB(14, 10, 14, 6),
        child: Row(mainAxisAlignment: MainAxisAlignment.spaceBetween, children: [
          const _BrandMark(),
          Row(mainAxisSize: MainAxisSize.min, children: [
            _Chip('Thiết bị', status.device),
            const SizedBox(width: 6),
            _Chip('ECU', status.ecu),
            const SizedBox(width: 6),
            _Chip('GPS', status.gps),
          ]),
        ]),
      ),
      if (status.sim)
        Container(
          margin: const EdgeInsets.only(bottom: 6),
          padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 5),
          decoration: BoxDecoration(color: c.warnSoft, borderRadius: BorderRadius.circular(99)),
          child: Text('MÔ PHỎNG — không phải xe thật', style: TextStyle(color: c.warn, fontSize: 12.5, fontWeight: FontWeight.w600)),
        ),
    ]);
  }
}
