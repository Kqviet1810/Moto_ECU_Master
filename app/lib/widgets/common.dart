import 'package:flutter/material.dart';
import '../theme.dart';

/// Thẻ nền trắng bo tròn đổ bóng nhẹ, dùng ở mọi nơi.
class AppCard extends StatelessWidget {
  const AppCard({super.key, required this.child, this.padding = const EdgeInsets.all(16), this.radius = rMd, this.onTap});
  final Widget child;
  final EdgeInsets padding;
  final double radius;
  final VoidCallback? onTap;
  @override
  Widget build(BuildContext context) {
    final c = context.c;
    return Container(
      decoration: BoxDecoration(color: c.card, borderRadius: BorderRadius.circular(radius), boxShadow: c.shadow),
      child: Material(
        type: MaterialType.transparency,
        child: InkWell(borderRadius: BorderRadius.circular(radius), onTap: onTap, child: Padding(padding: padding, child: child)),
      ),
    );
  }
}

enum Tone { accent, good, warn, bad }

({Color fg, Color bg}) toneColors(AppColors c, Tone t) => switch (t) {
      Tone.accent => (fg: c.accent, bg: c.accentSoft),
      Tone.good => (fg: c.good, bg: c.goodSoft),
      Tone.warn => (fg: c.warn, bg: c.warnSoft),
      Tone.bad => (fg: c.bad, bg: c.badSoft),
    };

/// Ô biểu tượng bo tròn (như `.badge-ic` của web).
class BadgeIcon extends StatelessWidget {
  const BadgeIcon(this.icon, {super.key, this.tone = Tone.accent, this.size = 42});
  final IconData icon;
  final Tone tone;
  final double size;
  @override
  Widget build(BuildContext context) {
    final t = toneColors(context.c, tone);
    return Container(
      width: size,
      height: size,
      decoration: BoxDecoration(color: t.bg, borderRadius: BorderRadius.circular(size * 0.33)),
      child: Icon(icon, color: t.fg, size: size * 0.5),
    );
  }
}

/// Nhãn nhỏ bo tròn (như `.tag`).
class Tag extends StatelessWidget {
  const Tag(this.text, {super.key, this.tone});
  final String text;
  final Tone? tone;
  @override
  Widget build(BuildContext context) {
    final c = context.c;
    final t = tone == null ? (fg: c.muted, bg: c.card2) : toneColors(c, tone!);
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 3),
      decoration: BoxDecoration(color: t.bg, borderRadius: BorderRadius.circular(99)),
      child: Text(text, style: TextStyle(color: t.fg, fontSize: 11.5, fontWeight: FontWeight.w700)),
    );
  }
}

/// Nút bo tròn hoàn toàn. `primary` = nền màu nhấn.
class PillButton extends StatelessWidget {
  const PillButton(this.label, {super.key, required this.onPressed, this.icon, this.primary = false});
  final String label;
  final VoidCallback onPressed;
  final IconData? icon;
  final bool primary;
  @override
  Widget build(BuildContext context) {
    final c = context.c;
    return Material(
      color: primary ? c.accent : c.card2,
      shape: const StadiumBorder(),
      child: InkWell(
        customBorder: const StadiumBorder(),
        onTap: onPressed,
        child: ConstrainedBox(
          constraints: const BoxConstraints(minHeight: 44),
          child: Padding(
            padding: const EdgeInsets.symmetric(horizontal: 20),
            child: Row(mainAxisSize: MainAxisSize.min, mainAxisAlignment: MainAxisAlignment.center, children: [
              if (icon != null) ...[Icon(icon, size: 20, color: primary ? c.onAccent : c.text), const SizedBox(width: 8)],
              Text(label, style: TextStyle(fontWeight: FontWeight.w600, color: primary ? c.onAccent : c.text)),
            ]),
          ),
        ),
      ),
    );
  }
}

/// Chấm trạng thái có quầng (như `.dot.good`).
class Dot extends StatelessWidget {
  const Dot(this.state, {super.key});
  final LinkState state;
  @override
  Widget build(BuildContext context) {
    final c = context.c;
    final (fg, halo) = switch (state) {
      LinkState.ok => (c.good, c.goodSoft),
      LinkState.warn => (c.warn, c.warnSoft),
      LinkState.bad => (c.bad, c.badSoft),
      LinkState.off => (c.dim, Colors.transparent),
    };
    return Container(
      width: 9,
      height: 9,
      decoration: BoxDecoration(color: fg, shape: BoxShape.circle, boxShadow: [BoxShadow(color: halo, spreadRadius: 4)]),
    );
  }
}

enum LinkState { off, ok, warn, bad }
