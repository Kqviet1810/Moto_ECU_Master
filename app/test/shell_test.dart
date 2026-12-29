import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:ocddos_app/app.dart';
import 'package:ocddos_app/core/metrics.dart';
import 'package:ocddos_app/theme.dart';
import 'package:ocddos_app/widgets/common.dart';
import 'package:ocddos_app/widgets/pill_tabs.dart';
import 'package:ocddos_app/widgets/metric_tile.dart';
import 'package:ocddos_app/widgets/top_bar.dart';

Widget wrap(Widget w) => MaterialApp(theme: buildTheme(Brightness.light), home: Scaffold(body: w));

void main() {
  testWidgets('mở vào Xe, chuyển được 4 mục, thanh trạng thái luôn hiện', (t) async {
    await t.pumpWidget(const OcddosApp());
    expect(find.text('Chưa kết nối thiết bị'), findsOneWidget);
    expect(find.text('Thiết bị'), findsOneWidget);
    for (final tab in ['Bản đồ', 'Lỗi', 'Thêm', 'Xe']) {
      await t.tap(find.descendant(of: find.byType(PillTabs), matching: find.text(tab)));
      await t.pump();
      expect(find.text('ECU'), findsOneWidget);
    }
  });

  testWidgets('MetricTile: -- khi không hợp lệ, ? khi là ứng viên, cảnh báo đổi màu', (t) async {
    await t.pumpWidget(wrap(Column(children: [
      MetricTile(metric: metricOf('tps')),
      MetricTile(metric: metricOf('iat'), value: 88, candidate: true),
      MetricTile(metric: metricOf('batt'), value: 13.66),
    ])));
    expect(find.text('--'), findsOneWidget);
    expect(find.text('88'), findsOneWidget);
    expect(find.text('?'), findsOneWidget);
    expect(find.text('13.7'), findsOneWidget);
  });

  test('ngưỡng: ECT 105 cảnh báo, 115 nguy hiểm; ắc quy thấp', () {
    final ect = metricOf('ect'), batt = metricOf('batt');
    expect(ect.level(90), Level.ok);
    expect(ect.level(105), Level.warn);
    expect(ect.level(115), Level.bad);
    expect(ect.level(null), Level.none);
    expect(batt.level(11.5), Level.warn);
    expect(batt.level(10.5), Level.bad);
    expect(metricOf('dtc').level(1), Level.bad);
  });

  testWidgets('banner MÔ PHỎNG chỉ hiện khi sim', (t) async {
    await t.pumpWidget(wrap(const TopBar(status: AppStatus(sim: true, device: LinkState.ok))));
    expect(find.textContaining('MÔ PHỎNG'), findsOneWidget);
    await t.pumpWidget(wrap(const TopBar(status: AppStatus())));
    expect(find.textContaining('MÔ PHỎNG'), findsNothing);
  });

  testWidgets('Chạy thử giả lập: có số liệu, banner MÔ PHỎNG, ngắt được', (t) async {
    await t.pumpWidget(const OcddosApp());
    await t.tap(find.text('Chạy thử giả lập'));
    for (var i = 0; i < 10; i++) {
      await t.pump(const Duration(milliseconds: 100));
    }
    expect(find.textContaining('MÔ PHỎNG'), findsOneWidget);
    expect(find.text('vòng/phút'), findsOneWidget);
    expect(find.text('--'), findsNothing); // mọi chỉ số giả đều hợp lệ
    await t.scrollUntilVisible(find.text('Ngắt kết nối'), 300, scrollable: find.byType(Scrollable).first);
    await t.tap(find.text('Ngắt kết nối'));
    await t.pump();
    expect(find.text('Chưa kết nối thiết bị'), findsOneWidget);
    expect(find.textContaining('MÔ PHỎNG'), findsNothing);
  });
}
