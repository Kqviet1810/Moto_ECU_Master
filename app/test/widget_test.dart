import 'package:flutter_test/flutter_test.dart';
import 'package:ocddos_app/ble/nus.dart';

void main() {
  test('chunkBytes cắt đúng và giữ nguyên dữ liệu', () {
    final data = List<int>.generate(45, (i) => i);
    final parts = chunkBytes(data, chunk: 20);
    expect(parts.map((p) => p.length), [20, 20, 5]);
    expect(parts.expand((p) => p).toList(), data);
    expect(chunkBytes([], chunk: 20), isEmpty);
    expect(() => chunkBytes([1], chunk: 0), throwsArgumentError);
  });

  test('describeBytes: chữ in được hiện chữ, còn lại hiện hex', () {
    expect(describeBytes('abc\r\n'.codeUnits), 'abc');
    expect(describeBytes([0x02, 0x04, 0xFA]), '02 04 fa');
    expect(describeBytes([]), '(rỗng)');
  });

  test('UUID NUS khớp firmware', () {
    expect(nusService, startsWith('6e400001'));
    expect(nusRx, startsWith('6e400002'));
    expect(nusTx, startsWith('6e400003'));
  });
}
