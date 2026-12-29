import 'package:flutter/material.dart';
import '../theme.dart';
import '../widgets/common.dart';

/// Màn chưa dựng: nói rõ thuộc bước nào, không giả vờ có dữ liệu.
class PlaceholderPage extends StatelessWidget {
  const PlaceholderPage({super.key, required this.title, required this.note, required this.icon});
  final String title, note;
  final IconData icon;
  @override
  Widget build(BuildContext context) {
    final c = context.c;
    return ListView(padding: const EdgeInsets.fromLTRB(14, 8, 14, 24), children: [
      AppCard(
        padding: const EdgeInsets.fromLTRB(16, 32, 16, 28),
        child: Column(children: [
          BadgeIcon(icon, size: 58),
          const SizedBox(height: 12),
          Text(title, style: TextStyle(fontSize: 16, fontWeight: FontWeight.w700, color: c.text)),
          const SizedBox(height: 4),
          Text(note, textAlign: TextAlign.center, style: TextStyle(fontSize: 13, color: c.muted)),
        ]),
      ),
    ]);
  }
}
