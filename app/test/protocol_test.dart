import 'dart:convert';
import 'package:flutter_test/flutter_test.dart';
import 'package:ocddos_app/ble/protocol.dart';
import 'package:ocddos_app/ble/sim_source.dart';

void main() {
  test('ghép dòng khi gói bị cắt giữa chừng, bỏ log và dòng hỏng', () {
    final d = LineJsonDecoder();
    final all = utf8.encode('boot log\n{"t":"pong","id":7}\n{hong\n{"t":"live","v":[1],"ok":1,"cand":0}\n');
    final got = <Map<String, dynamic>>[];
    for (var i = 0; i < all.length; i += 5) {
      got.addAll(d.push(all.sublist(i, i + 5 > all.length ? all.length : i + 5)));
    }
    expect(got.map((m) => m['t']), ['pong', 'live']);
  });

  test('LiveFrame đọc mặt nạ hợp lệ/ứng viên', () {
    final f = LiveFrame.fromJson({'t': 'live', 'v': [1650, 38.2], 'ok': 1, 'cand': 2})!;
    expect(f.valid(0), isTrue);
    expect(f.valid(1), isFalse);
    expect(f.candidate(1), isTrue);
    expect(LiveFrame.fromJson({'t': 'pong'}), isNull);
  });

  test('không thể gửi lệnh ghi/xóa ECU', () {
    expect(() => encodeMsg({'t': 'cmd', 'c': 'ecu_write'}), throwsArgumentError);
    expect(() => encodeMsg({'t': 'cmd', 'c': 'erase'}), throwsArgumentError);
    expect(encodeMsg({'t': 'cmd', 'c': 'dtc_read'}), endsWith('\n'));
  });

  test('SimSource: hi -> hello (sim=true), sub -> live, lệnh lạ bị từ chối', () async {
    final s = SimSource(hz: 50);
    final dec = LineJsonDecoder();
    final msgs = <Map<String, dynamic>>[];
    s.onData.listen((b) => msgs.addAll(dec.push(b)));
    await s.write(utf8.encode(encodeMsg({'t': 'hi', 'proto': 1})));
    await s.write(utf8.encode(encodeMsg({'t': 'sub', 'hz': 50})));
    await s.write(utf8.encode('{"t":"cmd","c":"ecu_write"}\n'));
    await Future<void>.delayed(const Duration(milliseconds: 200));
    await s.close();
    final hello = msgs.firstWhere((m) => m['t'] == 'hello');
    expect(hello['sim'], isTrue);
    expect(msgs.where((m) => m['t'] == 'live').length, greaterThan(3));
    expect(msgs.any((m) => m['t'] == 'err' && m['code'] == 'cmd_denied'), isTrue);
    final live = LiveFrame.fromJson(msgs.firstWhere((m) => m['t'] == 'live'))!;
    expect(live.values.length, (hello['metrics'] as List).length);
  });
}
