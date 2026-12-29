import 'package:flutter/material.dart';
import '../theme.dart';
import '../widgets/common.dart';
import 'connect_page.dart';

/// Mục Thêm: thiết bị, cài đặt, giới thiệu. Hiện có lối vào màn Kết nối (quét BLE).
class MorePage extends StatelessWidget {
  const MorePage({super.key});

  Widget _row(BuildContext context, IconData icon, String title, String sub, {VoidCallback? onTap}) {
    final c = context.c;
    return AppCard(
      onTap: onTap,
      child: Row(children: [
        BadgeIcon(icon),
        const SizedBox(width: 14),
        Expanded(
          child: Column(crossAxisAlignment: CrossAxisAlignment.start, children: [
            Text(title, style: TextStyle(fontSize: 15, fontWeight: FontWeight.w700, color: c.text)),
            const SizedBox(height: 2),
            Text(sub, style: TextStyle(fontSize: 13, color: c.muted)),
          ]),
        ),
        if (onTap != null) Icon(Icons.chevron_right, color: c.dim),
      ]),
    );
  }

  @override
  Widget build(BuildContext context) => ListView(padding: const EdgeInsets.fromLTRB(14, 8, 14, 24), children: [
        _row(context, Icons.bluetooth, 'Kết nối thiết bị', 'Quét và nối thiết bị OCDDOS qua Bluetooth',
            onTap: () => Navigator.push(context, MaterialPageRoute(builder: (_) => const ScanPage()))),
        const SizedBox(height: 12),
        _row(context, Icons.info_outline, 'Giới thiệu', 'OCDDOS — đọc ECU (chỉ đọc) và dẫn đường'),
      ]);
}
