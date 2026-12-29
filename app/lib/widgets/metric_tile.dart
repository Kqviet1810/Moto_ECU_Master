import 'package:flutter/material.dart';
import '../core/metrics.dart';
import '../theme.dart';
import 'common.dart';

/// Ô chỉ số như web: biểu tượng, tên, số lớn + đơn vị, biểu đồ nhỏ 30 giây, dải thấp/cao.
/// `value == null` → `--`; `candidate` → dấu `?`; ngưỡng cảnh báo đổi màu số và biểu đồ.
class MetricTile extends StatelessWidget {
  const MetricTile({super.key, required this.metric, this.value, this.candidate = false, this.history = const [], this.lo, this.hi, this.stale = false, this.onTap});
  final Metric metric;
  final num? value;
  final bool candidate, stale;
  final List<double> history; // 30 giây gần nhất
  final double? lo, hi;
  final VoidCallback? onTap;

  @override
  Widget build(BuildContext context) {
    final c = context.c;
    final lv = metric.level(value);
    final tone = lv == Level.bad ? Tone.bad : (lv == Level.warn ? Tone.warn : Tone.accent);
    final col = lv == Level.bad ? c.bad : (lv == Level.warn ? c.warn : c.accent);
    final valColor = value == null ? c.dim : (lv == Level.ok || lv == Level.none ? c.text : col);
    return Opacity(
      opacity: stale ? 0.35 : 1,
      child: AppCard(
        padding: const EdgeInsets.all(14),
        onTap: onTap,
        child: Column(crossAxisAlignment: CrossAxisAlignment.start, mainAxisSize: MainAxisSize.min, children: [
          Row(mainAxisAlignment: MainAxisAlignment.spaceBetween, children: [
            BadgeIcon(metric.icon, tone: tone, size: 34),
            if (candidate && value != null)
              Tooltip(message: 'Giá trị ứng viên: chưa đối chiếu với xe thật', child: Text('?', style: TextStyle(color: c.warn, fontSize: 18, fontWeight: FontWeight.w800))),
          ]),
          const SizedBox(height: 10),
          Text(metric.name, maxLines: 1, overflow: TextOverflow.ellipsis, style: TextStyle(fontSize: 12.5, fontWeight: FontWeight.w600, color: c.muted)),
          Row(crossAxisAlignment: CrossAxisAlignment.baseline, textBaseline: TextBaseline.alphabetic, children: [
            Flexible(child: FittedBox(fit: BoxFit.scaleDown, alignment: Alignment.centerLeft, child: Text(metric.fmt(value), style: numStyle(valColor, 32)))),
            if (metric.unit.isNotEmpty) Padding(padding: const EdgeInsets.only(left: 4), child: Text(metric.unit, style: TextStyle(fontSize: 13, fontWeight: FontWeight.w600, color: c.dim))),
          ]),
          const SizedBox(height: 6),
          SizedBox(height: 34, width: double.infinity, child: CustomPaint(painter: _SparkPainter(history, metric, col))),
          SizedBox(
            height: 16,
            child: Row(mainAxisAlignment: MainAxisAlignment.spaceBetween, children: [
              Text(lo == null ? '' : 'Thấp ${metric.fmt(lo)}', style: TextStyle(fontSize: 11.5, color: c.dim)),
              Text(hi == null ? '' : 'Cao ${metric.fmt(hi)}', style: TextStyle(fontSize: 11.5, color: c.dim)),
            ]),
          ),
        ]),
      ),
    );
  }
}

class _SparkPainter extends CustomPainter {
  _SparkPainter(this.pts, this.m, this.col);
  final List<double> pts;
  final Metric m;
  final Color col;
  @override
  void paint(Canvas canvas, Size s) {
    if (pts.length < 2) return;
    var lo = pts.reduce((a, b) => a < b ? a : b), hi = pts.reduce((a, b) => a > b ? a : b);
    final minSpan = (m.max - m.min) * 0.05; // thấy được dao động nhỏ
    if (hi - lo < minSpan) {
      final mid = (hi + lo) / 2;
      lo = mid - minSpan / 2;
      hi = mid + minSpan / 2;
    }
    final line = Path();
    for (var i = 0; i < pts.length; i++) {
      final x = s.width * i / (pts.length - 1);
      final y = s.height * (31 - (pts[i] - lo) / (hi - lo) * 28) / 34;
      i == 0 ? line.moveTo(x, y) : line.lineTo(x, y);
    }
    final area = Path.from(line)..lineTo(s.width, s.height)..lineTo(0, s.height)..close();
    canvas.drawPath(area, Paint()..color = col.withValues(alpha: 0.12));
    canvas.drawPath(line, Paint()..style = PaintingStyle.stroke..strokeWidth = 2..strokeJoin = StrokeJoin.round..strokeCap = StrokeCap.round..color = col);
  }

  @override
  bool shouldRepaint(_SparkPainter o) => o.pts != pts || o.col != col;
}
