// Giao thức v1 của thiết bị (docs/11_web_giao_thuc.md): mỗi thông điệp là một đối tượng JSON trên một dòng.
// Dòng không bắt đầu bằng '{' là log gỡ lỗi của firmware: bỏ qua. Loại lạ: bỏ qua.
import 'dart:convert';

/// Ghép byte (có thể bị cắt ở bất kỳ chỗ nào) thành các thông điệp JSON.
class LineJsonDecoder {
  final _buf = StringBuffer();
  static const maxLine = 4096; // chặn dòng vô tận khi mất đồng bộ

  List<Map<String, dynamic>> push(List<int> bytes) {
    final out = <Map<String, dynamic>>[];
    _buf.write(utf8.decode(bytes, allowMalformed: true));
    var s = _buf.toString();
    int nl;
    while ((nl = s.indexOf('\n')) >= 0) {
      final line = s.substring(0, nl).trim();
      s = s.substring(nl + 1);
      if (!line.startsWith('{')) continue;
      try {
        final m = jsonDecode(line);
        if (m is Map<String, dynamic>) out.add(m);
      } catch (_) {/* dòng hỏng: bỏ */}
    }
    _buf.clear();
    if (s.length <= maxLine) _buf.write(s);
    return out;
  }
}

/// Một khung `live`: giá trị theo thứ tự `metrics` của `hello`.
class LiveFrame {
  LiveFrame(this.values, this.ok, this.cand);
  final List<num> values;
  final int ok; // bit i = 1: chỉ số i hợp lệ
  final int cand; // bit i = 1: chỉ là ứng viên (chưa đối chiếu xe thật)
  bool valid(int i) => (ok >> i) & 1 == 1;
  bool candidate(int i) => (cand >> i) & 1 == 1;

  static LiveFrame? fromJson(Map<String, dynamic> m) {
    if (m['t'] != 'live' || m['v'] is! List) return null;
    return LiveFrame(
      (m['v'] as List).map((e) => e is num ? e : 0).toList(),
      (m['ok'] as num?)?.toInt() ?? 0,
      (m['cand'] as num?)?.toInt() ?? 0,
    );
  }
}

/// Lệnh được phép gửi xuống thiết bị. KHÔNG có lệnh ghi/xóa ECU.
const allowedCommands = ['ecu_connect', 'ecu_disconnect', 'ecu_cancel', 'dtc_read'];

String encodeMsg(Map<String, dynamic> m) {
  if (m['t'] == 'cmd' && !allowedCommands.contains(m['c'])) {
    throw ArgumentError('Lệnh không được phép: ${m['c']}');
  }
  return '${jsonEncode(m)}\n';
}
