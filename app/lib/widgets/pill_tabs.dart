import 'package:flutter/material.dart';
import '../theme.dart';

class TabSpec {
  const TabSpec(this.label, this.icon, this.selectedIcon);
  final String label;
  final IconData icon, selectedIcon;
}

/// Thanh tab dưới như web: nền thẻ bo góc trên, mục đang chọn có viên thuốc màu nhấn nhạt.
class PillTabs extends StatelessWidget {
  const PillTabs({super.key, required this.tabs, required this.index, required this.onChanged});
  final List<TabSpec> tabs;
  final int index;
  final ValueChanged<int> onChanged;
  @override
  Widget build(BuildContext context) {
    final c = context.c;
    return Container(
      padding: EdgeInsets.fromLTRB(10, 6, 10, 8 + MediaQuery.of(context).padding.bottom),
      decoration: BoxDecoration(
        color: c.card,
        borderRadius: const BorderRadius.vertical(top: Radius.circular(rLg)),
        boxShadow: const [BoxShadow(color: Color(0x4016202E), blurRadius: 24, spreadRadius: -14, offset: Offset(0, -6))],
      ),
      child: Row(children: [
        for (var i = 0; i < tabs.length; i++)
          Expanded(
            child: InkWell(
              borderRadius: BorderRadius.circular(16),
              onTap: () => onChanged(i),
              child: Padding(
                padding: const EdgeInsets.symmetric(vertical: 4),
                child: Column(mainAxisSize: MainAxisSize.min, children: [
                  AnimatedContainer(
                    duration: const Duration(milliseconds: 200),
                    width: 52,
                    height: 30,
                    decoration: BoxDecoration(color: i == index ? c.accentSoft : Colors.transparent, borderRadius: BorderRadius.circular(99)),
                    child: Icon(i == index ? tabs[i].selectedIcon : tabs[i].icon, size: 22, color: i == index ? c.accent : c.dim),
                  ),
                  const SizedBox(height: 2),
                  Text(tabs[i].label, style: TextStyle(fontSize: 11.5, fontWeight: FontWeight.w600, color: i == index ? c.accent : c.dim)),
                ]),
              ),
            ),
          ),
      ]),
    );
  }
}
