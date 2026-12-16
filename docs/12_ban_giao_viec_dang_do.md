# 12. Bàn giao: việc đang dở (cập nhật 2026-12-15)

Mục đích: người (hoặc phiên làm việc) sau đọc tệp này là biết đang ở đâu và làm gì tiếp. Nhánh làm việc: `setup-platformio` (chưa gộp vào nhánh mặc định `claude/determined-johnson-rob9he`).

## 0. Quy ước bất di bất dịch
- **Chỉ đọc ECU.** `FEATURE_ECU_WRITE=0`, `SafetyPolicy` chặn ghi/xóa. Mọi đường mới (web, BLE, USB) phải đi qua `EcuService`, không chạm thẳng transport K-line.
- **Không bao giờ điều khiển** G37 (giữ nguồn) ngoài ý định, G19/G20 (USB). Khi thử trên bàn **không nối J1 (K-line, CAN) vào xe** với các lệnh `kline`, `pinscan`, `ecu12`, `boot`, `rst`.
- Smart App Control của Windows để bật; **không lách**. Build và nạp trong WSL (xem `docs/SETUP.md`).
- Repo công khai: không đưa email thật, khóa hay dữ liệu cá nhân vào commit. Tác giả commit dùng địa chỉ noreply của GitHub.
- Chỉ commit/push khi người dùng yêu cầu.

## 1. Việc chặn đường (làm trước)
1. **Board không bật lại sau khi thử tắt bằng SW1.** Sau khi nạp bản `headless` và giữ rồi thả SW1, board tắt, cổng USB biến mất, rồi không lên lại (Windows không thấy thiết bị 303a). Chưa xác nhận được việc tắt do firmware hay do mạch. Cần người dùng: giữ SW1 khoảng 3 giây, kiểm tra cáp, đèn STDBY/CHRG, đo 3V3 và VSYS. Nếu không bật lại được bằng SW1 thì nghi **lỗi thiết kế chốt nguồn** (SW1 → U7 → Q4 → EN_BUCK, G37 → Q14 giữ; R19 100k + C13 4,7 µF khiến EN tắt sau khoảng 0,5–1,2 s). **Không sửa code cho khớp, phải tìm nguyên nhân mạch.** Sau đó chạy lại thử tắt nguồn có ghi log đầy đủ (`tools/board`, lệnh `pwrbtn`/`poweroff`).
2. GitHub Pages đã bật và chạy: `https://kqviet1810.github.io/Moto_ECU_Master/?demo` (đăng tự động khi `web/` đổi).

## 2. Thử trên phần cứng chưa làm
Đã chạy được (hwtest `all`): chip, I²C (0x40, 0x50), EEPROM, XPT2046, CAN tự kiểm, ADC, các chân. Chưa chạy:
| Lệnh | Điều kiện |
|---|---|
| `pinscan` (chập/hở 33 chân; đã build, **chưa chạy**) | board cắm USB, J1 để hở |
| `pwrbtn`, `poweroff` | sau khi giải quyết mục 1.1 |
| `kline` (B1–B5) | cấp 12 V giới hạn dòng vào J1.1/2, GND J1.3/4, J1.7 để hở, **không nối xe** |
| `ecu12`, `boot`, `rst` | nghi Q10/Q12 (ECU_BOOT/ECU_RST) vẽ sai: cực G nối GND; cần đo bằng đồng hồ |
| `uart`, `cn1`, `lcdpins` | khi có dây/màn |
| Sạc pin (`chg`) | cần pin Li-Po |
Sau đó: nối K-line thật vào ECU/xe bằng bản `headless` (phím `k`). Chưa có byte nào đi qua dây K thật.

## 3. Web và giao tiếp (xem `docs/11_web_giao_thuc.md`)
Xong: trang web `web/`, giao thức v1, 6 đường truyền, thiết bị ảo, kiểm thử Node (12 đạt), CI.
Còn lại, theo thứ tự đề nghị:
1. **Firmware phát giao thức v1 qua USB CDC** (`hello/live/link/dtc`, nhận `hi/sub/ping/cmd`; log tách khỏi dữ liệu). Chạy thử bằng trang web trên máy tính (Web Serial), đo RTT.
2. BLE bằng NimBLE (dịch vụ kiểu Nordic UART, tên quảng bá `MotoECU…`). Thử Android Chrome và iPhone (Bluefy).
3. WiFi + WebSocket phục vụ trang nhúng, mặc định tắt; **chạy lại bài thử K-line** vì có thể lệch thời gian (luồng ECU chạy trên lõi 0). Đổi phân vùng flash (khoảng 2×1,5 MB OTA + LittleFS).
4. Thử WebUSB trên Android, sau đó cân nhắc vỏ Capacitor cho Android. **iPhone không cài được app ngoài App Store**, nên iPhone dùng web qua BLE (Bluefy) hoặc WiFi do thiết bị phát.
5. Mã QR dẫn tới trang (sau khi có link Pages); QR WiFi cho chế độ AP.
6. Kho kiến thức mã lỗi `web/knowledge/dtc.json` (đang trống, chỉ thêm mục đã đối chiếu tài liệu hoặc xe thật).
7. Thu thập dữ liệu người dùng: chỉ khi **đồng ý rõ ràng**, ẩn danh; bắt đầu bằng xuất tệp (đã có), tải lên máy chủ sau (Cloudflare Workers dự kiến).
8. Ý tưởng sau này: bản **không màn hình** (dongle) chỉ cắm vào điện thoại/máy tính; firmware đã có chế độ `HEADLESS`.

Những điều chưa kiểm chứng: Web Serial trên Android Chrome, WebUSB với ESP32-S3, Bluefy, độ trễ BLE trên iPhone, độ trễ thật của từng đường.

### Thứ tự người dùng chốt: làm web trước, giao thức sau
- Web 0.2 (2026-12-16): làm lại giao diện theo góp ý (nền sáng, bo tròn, đồng hồ cung, ô chỉ số có đồ thị nhỏ). Chờ người dùng góp ý tiếp.
- **Web 0.3** (2026-12-16): chỉnh bố cục trang Số liệu; chế độ số lớn; tự lưu phiên đo (IndexedDB) kèm mở lại, phát lại, xuất; ngưỡng cảnh báo chỉnh được có tiếng và rung; báo cáo cho thợ (in PDF, ảnh); hồ sơ xe; thư viện đời xe và ECU cho Air Blade và Vision; giải thích chỉ số và mã lỗi; icon cài ứng dụng và mã QR. Kiểm thử Node 22 mục.
  Dữ liệu ở `web/knowledge/`: mỗi mục có nguồn và mức tin cậy, **không điền đoán**. Còn thiếu: ECM ID của Air Blade 2024–2026, mã ECU Vision 2025–2026, nhiều thông số đời trước 2019, một số mốc thời gian chưa gắn đường dẫn nguồn, và **chỉ bố cục bảng 0x17 của AB125 2023 là đã kiểm trên xe thật**. Sửa `ab2023_t17` trong firmware thì sửa cả `vehicles.json` (có kiểm thử đối chiếu).
  Thêm tệp vào `web/` thì phải thêm vào danh sách `FILES` trong `sw.js` (có kiểm thử nhắc).
- Dàn ý mở rộng giao thức đã trình, **chưa được duyệt**, làm sau:
  A firmware phát giao thức qua USB Serial → B gửi ngay khi ECU trả lời, ưu tiên RPM/TPS, khung nhị phân, trang đo trễ → C BLE + WebUSB → D WiFi phát / nối hotspot điện thoại / WiFi nhà → E USB mạng (NCM, để iPhone dùng cáp) + USB MIDI → F relay, HID, ESP-NOW, WebRTC.
  Đợt E cần nâng Arduino core lên 3.x; NCM trên iPhone chưa kiểm chứng. Câu hỏi còn mở: iPhone cổng USB-C hay Lightning; có cần thêm giao thức phía xe không.

## 4. Màn hình (khi có panel)
Đối chiếu datasheet ở `docs/10_doi_chieu_man_hinh.md`. Cần kiểm: chiều và mặt tiếp xúc FPC chân 1, dòng đèn nền (ước 50–77 mA, giới hạn 90 mA), `invert`/`rgb_order`, SPI 40 MHz (chưa có datasheet ST7796U trong repo). SDO (chân 14) không nối nên không đọc được ID panel; tùy chọn nối dây sang G13.

## 5. Phần cứng cần sửa ở bản mạch sau
- Q10/Q12 (ECU_BOOT/ECU_RST): cực G nối GND trên sơ đồ, chỉ còn diode thân; cần đo rồi sửa.
- Q4 có thể thừa (một diode OR có thể thay Q4/Q14/R20/R21/R29), **cần kiểm tra ngưỡng EN của SY8089 trước**, chưa kiểm chứng.
- Cổng USB-C: CC có R 5,1 k kéo xuống nên board là thiết bị (device); điện thoại làm host sẽ cấp 5 V vào đường sạc (tới khoảng 0,44 A qua TP4056, R13 2,7 k). Cân nhắc khi dùng cáp điện thoại ↔ thiết bị.
- U14 (ADS1115) và U15 (MT3608) hiện chưa hàn.

## 6. Môi trường (hai máy Windows 11)
- Cài đặt: `docs/SETUP.md`. Build/nạp: `tools/board/install_wsl.sh`, `flash.sh`, `serial_cmd.py` (WSL Ubuntu-24.04 + usbipd-win; busid máy thứ nhất là 1-7, kiểm tra lại bằng `usbipd list`).
- PlatformIO: `espressif32@6.12.0` (core Arduino-ESP32 2.0.17, bản đã kiểm chứng); máy kia/Arduino IDE từng dùng core 3.3.12, **không giống nhau**.
- Môi trường build: `esp32s3` (chính), `hwtest`, `headless`.
- Kiểm thử PC: `make test` trong `tools/pc_tests` (955 unit, 375 mô phỏng); web: `node tools/web_tests/web_tests.mjs`.
- Mẹo: `python3` trong git-bash trên Windows là bản giả của Store, chạy Python qua WSL. Viết tập lệnh vào tệp `.sh` thay vì `bash -c` nhiều dòng.

## 7. Lịch sử nhánh `setup-platformio`
4083776 cấu hình build/CI → 81bb553 sơ đồ 2026-12-15 → 979b873 hwtest + headless → 7a783d0 sửa MAC → 2233499 đối chiếu màn hình → 78a85cb nút nguồn (chưa xác nhận trên board) → 0549e31 pinscan + tools/board → 01bce06 trang web. Bản commit này thêm tệp bàn giao.
