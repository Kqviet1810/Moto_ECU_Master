import 'package:flutter/material.dart';

/// Bảng màu lấy từ web/css/app.css (nền sáng đọc được ngoài nắng, bản tối cho ban đêm, một màu nhấn xanh).
class AppColors extends ThemeExtension<AppColors> {
  const AppColors({
    required this.bg, required this.card, required this.card2, required this.line,
    required this.text, required this.muted, required this.dim,
    required this.accent, required this.accentSoft, required this.onAccent,
    required this.good, required this.goodSoft, required this.warn, required this.warnSoft,
    required this.bad, required this.badSoft, required this.track, required this.shadow,
  });
  final Color bg, card, card2, line, text, muted, dim, accent, accentSoft, onAccent;
  final Color good, goodSoft, warn, warnSoft, bad, badSoft, track;
  final List<BoxShadow> shadow;

  static const light = AppColors(
    bg: Color(0xFFEEF2F6), card: Color(0xFFFFFFFF), card2: Color(0xFFF4F7FA), line: Color(0xFFE1E7EE),
    text: Color(0xFF0B1220), muted: Color(0xFF4F5D70), dim: Color(0xFF7A8799),
    accent: Color(0xFF0089C9), accentSoft: Color(0xFFDEF2FB), onAccent: Colors.white,
    good: Color(0xFF0F8A5F), goodSoft: Color(0xFFE2F6EE), warn: Color(0xFFB56D04), warnSoft: Color(0xFFFDF1DA),
    bad: Color(0xFFD92D3A), badSoft: Color(0xFFFDE7E9), track: Color(0xFFE3E9F0),
    shadow: [
      BoxShadow(color: Color(0x0D16202E), blurRadius: 2, offset: Offset(0, 1)),
      BoxShadow(color: Color(0x2416202E), blurRadius: 20, spreadRadius: -8, offset: Offset(0, 6)),
    ],
  );
  static const dark = AppColors(
    bg: Color(0xFF07090D), card: Color(0xFF131A24), card2: Color(0xFF1D2633), line: Color(0xFF2A3544),
    text: Color(0xFFF4F6F8), muted: Color(0xFFB4BFCC), dim: Color(0xFF7A8799),
    accent: Color(0xFF00C9FD), accentSoft: Color(0xFF0D3340), onAccent: Color(0xFF00141F),
    good: Color(0xFF3FD39A), goodSoft: Color(0xFF1F3F3A), warn: Color(0xFFF5B544), warnSoft: Color(0xFF463A24),
    bad: Color(0xFFFF6B74), badSoft: Color(0xFF4A2A35), track: Color(0xFF1C2531),
    shadow: [BoxShadow(color: Color(0x73000000), blurRadius: 24, spreadRadius: -12, offset: Offset(0, 8))],
  );

  Color levelColor(bool warnLevel, bool badLevel) => badLevel ? bad : (warnLevel ? warn : accent);

  @override
  AppColors copyWith() => this;
  @override
  AppColors lerp(AppColors? other, double t) => t < 0.5 ? this : (other ?? this);
}

extension AppColorsX on BuildContext {
  AppColors get c => Theme.of(this).extension<AppColors>()!;
}

const rLg = 24.0, rMd = 18.0, rSm = 12.0;

ThemeData buildTheme(Brightness b) {
  final c = b == Brightness.dark ? AppColors.dark : AppColors.light;
  return ThemeData(
    useMaterial3: true,
    brightness: b,
    colorScheme: ColorScheme.fromSeed(seedColor: c.accent, brightness: b).copyWith(primary: c.accent, onPrimary: c.onAccent, surface: c.bg),
    scaffoldBackgroundColor: c.bg,
    extensions: [c],
    textTheme: ThemeData(brightness: b).textTheme.apply(bodyColor: c.text, displayColor: c.text),
    bottomSheetTheme: BottomSheetThemeData(
      backgroundColor: c.card,
      shape: const RoundedRectangleBorder(borderRadius: BorderRadius.vertical(top: Radius.circular(rLg))),
    ),
  );
}

/// Số đo: chữ số cố định chiều rộng để không nhảy khi giá trị đổi.
TextStyle numStyle(Color color, double size) => TextStyle(
      fontSize: size,
      fontWeight: FontWeight.w800,
      letterSpacing: -size * 0.03,
      height: 1.1,
      color: color,
      fontFeatures: const [FontFeature.tabularFigures()],
    );
