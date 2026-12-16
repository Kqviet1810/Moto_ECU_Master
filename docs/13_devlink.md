# 13. DevLink: nạp firmware và đọc/gõ Serial qua WiFi

Kênh **chỉ dành cho phát triển**, để máy tính (và Claude trong VS Code) làm việc với board không cần cáp.
Ẩn hoàn toàn khỏi bản phát hành bằng `-DFEATURE_DEVLINK=0` (hoặc sửa `src/config/build_flags.h`).

**Chưa chạy trên phần cứng.** Đã kiểm trên máy tính: công cụ `devlink.mjs` nói chuyện với đúng mã C++ của thiết bị
(`tools/web_tests/e2e_devlink.mjs`): nạp đúng từng byte, đọc/gõ console, từ chối mã sai.

## 1. Bật (một lần, phải có cáp USB)
1. Nạp firmware mới bằng cáp: `bash tools/board/flash.sh headless` (hoặc `esp32s3`). Lần đầu **bắt buộc** bằng cáp vì bảng phân vùng đổi.
2. Mở Serial (115200) rồi gõ:
   ```
   :wifi sta "Tên WiFi nhà" "mật khẩu"     (hoặc  :wifi ap  nếu máy tính vào WiFi do board phát)
   :dev on
   :dev                                    in ra tên máy và mã 32 ký tự
   ```
   Board khởi động lại sau mỗi lệnh đổi cấu hình. Mật khẩu WiFi chỉ nằm trong chip, không nằm trong repo.
3. Trên máy tính:
   ```
   node tools/dev/devlink.mjs config --host motoecu-xxxx.local --token <mã>
   ```
   Cấu hình lưu ở `~/.motoecu-dev.json` (ngoài repo). Nếu `.local` không phân giải được thì dùng địa chỉ IP.

## 2. Dùng
| Việc | Lệnh |
|---|---|
| Xem thông tin board (bản firmware, RAM, WiFi) | `node tools/dev/devlink.mjs info` |
| Xem Serial (cả 16 KB gần nhất, rồi theo dõi tiếp) | `node tools/dev/devlink.mjs log` |
| Gõ một lệnh và đọc trả lời | `node tools/dev/devlink.mjs run ":info"` |
| Chạy bài kiểm tra của `hwtest` | `node tools/dev/devlink.mjs run "all" --until "[XONG]"` |
| Build rồi nạp | `node tools/dev/devlink.mjs flash --env headless --build` |
| Nạp tệp có sẵn | `node tools/dev/devlink.mjs flash <firmware.bin>` |
| Khởi động lại | `node tools/dev/devlink.mjs reboot` |

## 3. Lưới an toàn khi nạp không dây
* Công cụ từ chối tệp không phải ảnh ứng dụng, và bản **không có DevLink** (nạp xong sẽ mất đường không dây) trừ khi thêm `--force`.
* Thiết bị ngắt ECU trước khi ghi; kiểm chữ ký và SHA-256 rồi mới chuyển khe khởi động. Đứt giữa chừng thì bản cũ vẫn chạy.
* Bản mới khởi động quá 3 lần mà chưa chạy ổn 30 giây thì **tự quay về bản trước**.
  Không cứu được trường hợp bản mới chạy ổn nhưng WiFi hỏng: khi đó dùng cáp USB.

## 4. Bảo mật
* Mặc định **tắt**. Chỉ bật được từ console (USB, hoặc DevLink đang mở), trang web không bật được.
* Mã 32 ký tự sinh ngẫu nhiên trong chip, **không đi qua mạng**: hai bên chứng minh cho nhau bằng HMAC-SHA256.
* Ảnh firmware được ký bằng mã đó. Console truyền **không mã hóa**: chỉ dùng trong mạng nhà, không dùng WiFi công cộng.
* `:newkey` đổi mã (và cả mã ghép nối web).

## 5. Định dạng (cổng TCP 3333)
Khung: `loại u8 | độ dài u32 LE | dữ liệu` (tối đa 4096).

| Loại | Chiều | Nội dung |
|---|---|---|
| `01 HELLO` | board → | nonce 16 byte, phiên bản 1 |
| `02 AUTH` | → board | cnonce 16 byte, HMAC(mã, "devlink-auth" ‖ nonce ‖ cnonce) |
| `03 AUTH_OK` | board → | HMAC(mã, "devlink-ok" ‖ cnonce ‖ nonce) |
| `04 ERR` | board → | câu báo lỗi UTF-8 |
| `10/11 INFO` | hai chiều | JSON thông tin board |
| `20 INPUT` | → board | chữ gõ vào console |
| `21 LOG_SUB`, `22 LOG` | → board, board → | đăng ký và nhận console |
| `30 FLASH_BEGIN` | → board | cỡ u32, SHA-256, HMAC(mã, "devlink-fw" ‖ nonce ‖ cnonce ‖ cỡ ‖ SHA) |
| `31 FLASH_DATA`, `33 ACK` | → board, board → | dữ liệu; ACK mỗi 64 KB (số byte đã ghi) |
| `32 FLASH_END`, `34 FLASH_OK` | → board, board → | chốt ảnh |
| `40 REBOOT` | → board | khởi động lại |
