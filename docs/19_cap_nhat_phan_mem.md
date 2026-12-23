# 19. Cập nhật phần mềm cho máy khách (V1.1, 2026-12-22)

Khách tự cập nhật ngay trên màn hình: **Cài đặt → Cập nhật**. DevLink (docs/13) chỉ để phát triển và **tắt hẳn** ở bản bán ra.

## 1. Khách dùng thế nào
| Nguồn | Cách làm |
|---|---|
| **Thẻ SD** | Tải tệp `oc-X.Y.Z.ocfw` về, chép vào thẻ SD (thư mục gốc hoặc `/update`), cắm vào máy → Cập nhật → "Cập nhật từ thẻ SD" → "Cập nhật ngay". |
| **WiFi** | Máy đã nối WiFi nhà có Internet → "Kiểm tra bản mới qua WiFi" → "Cập nhật ngay". Máy hỏi `latest.json` ở GitHub Releases, tải gói rồi cài. |

Đang ghi thì màn hình khóa nút Quay lại / đổi mục; có nút Hủy. Xong thì tự khởi động lại.
ECU được ngắt trước khi ghi (cùng hàm `onOtaStart` với DevLink).

## 1b. Tự kiểm tra và tải ngầm (2026-12-23)
GitHub không gọi được vào máy (máy nằm sau WiFi nhà), nên **máy tự hỏi GitHub**:
1. Bật sẵn (công tắc "Tự kiểm tra bản mới" ở Cài đặt → Cập nhật, lưu trong NVS, namespace `upd`). Lần đầu 90 giây sau khi bật máy, rồi mỗi 6 giờ.
2. Điều kiện: đã vào WiFi nhà, ECU không được dùng (`canBackgroundUpdate()` trong .ino: không dò/không kết nối/không bench), còn ≥ 48 KB khối trống.
3. Có bản mới thì tải luôn, ghi vào **khe còn lại**, kiểm chữ ký + SHA-256 như bình thường, nhưng **không chuyển khe khởi động** (`FwInstaller::finish(false)` đặt lại khe đang chạy). Lúc này trạng thái `US_READY`; nhãn khe và số bản lưu NVS (`stg`, `stl`) để sau khi tắt máy bật lại vẫn báo.
4. Màn hình chính hiện thông báo "Đã tải xong bản cập nhật mới" với [Cập nhật] / [Để sau]. [Cập nhật] mở trang Cập nhật và gọi `FwInstaller::activateStaged()` (đặt khe khởi động + đánh dấu chờ xác nhận 30 giây như cài thường), rồi tự khởi động lại.
5. Đang tải ngầm mà ECU bắt đầu kết nối, mất WiFi, hoặc người dùng bấm Hủy thì dừng êm và hủy phần đã tải; Hủy tay thì để yên 24 giờ. Lỗi mạng: im lặng, thử lại sau 30 phút. **Không bao giờ tự cài hay tự khởi động lại.**
Tắt công tắc thì máy không hỏi GitHub nữa (vẫn cập nhật tay được). Kiểm tra giao diện: `tools/ui_preview/sim_shot.cpp` (ảnh `150_…`–`154_…`). **Chưa chạy trên board thật.**

## 2. Cơ chế an toàn
* **Gói `.ocfw`** = đầu 128 byte + ảnh ứng dụng ESP32 (định dạng ở đầu `tools/release/sign_fw.py` và `src/update/fw_package.h`).
* **Chữ ký ECDSA P-256 / SHA-256** phủ 64 byte đầu (đã gồm SHA-256 của ảnh). Khóa công khai nằm trong firmware (`src/update/update_pubkey.h`); máy kiểm chữ ký **trước khi tin bất cứ trường nào** của đầu gói.
* Từ chối: sai đầu/chip/sản phẩm, sai chữ ký, **số bản không mới hơn** bản đang chạy, ảnh lớn hơn khe, dữ liệu thừa/thiếu, SHA-256 không khớp. Chỉ khi mọi thứ khớp mới chuyển khe khởi động.
* Ghi sang **khe app còn lại** (hai khe, mỗi khe 0x1F0000 byte). Mất điện giữa chừng thì bản cũ vẫn chạy.
* Bản mới khởi động quá 3 lần mà chưa chạy ổn 30 giây thì **tự quay về bản cũ** (`devBootCheck` / `devHealthTick`, luôn có mặt kể cả khi tắt DevLink).
* **WiFi: TLS không kiểm chứng chứng chỉ máy chủ** (`setInsecure`, đỡ tốn flash cho gói chứng chỉ gốc). Tính xác thực do chữ ký bảo đảm: kẻ chặn đường truyền có thể làm cập nhật thất bại, không thể cài mã của họ. `latest.json` chỉ cho biết có bản mới; tên tệp được lọc (`safeFileName`), địa chỉ tải cố định trong firmware.
* Cài đặt người dùng (NVS) và dữ liệu trên thẻ SD giữ nguyên.

## 3. Khóa ký: QUAN TRỌNG
* Tạo một lần: `py -X utf8 tools/release/make_keys.py` → khóa riêng `~/.ocddos-keys/release_p256.pem` (**ngoài repo**, repo công khai), khóa công khai ghi vào `update_pubkey.h`.
* **Sao lưu khóa riêng ở nơi an toàn.** Mất khóa thì không ký được bản mới cho các máy đã bán (máy chỉ tin khóa này); khi đó phải nạp lại từng máy bằng cáp. Lộ khóa thì ai cũng ký được bản cài lên máy: phải đổi khóa và nạp lại bằng cáp.
* Đổi khóa = `update_pubkey.h` đổi = mọi máy đã bán chỉ nhận bản ký bằng khóa mới **sau khi** được nạp cáp bản chứa khóa mới.

## 4. Quy trình phát hành một bản
1. Tăng `kFwVersion` trong `MotoECU.ino` (ví dụ `fw-1.2.0`; **phải đúng dạng x.y.z**). Máy so số bản bằng chuỗi này.
2. `pio run -e release` (bản bán ra, DevLink tắt).
3. `py -X utf8 tools/release/sign_fw.py --bin .pio/build/release/firmware.bin` → `dist/oc-1.2.0.ocfw` và `dist/latest.json`. Công cụ từ chối nếu ảnh không chứa chuỗi `kFwVersion` (tránh máy tưởng mình vẫn là bản cũ rồi cập nhật lặp).
4. Tạo **GitHub Release mới** (không phải pre-release, để thành "Latest") và tải lên **cả hai tệp**. Máy đọc
   `https://github.com/Kqviet1810/Moto_ECU_Master/releases/latest/download/latest.json`.
5. Thử: một máy thật vào Cài đặt → Cập nhật → Kiểm tra qua WiFi; kiểm số bản mới và cài thử.
Chỉ release **mới nhất** được máy thấy; đừng đánh dấu "Latest" cho bản chưa thử.

## 5. Lần đầu nạp bằng cáp (bắt buộc, một lần cho mỗi máy)
Bảng phân vùng đổi ở V1.1 (bỏ LittleFS, mỗi khe app 0x1F0000, `partitions.csv`) nên **không thể** cập nhật máy cũ qua mạng sang bản này. Nạp bản có trình cập nhật bằng cáp USB:
`pio run -e release -t upload` (hoặc `bash tools/board/flash.sh release` trong WSL). Sau lần này khách tự cập nhật được.
Muốn đổi bảng phân vùng lần nữa cũng phải nạp cáp lại, nên bảng này là bảng giao cho khách.

### Gói cho khách nạp bằng Arduino IDE
`py -X utf8 tools/release/make_arduino_package.py` → `dist/MotoECU_arduino_<số bản>.zip` (thư mục sketch `MotoECU/`: `MotoECU.ino`, `src/`, `partitions.csv`, `build_opt.h` cờ bản bán ra với DevLink tắt, `HUONG_DAN_NAP.txt`).
Khách cần Arduino IDE, core **esp32 2.0.17**, thư viện LovyanGFX 1.2.21 và NimBLE-Arduino 1.4.3, và đặt đúng menu Tools (hướng dẫn trong gói). `MotoECU.ino` có `#error` nếu quên PSRAM hoặc USB CDC On Boot.
`py -X utf8 tools/release/verify_arduino_package.py` biên dịch đúng gói này bằng PlatformIO với cờ giống Arduino IDE và báo cỡ ảnh (94,9 % khe app; 98,4 % nếu IDE không áp dụng `-fno-exceptions`). **Chưa thử bằng Arduino IDE thật.**
Số bản trong gói phải khớp bản đã ký đưa lên GitHub Release (cùng `kFwVersion`).

## 6. Giới hạn đã biết
* **Dung lượng:** bản bán ra 1.932.077 / 2.031.616 byte (95,1%): còn khoảng 99 KB. Tải qua HTTPS ngốn khoảng 150 KB so với bản không có. Đừng thêm tính năng lớn mà chưa đo.
* **WiFi cần bộ nhớ trong:** TLS cần khoảng 48 KB khối trống lớn nhất; nếu không đủ, màn hình báo "Thiếu bộ nhớ" (khởi động lại rồi thử).
* **Thẻ SD chung bus SPI với màn hình** (mượn/trả mỗi bước): cùng giả thuyết chưa thử trên board thật như phần lưu phiên (docs/16).

## 7. Việc phải thử trên board thật (chưa làm khi viết tài liệu này)
Đã kiểm: định dạng gói, chữ ký và giả mạo (Python), `fw_package.h` (23 kiểm tra PC), giao diện (ảnh mô phỏng). **Chưa chạy trên phần cứng:** kiểm chữ ký bằng mbedtls trên máy, ghi flash, tải qua HTTPS, đọc thẻ SD.
1. Nạp cáp bản `1.1.0`, mở Cài đặt → Cập nhật, mở màn hình ổn.
2. Build bản `1.1.1` (đổi tạm `kFwVersion`), ký, chép vào SD → cài; máy tự khởi động lại và báo `1.1.1`.
3. Thử xấu: tệp bị sửa 1 byte (phải báo hỏng/sai chữ ký), tệp cùng số bản (báo không mới hơn), rút thẻ giữa chừng, rút nguồn giữa chừng (máy vẫn lên bản cũ), tệp của chip khác.
4. WiFi: tạo release thử, kiểm tra, cài; thử khi mất mạng giữa chừng.
5. Bản mới cố tình hỏng khi khởi động: phải quay về bản cũ sau 3 lần.
6. Tải ngầm: đặt release mới, đợi máy tự tải (xem log `[UPD]`), kiểm tra thông báo; tắt máy giữa lúc tải xong và chưa bấm: bật lại vẫn báo, vẫn chạy bản cũ; bấm [Cập nhật] → lên bản mới; kết nối ECU giữa lúc tải: phải dừng.
