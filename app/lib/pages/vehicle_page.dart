import 'package:flutter/material.dart';
import '../ble/sim_source.dart';
import '../ble/vehicle_controller.dart';
import '../core/metrics.dart';
import '../theme.dart';
import '../widgets/common.dart';
import '../widgets/empty_state.dart';
import '../widgets/gauge.dart';
import '../widgets/metric_tile.dart';
import 'connect_page.dart';

/// Màn Xe, bố cục như trang "Số liệu" của web: đồng hồ lớn trong thẻ, ba ô thống kê, lưới ô chỉ số có biểu đồ nhỏ.
class VehiclePage extends StatelessWidget {
  const VehiclePage({super.key, required this.ctl});
  final VehicleController ctl;

  void _explain(BuildContext context, Metric m) {
    final c = context.c;
    showModalBottomSheet<void>(
      context: context,
      showDragHandle: true,
      builder: (_) => Padding(
        padding: const EdgeInsets.fromLTRB(20, 4, 20, 28),
        child: Column(mainAxisSize: MainAxisSize.min, crossAxisAlignment: CrossAxisAlignment.start, children: [
          Row(children: [
            BadgeIcon(m.icon),
            const SizedBox(width: 12),
            Expanded(child: Text(m.name, style: TextStyle(fontSize: 18, fontWeight: FontWeight.w700, color: c.text))),
          ]),
          const SizedBox(height: 14),
          Text(
            m.limitTexts.isEmpty ? 'Chỉ số này chưa đặt ngưỡng cảnh báo.' : 'Ngưỡng đang dùng: ${m.limitTexts.join('; ')}.',
            style: TextStyle(color: c.muted, height: 1.4),
          ),
          const SizedBox(height: 6),
          Text('Giải thích chi tiết sẽ có ở bước sau.', style: TextStyle(fontSize: 13, color: c.dim)),
        ]),
      ),
    );
  }

  @override
  Widget build(BuildContext context) => ListenableBuilder(
        listenable: ctl,
        builder: (context, _) {
          final c = context.c;
          if (!ctl.connected) {
            return ListView(padding: const EdgeInsets.fromLTRB(14, 8, 14, 24), children: [
              DisconnectedCard(
                onConnect: () => Navigator.push(context, MaterialPageRoute(builder: (_) => const ScanPage())),
                onSim: () => ctl.start(SimSource(), isSim: true),
              ),
            ]);
          }
          final stale = ctl.live != null && ctl.stale;
          // cảnh báo: xét mọi chỉ số
          String? warnText;
          var warnBad = false;
          for (final id in ctl.metrics) {
            final m = metricOf(id);
            final v = ctl.value(id);
            if (id == 'dtc') continue;
            final lv = m.level(v);
            if (lv == Level.warn || lv == Level.bad) {
              if (warnText == null || (lv == Level.bad && !warnBad)) {
                warnBad = lv == Level.bad;
                warnText = '${m.name} ${lv == Level.bad ? 'ở mức nguy hiểm' : 'cần chú ý'}: ${m.fmt(v)} ${m.unit}';
              }
            }
          }
          Widget stat(String label, String value, {String unit = '', bool bad = false}) => Expanded(
                child: Container(
                  padding: const EdgeInsets.symmetric(vertical: 10, horizontal: 6),
                  decoration: BoxDecoration(color: c.card2, borderRadius: BorderRadius.circular(rSm)),
                  child: Column(children: [
                    Text(label, style: TextStyle(fontSize: 11.5, fontWeight: FontWeight.w600, color: c.muted)),
                    Text.rich(TextSpan(children: [
                      TextSpan(text: value, style: numStyle(bad ? c.bad : c.text, 24)),
                      if (unit.isNotEmpty) TextSpan(text: ' $unit', style: TextStyle(fontSize: 11, color: c.dim, fontWeight: FontWeight.w600)),
                    ])),
                  ]),
                ),
              );
          final dtc = ctl.value('dtc');
          return ListView(padding: const EdgeInsets.fromLTRB(14, 8, 14, 24), children: [
            if (warnText != null && !stale)
              Container(
                margin: const EdgeInsets.only(bottom: 12),
                padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 12),
                decoration: BoxDecoration(color: warnBad ? c.badSoft : c.warnSoft, borderRadius: BorderRadius.circular(rMd)),
                child: Row(children: [
                  Icon(Icons.warning_amber, color: warnBad ? c.bad : c.warn),
                  const SizedBox(width: 12),
                  Expanded(child: Text(warnText, style: TextStyle(fontWeight: FontWeight.w600, color: warnBad ? c.bad : c.warn))),
                ]),
              ),
            AppCard(
              radius: rLg,
              child: Column(children: [
                Row(mainAxisAlignment: MainAxisAlignment.spaceBetween, children: [
                  Text(metricOf('rpm').name, style: TextStyle(fontSize: 15, fontWeight: FontWeight.w700, color: c.text)),
                  Tag(ctl.live == null ? 'Đang chờ' : 'ECU đã nối', tone: ctl.live == null ? Tone.warn : Tone.good),
                ]),
                Gauge(metric: metricOf('rpm'), value: ctl.value('rpm'), stale: stale),
                Row(children: [
                  stat('Tốc độ xe', metricOf('speed').fmt(ctl.value('speed')), unit: 'km/h'),
                  const SizedBox(width: 10),
                  stat('Mã lỗi', metricOf('dtc').fmt(dtc), bad: (dtc ?? 0) > 0),
                  const SizedBox(width: 10),
                  stat('Tần số', ctl.live == null ? '--' : '10', unit: 'Hz'),
                ]),
              ]),
            ),
            const SizedBox(height: 12),
            GridView.count(
              crossAxisCount: 2,
              shrinkWrap: true,
              physics: const NeverScrollableScrollPhysics(),
              mainAxisSpacing: 12,
              crossAxisSpacing: 12,
              childAspectRatio: 0.98,
              children: [
                for (final id in tileIds.where(ctl.metrics.contains))
                  MetricTile(
                    metric: metricOf(id),
                    value: ctl.value(id),
                    candidate: ctl.candidate(id),
                    history: ctl.history(id),
                    lo: ctl.range(id)?.$1,
                    hi: ctl.range(id)?.$2,
                    stale: stale,
                    onTap: () => _explain(context, metricOf(id)),
                  ),
              ],
            ),
            const SizedBox(height: 16),
            Center(child: PillButton('Ngắt kết nối', onPressed: ctl.stop)),
          ]);
        },
      );
}
