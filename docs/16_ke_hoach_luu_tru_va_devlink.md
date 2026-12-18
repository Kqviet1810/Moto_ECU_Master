# 16. Lưu trữ thẻ SD, EEPROM, trang kết nối, DevLink đầy đủ

## 0. Trạng thái thực hiện (cập nhật 2026-12-17)
| Bước (mục 10) | Trạng thái |
|---|---|
| 1. Trang Kết nối ECU trên web | xong |
| 2. Lớp lưu trữ C++ thuần + kiểm thử PC | **xong**: `src/storage/` (`store`, `recorder`, `storage_api`, `ui_bridge`), `tools/pc_tests/storage_tests.cpp` (274 kiểm tra, gồm cắt điện ở MỌI thao tác ghi, chạy cả với ASan/UBSan) |
| 3. Nối vào firmware | **xong, chưa thử trên board**: `src/storage_hw/` (`ArduinoFs` trên SD hoặc LittleFS, mượn bus SPI từ màn hình bằng `lcd.releaseBus()/initBus()`), `EcuService::setChatHook` chụp chat hex, ghi phiên tự động trong `loop()` |
| 4. "Xe của tôi" + trang Lưu trữ | **xong**: HMI (tab "Lưu trữ" trong Thiết bị và kết nối: dung lượng, danh sách xe, phiên, ghim / xóa / xóa sạch hỏi hai lần, công tắc ghi phiên mô phỏng) và web (`#/store`, mở từ trang Lịch sử: xem, ghim, đổi tên, xóa, tải từng tệp hoặc cả phiên .zip). **Đổi tên xe chỉ làm trên web** (bàn phím HMI chưa có chữ có dấu) |
| 5. DevLink trace | **xong, chưa thử trên board**: luồng vết ECU (`src/dev/trace.*`, khung 0x23/0x24), thẻ nhớ qua DevLink (0x50/0x51), `devlink.mjs trace / analyze / check / calibrate / sessions / pull` (docs/13 mục 6). **Còn lại:** trang "Vết" trên web và `web/knowledge/` (trạng thái giải mã từng byte) |
| 6. EEPROM | chưa làm |
| 7. Sao lưu zip / Google Drive | zip từng phiên đã có trên web; Google Drive chưa làm |

**Chưa thử trên board thật (phải thử trước khi tin):** (a) dùng chung bus SPI giữa LCD, cảm ứng và SD: nếu màn hình / cảm ứng hỏng sau khi có thẻ thì build với `-DFEATURE_SD_STORE=0` (chỉ dùng LittleFS); (b) tốc độ SD 20 MHz (tự hạ 4 MHz nếu không khởi tạo được); (c) `lcd.releaseBus()` + `SPI.end()/begin()` mỗi khung hình có làm giật màn hình không; (d) mất điện thật khi đang ghi. Thẻ chỉ nhận lúc khởi động (không cắm nóng).
Không có thẻ → lưu vào LittleFS (192 KB, giữ 3 phiên, đoạn chat ≤ 24 KB). ECU không bao giờ bị dừng vì lỗi lưu trữ. Mặc định **không** lưu phiên ECU mô phỏng (bật ở công tắc trên HMI / web).

Phần dưới là thiết kế gốc đã được duyệt.

## 1. Sự thật về phần cứng (đã kiểm trong repo)
- **Thẻ SD 8 GB**: chân CS = G9, dùng chung bus SPI với màn hình (40 MHz) và cảm ứng; SD phải chạy ≤ 25 MHz nên cần khóa bus khi đổi thiết bị.
  Thẻ 8 GB là SDHC → định dạng **FAT32**, tháo ra cắm vào máy tính đọc được ngay. Hiện firmware chỉ giữ G9 ở mức cao; `hwtest` có lệnh `sd` nhưng chưa chạy trên board.
- **EEPROM AT24C02** (I²C, chung bus với INA219 / ADS1115): chỉ **256 byte**. Sơ đồ rev 1.0 ghi chân WP để hở (cần nối GND hoặc xác nhận lại ở sơ đồ mới).
- **Không có RTC**: giờ trên máy là giờ người dùng chỉnh tay, mất khi cắt điện. Mọi tệp lưu phải có **số thứ tự phiên + thời gian từ lúc bật máy**, và chỉ ghi giờ thật khi web / điện thoại vừa đồng bộ giờ.
- Nhật ký thô hiện nằm ở LittleFS 192 KB (`/rawlog.txt` + bản trước), định dạng khớp từng byte với `tools/ecu_sim/replay_log.py`. Giữ nguyên định dạng này khi chuyển sang SD.
- Dữ liệu trên web hiện ở **trình duyệt** (IndexedDB `moto-sessions`, localStorage cho xe), chưa có trên thiết bị. Đổi trình duyệt / máy là mất.

## 2. Cấu trúc thẻ SD (đề xuất)
Dữ liệu thật rất nhỏ (một phiên khoảng 50–300 KB), 8 GB dư rất nhiều. Vấn đề không phải dung lượng mà là **gọn, an toàn khi mất điện, dễ tải về**. Chỉ dùng tệp văn bản (JSON, CSV, hex) để đọc được bằng mọi công cụ.
```
/MOTOECU/
  device.json                      id thiết bị, phiên bản định dạng, số phiên đã ghi
  vehicles/<vid>/
    vehicle.json                   "Xe của tôi": tên, dòng, đời, ghi chú, (biển số nếu người dùng nhập), ngày thêm
    profile.json                   hồ sơ ECU gộp thông minh (mục 3)
    sessions/<seq>/                seq = 000123 (số thứ tự, không dựa giờ)
      meta.json                    kết quả: verdict, độ tin cậy, thời gian dò, wake/timing thắng, bản firmware + bản bộ giải mã
      chat.hex                     "đoạn chat" ngắn máy ↔ xe (mục 4)
      samples.csv                  số liệu đã giải mã, lấy mẫu thưa (1 Hz)
      dtc.json, extra.json         mã lỗi, dữ liệu phụ (điểm chấm bố cục, cân chỉnh, độ trễ, điện áp pin, cấu hình lúc đó)
  unmatched/<seq>/                 phiên dò KHÔNG ra xe: vẫn lưu chat.hex + nhật ký các lần thử, để phân tích vì sao không nhận
  pinned.json                      danh sách phiên đã ghim (không bao giờ tự xóa)
  exports/  shots/                 tệp xuất, ảnh chụp màn hình
```
Mỗi tệp JSON có `fmt` (số phiên bản định dạng) và mỗi phiên có tổng kiểm (CRC32) trong `meta.json`.

**Hạn mức tự động** (có thể chỉnh trong trang Lưu trữ): luôn chừa trống ≥ 1 GB; mỗi phiên `chat.hex` ≤ 256 KB; mỗi xe giữ đầy đủ **20 phiên gần nhất + các phiên đã ghim**, phiên cũ hơn bị rút còn `meta.json` + tóm tắt; xóa theo thứ tự cũ nhất, không đụng phiên ghim.

**An toàn mất điện**: ghi nối thêm vào cuối tệp, đóng tệp theo từng đoạn nhỏ, đóng hẳn khi kết thúc phiên; `PowerMonitor` báo sắp mất điện thì đóng phiên trước. Tệp quan trọng (`profile.json`) ghi ra tệp tạm rồi đổi tên.

**Không có thẻ / thẻ hỏng**: máy vẫn chạy, quay về vùng LittleFS 192 KB như hiện nay, hiện một biểu tượng "chưa có thẻ". Không bao giờ làm ECU dừng vì thẻ.

## 3. "Xe của tôi" và gộp thông minh thông tin phiên
Hai tầng, vì **mã ECM có thể trùng giữa nhiều xe cùng đời** (chưa biết ECU có trả số khung / VIN hay không, phải xem khi có xe thật):
1. **Hồ sơ ECU** (`profile.json`, tự động): khóa là mã ECM (ví dụ `K2CA-V11-V01`) + bố cục. Lưu: bảng dữ liệu kiểm kê được, bố cục byte, wake/timing thắng, thông số hỗ trợ, kết quả cân chỉnh. Lần dò sau thấy **trùng** thì chỉ tăng bộ đếm và thêm phiên; chỗ nào **khác** thì ghi bổ sung kèm bản ghi thay đổi (`{seq, trường, cũ, mới}`) chứ không ghi đè. Cho phép dò nhanh: thử ngay cách đã thắng lần trước.
2. **Xe của tôi** (`vehicle.json`, người dùng xác nhận): khi dò ra mã ECM đã biết, màn hình hỏi "Đây là Air Blade 2019 của bạn?" (nếu có nhiều xe cùng mã thì chọn). Xe chưa biết thì cho đặt tên.
Biển số, tên chủ xe là **dữ liệu cá nhân**: chỉ nằm trên thẻ và trên máy người dùng, không đưa vào repo, không gửi đi đâu.

## 4. "Chat hex" và dữ liệu phụ
- `chat.hex` mỗi dòng: `t_ms  TX|RX  hex  [ghi chú]`, cùng định dạng nhật ký thô hiện có. Gồm: các lần đánh thức, bắt tay, **1–2 mẫu đầu của mỗi bảng**, mọi khung lỗi / không khớp, và đoạn cuối phiên. Quá hạn mức thì chỉ giữ đầu + cuối + bất thường.
- Cần ghi thêm (người dùng chưa nhắc): **bản firmware và bản bộ giải mã** của phiên (để giải mã lại đúng bản sau này), điện áp pin lúc bắt đầu, thời gian từng bước dò, kết quả từng lần thử (lần nào thất bại vì sao), trạng thái hiệu chuẩn, ghi chú người dùng, đánh dấu "đã xuất / đã xem".

## 5. Quản lý lưu trữ trên HMI và web
- **HMI** (trang "Lưu trữ" cạnh Kết nối): thanh dung lượng, số xe / phiên, danh sách xe → phiên; nút Ghim, Xóa phiên, Xóa dữ liệu một xe, Đổi tên xe, Định dạng thẻ (hỏi hai lần).
- **Web**: cùng trang, đọc qua giao thức link v1 mở rộng: `storage.info`, `storage.list`, `storage.get` (theo khối, có CRC), `storage.del`, `storage.pin`, tải gói zip. Qua Bluetooth chậm, nên tải lớn khuyến nghị WiFi / USB mạng. Web chỉ **đọc / xóa / ghim**, mọi thứ đi qua `EcuService` như cũ và **không có lệnh ghi vào ECU**.
- Sao lưu phía web: xuất / nhập một tệp zip (không cần tài khoản).

## 6. EEPROM AT24C02 (256 byte): để làm gì
Chỉ hợp cho **dữ liệu nhỏ, phải sống sót khi xóa flash / cập nhật firmware / định dạng LittleFS**, chịu ~1 triệu lần ghi:
- định danh nhà máy: số seri, đời mạch, ngày sản xuất, mã lô (khoảng 32 byte);
- hiệu chuẩn nhà máy: hệ số đo pin (INA219 / ADS1115), bản sao hiệu chuẩn cảm ứng (khoảng 40 byte);
- bộ đếm: số lần bật, số lần kết nối ECU, giờ chạy (ghi thưa, mỗi lần vài chục phút để không mòn);
- cờ "cần khôi phục" sau lỗi nặng, số phiên kế tiếp của thẻ SD (để đánh số không trùng khi đổi thẻ).
Không để ở đây: mật khẩu WiFi, mã ghép nối (để ở NVS như hiện nay), bất cứ thứ gì lớn. Cần **nối chân WP xuống GND** (hoặc xác nhận) và có CRC cho từng khối.

## 7. Đăng nhập Google: chưa cần
- **Làm được, độ khó trung bình thấp** cho phần đăng nhập (Google Identity Services, ID khách công khai, không có khóa bí mật nên chép vào repo công khai được). Muốn đồng bộ thì dùng **Google Drive `appDataFolder` của chính người dùng** (không cần máy chủ của mình). Cần người dùng tạo dự án Google Cloud và màn hình đồng ý; tôi không thể thử thay họ.
- **Nhưng chưa cần**: thiết bị làm việc ngoại tuyến (QR, Bluetooth, WiFi cục bộ, USB), ngoài đường không có mạng; tài khoản kéo theo chính sách riêng tư, xóa dữ liệu theo yêu cầu, hỗ trợ khi mất tài khoản. Thiết bị ghép nối bằng mã đã đủ định danh.
- Đề xuất: **trước mắt xuất / nhập tệp zip**; nếu sau này bán thật và cần đồng bộ thì thêm "Sao lưu lên Google Drive của bạn" là tùy chọn. Chỉ cần đăng nhập thật sự khi có chức năng đám mây (đồng bộ nhiều máy, giấy phép, chia sẻ cho thợ).

## 8. Trang Kết nối ECU trên web
Hiện: bấm kết nối xong vẫn ở lại màn chọn đường truyền. Sửa: bấm **Kết nối** → tự nhảy sang trang ECU với **các bước dò** (kiểm tra đường K → đánh thức → nhận diện → kiểm kê bảng → đoán bố cục), lần thử thứ mấy / tổng, thời gian, và khi thất bại hiện gợi ý kiểm tra giống màn hình thiết bị. Dùng chính dữ liệu `LinkInfo` đã có.

## 9. DevLink đầy đủ: "web biết gì Claude biết đó"
Hiện DevLink nạp firmware và đọc console không dây. Cần thêm một **luồng vết (trace) có cấu trúc**:
- thiết bị đẩy từng khung `{t, phiên, TX|RX, hex, nhãn}` và từng **mẫu đã giải mã** `{thông số, giá trị, trạng thái}` qua DevLink (NDJSON);
- (đã làm: `devlink.mjs trace`) ghi vào một tệp cục bộ (không đưa vào repo) để Claude đọc theo thời gian thực;
- mỗi byte của mỗi bảng có **trạng thái giải mã**: `đã xác nhận` (đối chiếu được với giá trị biết trước hoặc hai nguồn độc lập) / `ứng viên` (tin cậy bao nhiêu, bằng chứng gì) / `chưa biết` (cần phân tích sâu). Lưu trong `web/knowledge/` để web và Claude dùng chung;
- web có trang "Vết" hiện luồng này, tô xanh / vàng / xám theo trạng thái;
- vòng làm việc: Claude đọc vết → sửa bộ giải mã hoặc bố cục → build → nạp qua DevLink → xem kết quả. Nạp khi đang nối xe thì firmware đã tự ngắt ECU trước (`onOtaStart`).
Giữ nguyên ràng buộc **chỉ đọc**: không thêm lệnh nào gửi tới ECU ngoài bộ lệnh đọc đã có; mã DevLink là bí mật, không đưa vào chat hay repo.

## 10. Thứ tự đề xuất
1. Trang Kết nối ECU trên web (mục 8): nhỏ, xem được ngay trong VS Code.
2. Lớp lưu trữ C++ thuần chạy được trên PC (giao diện `Storage` + bản tệp thường), kiểm thử trên PC: cấu trúc thư mục, gộp hồ sơ, hạn mức, mất điện giả lập.
3. Nối vào firmware: SD (khóa bus SPI) + dự phòng LittleFS; ghi phiên và chat hex tự động.
4. "Xe của tôi" + trang Lưu trữ trên HMI và web.
5. DevLink trace + trang "Vết" + trạng thái giải mã.
6. EEPROM (định danh, hiệu chuẩn, bộ đếm).
7. Sao lưu zip; Google Drive chỉ khi có nhu cầu thương mại rõ.
Các bước 3, 5, 6 cần **board thật** để biết chắc (tốc độ SD khi dùng chung bus, EEPROM, rung / mất điện).
