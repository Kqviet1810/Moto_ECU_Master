import 'dart:math' as math;
import 'package:flutter/material.dart';
import '../core/metrics.dart';
import '../theme.dart';

/// Đồng hồ cung 270° (hình học như web/js/ui/live.js): vạch nền, vùng đỏ, cung giá trị, 6 mốc chữ, số lớn ở giữa.
class Gauge extends StatelessWidget {
  const Gauge({super.key, required this.metric, this.value, this.stale = false});
  final Metric metric;
  final num? value;
  final bool stale;

  @override
  Widget build(BuildContext context) {
    final c = context.c;
    final span = metric.max - metric.min;
    final frac = value == null ? 0.0 : ((value! - metric.min) / span).clamp(0.0, 1.0).toDouble();
    final lv = metric.level(value);
    final hiFrom = metric.badFrom ?? metric.redFrom;
    final hot = lv == Level.bad || (value != null && hiFrom != null && value! >= hiFrom);
    final color = hot ? c.bad : (lv == Level.warn ? c.warn : c.accent);
    return Opacity(
      opacity: stale ? 0.35 : 1,
      child: Semantics(
        label: '${metric.name}: ${metric.fmt(value)} ${metric.unit}',
        child: AspectRatio(
          aspectRatio: 320 / 256,
          child: CustomPaint(
            painter: _GaugePainter(metric, frac, color, c),
            child: LayoutBuilder(builder: (context, box) {
              final k = box.maxWidth / 320;
              return Stack(children: [
                Positioned(
                  left: 0,
                  right: 0,
                  top: (150 - 38) * k,
                  child: Center(child: Text(metric.fmt(value), style: numStyle(c.text, 58 * k))),
                ),
                Positioned(
                  left: 0,
                  right: 0,
                  top: (150 + 24) * k,
                  child: Center(child: Text(metric.unit, style: TextStyle(color: c.muted, fontSize: 13 * k, fontWeight: FontWeight.w600))),
                ),
              ]);
            }),
          ),
        ),
      ),
    );
  }
}

class _GaugePainter extends CustomPainter {
  _GaugePainter(this.m, this.frac, this.color, this.c);
  final Metric m;
  final double frac;
  final Color color;
  final AppColors c;
  static const a0 = 135 * math.pi / 180, sweep = 270 * math.pi / 180;

  @override
  void paint(Canvas canvas, Size s) {
    final k = s.width / 320;
    final center = Offset(160 * k, 150 * k);
    final r = 122 * k;
    final rect = Rect.fromCircle(center: center, radius: r);
    Paint stroke(Color col, [double a = 1]) => Paint()
      ..style = PaintingStyle.stroke
      ..strokeWidth = 20 * k
      ..strokeCap = StrokeCap.round
      ..color = col.withValues(alpha: a);
    canvas.drawArc(rect, a0, sweep, false, stroke(c.track));
    final span = m.max - m.min;
    final hiFrom = m.badFrom ?? m.redFrom;
    if (hiFrom != null) {
      final f = ((hiFrom - m.min) / span).clamp(0.0, 1.0);
      if (f < 1) canvas.drawArc(rect, a0 + sweep * f, sweep * (1 - f), false, stroke(c.bad, 0.2));
    }
    if (m.badBelow != null) {
      final f = ((m.badBelow! - m.min) / span).clamp(0.0, 1.0);
      if (f > 0) canvas.drawArc(rect, a0, sweep * f, false, stroke(c.bad, 0.2));
    }
    if (frac > 0.002) canvas.drawArc(rect, a0, sweep * frac, false, stroke(color));
    for (var i = 0; i <= 5; i++) {
      final ang = a0 + sweep * i / 5;
      final p = center + Offset(math.cos(ang), math.sin(ang)) * (r - 28 * k);
      final v = m.min + span * i / 5;
      final label = m.id == 'rpm' ? (v / 1000).toStringAsFixed(0) : v.round().toString();
      final tp = TextPainter(
        text: TextSpan(text: label, style: TextStyle(color: c.dim, fontSize: 12 * k, fontWeight: FontWeight.w600)),
        textDirection: TextDirection.ltr,
      )..layout();
      tp.paint(canvas, p - Offset(tp.width / 2, tp.height / 2));
    }
  }

  @override
  bool shouldRepaint(_GaugePainter o) => o.frac != frac || o.color != color || o.m != m || o.c != c;
}
