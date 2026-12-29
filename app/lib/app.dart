import 'package:flutter/material.dart';
import 'ble/vehicle_controller.dart';
import 'pages/map_page.dart';
import 'pages/more_page.dart';
import 'pages/placeholder_page.dart';
import 'pages/vehicle_page.dart';
import 'theme.dart';
import 'widgets/pill_tabs.dart';
import 'widgets/top_bar.dart';

class OcddosApp extends StatelessWidget {
  const OcddosApp({super.key});
  @override
  Widget build(BuildContext context) => MaterialApp(
        title: 'OCDDOS',
        debugShowCheckedModeBanner: false,
        theme: buildTheme(Brightness.light),
        darkTheme: buildTheme(Brightness.dark),
        themeMode: ThemeMode.system,
        home: const AppShell(),
      );
}

/// Khung điều hướng: thanh trên (logo + trạng thái) + 4 mục dưới (Xe / Bản đồ / Lỗi / Thêm). Mở vào Xe.
class AppShell extends StatefulWidget {
  const AppShell({super.key});
  @override
  State<AppShell> createState() => _AppShellState();
}

class _AppShellState extends State<AppShell> {
  int _tab = 0;
  final _ctl = VehicleController();
  final _built = [true, false, false, false];

  @override
  void dispose() {
    _ctl.dispose();
    super.dispose();
  }

  late final _pages = <Widget?>[
    VehiclePage(ctl: _ctl),
    null, // Bản đồ: dựng khi mở tab lần đầu (để không xin quyền vị trí ngay lúc mở app)
    const PlaceholderPage(title: 'Mã lỗi', note: 'Mã lỗi (chỉ đọc): làm ở bước 3.', icon: Icons.warning_amber_outlined),
    const MorePage(),
  ];

  static const _tabs = [
    TabSpec('Xe', Icons.speed_outlined, Icons.speed),
    TabSpec('Bản đồ', Icons.map_outlined, Icons.map),
    TabSpec('Lỗi', Icons.warning_amber_outlined, Icons.warning_amber),
    TabSpec('Thêm', Icons.more_horiz, Icons.more_horiz),
  ];

  @override
  Widget build(BuildContext context) => Scaffold(
        body: SafeArea(
          bottom: false,
          child: Column(children: [
            ListenableBuilder(listenable: _ctl, builder: (_, _) => TopBar(status: _ctl.status)),
            Expanded(child: IndexedStack(index: _tab, children: [for (var i = 0; i < _pages.length; i++) _built[i] ? (_pages[i] ?? const MapPage()) : const SizedBox.shrink()])),
          ]),
        ),
        bottomNavigationBar: PillTabs(tabs: _tabs, index: _tab, onChanged: (i) => setState(() { _tab = i; _built[i] = true; })),
      );
}
