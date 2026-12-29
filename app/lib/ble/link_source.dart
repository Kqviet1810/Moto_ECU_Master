/// Nguồn dữ liệu của thiết bị: BLE thật hoặc thiết bị giả. Phần còn lại của app chỉ biết giao diện này.
abstract class LinkSource {
  Stream<List<int>> get onData;
  Future<void> open();
  Future<void> write(List<int> bytes);
  Future<void> close();
}
