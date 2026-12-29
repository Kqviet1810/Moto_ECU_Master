import 'package:flutter/material.dart';
import '../theme.dart';
import 'common.dart';

/// Thẻ "Chưa kết nối thiết bị" như `.empty` của web.
class DisconnectedCard extends StatelessWidget {
  const DisconnectedCard({super.key, required this.onConnect, required this.onSim});
  final VoidCallback onConnect, onSim;
  @override
  Widget build(BuildContext context) {
    final c = context.c;
    return AppCard(
      padding: const EdgeInsets.fromLTRB(16, 32, 16, 24),
      child: Column(children: [
        const BadgeIcon(Icons.link, size: 58),
        const SizedBox(height: 12),
        Text('Chưa kết nối thiết bị', style: TextStyle(fontSize: 16, fontWeight: FontWeight.w700, color: c.text)),
        const SizedBox(height: 4),
        Text('Chọn một cách nối, hoặc xem thử bằng thiết bị ảo.', textAlign: TextAlign.center, style: TextStyle(fontSize: 13, color: c.muted)),
        const SizedBox(height: 18),
        PillButton('Kết nối thiết bị', icon: Icons.bluetooth, primary: true, onPressed: onConnect),
        const SizedBox(height: 10),
        PillButton('Chạy thử giả lập', icon: Icons.play_arrow_rounded, onPressed: onSim),
      ]),
    );
  }
}
