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
| `23 TRACE_SUB` | → board | 1 byte: 1 = bật, 0 = tắt luồng vết ECU (mục 6). Đóng kết nối thì vết tự tắt |
| `24 TRACE` | board → | các dòng JSON của vết (có thể chứa nhiều dòng, luôn đủ dòng, kết thúc bằng `\n`) |
| `50 ST_REQ`, `51 ST_RESP` | → board, board → | một dòng JSON `{"t":"st","op":..,"rq":..}` tới thẻ nhớ / trả lời (cùng giao thức `st` của web, `11_web_giao_thuc.md`) |
| `40 REBOOT` | → board | khởi động lại |

## 6. Vết ECU: để Claude đọc cuộc trò chuyện thiết bị ↔ ECU và kiểm tra độ chính xác
**Mục đích:** ESP32 chỉ đọc và giải mã; người xác nhận con số có đúng không là Claude trong VS Code, bằng cách đọc **từng khung
TX/RX thật** cùng **từng giá trị đã giải mã** rồi so với số đọc được trên đồng hồ / máy chẩn đoán.
Chưa thử trên board; đã thử đầu-cuối trên PC với ECU mô phỏng (`tools/web_tests/e2e_devlink.mjs`, `trace_tests.mjs`, `link_tests.cpp`).

### 6.1 Việc Claude làm (một vòng hiệu chỉnh)
1. Xe đã nối, bố cục đã chọn. Chạy `node tools/dev/devlink.mjs trace --seconds 40 --ref rpm=1500,ect=62` trong lúc **người dùng đọc số trên đồng hồ / máy chẩn đoán** và giữ ổn định
   (ví dụ không đạp ga). Con số `--ref` là số đọc được **cùng lúc**.
2. Công cụ in vết trực tiếp, lưu vào `~/.motoecu-traces/trace-<giờ>.jsonl` (ngoài repo, chỉ chủ sở hữu đọc được), rồi in:
   * **Thống kê đường truyền**: số khung TX/RX, echo, khung sai checksum hoặc độ dài, TX không có trả lời, độ trễ, bảng đã gặp.
   * **Từng byte** của payload bảng chính: hằng hay đổi, đang ánh xạ cho tín hiệu nào. Byte đổi mà không có tên là ứng viên cho tín hiệu chưa biết.
   * **Tự kiểm giải mã**: tính lại mọi giá trị bằng JavaScript độc lập từ payload + bố cục; lệch với firmware nghĩa là lỗi giải mã.
   * **Đối chiếu tham chiếu**: trung vị, min, max từng tín hiệu so với `--ref`, ĐẠT / KHÔNG ĐẠT theo dung sai, gợi ý (sai hệ số hay lệch cố định).
3. Hiệu chỉnh hệ số khi có chuỗi tham chiếu thay đổi (để máy nóng dần, hoặc tăng ga từng nấc): người dùng ghi `ref.csv` (`t_s,rpm,ect`, `t_s` = giây kể từ lúc bắt đầu vết),
   rồi `node tools/dev/devlink.mjs calibrate <vết>.jsonl --ref-file ref.csv --signal rpm`: hồi quy từng byte / cặp byte, in `tham chiếu ≈ scale × thô + bias` kèm R².
4. Sửa `profiles/profile_db.cpp` (hệ số, bố cục), build, nạp `flash`, lặp lại. Chỉ chuyển `CONF_CANDIDATE` thành `CONF_CONFIRMED` khi có đối chiếu độc lập ở **nhiều điểm đo khác nhau**.

**Giới hạn cần nhớ:** vết chứng minh được *firmware giải mã đúng như bố cục khai báo* và *bố cục nào khớp dữ liệu hơn*; còn *con số có đúng với xe không* thì chỉ
đồng hồ / máy chẩn đoán độc lập chứng minh được. Một điểm đo không phân biệt được sai hệ số với sai bias; cần hai điểm trở lên. Khi nhiều đại lượng cùng đổi một lúc
thì `calibrate` cảnh báo (không biết byte nào là của tín hiệu nào): phải đổi **một** đại lượng mỗi lần.

### 6.2 Lệnh
| Việc | Lệnh |
|---|---|
| Ghi vết trực tiếp | `devlink.mjs trace [--seconds N] [--out tệp] [--show tx,rx,val,link,lay] [--quiet] [--until regex] [--count N]` |
| Ghi và đối chiếu ngay | `devlink.mjs trace --seconds 40 --ref rpm=1500,ect=62 [--tol rpm=40]` (thoát mã 1 nếu có tín hiệu lệch) |
| Phân tích một vết | `devlink.mjs analyze vet.jsonl [--json]` |
| Đối chiếu một vết đã lưu | `devlink.mjs check vet.jsonl --ref rpm=1500,batt=12.6 [--from 10 --to 40]` (giây kể từ đầu vết) |
| Tìm hệ số | `devlink.mjs calibrate vet.jsonl --ref-file ref.csv --signal ect` |
| Liệt kê xe, phiên đã ghi trên thẻ nhớ | `devlink.mjs sessions` |
| Tải một phiên về máy | `devlink.mjs pull --latest` hoặc `pull --vid v0001 --seq 3 [--out thư-mục]` (kiểm CRC32 từng đoạn) |

Tên tín hiệu: `rpm tps tps_v ect ect_v eot iat iat_v map map_v vbat (batt, volt) speed inj ign o2`. Dung sai mặc định: RPM 3 % (tối thiểu 50), nhiệt độ 2 °C, TPS 3 %, MAP 3 kPa, ắc quy 0,2 V, tốc độ 2 km/h.

### 6.3 Định dạng vết (NDJSON, mỗi dòng một đối tượng, `k` = loại)
Đồng hồ `t` là mili-giây của đường truyền (ECU mô phỏng chạy theo đồng hồ ảo). Công cụ thêm `w` = mili-giây theo đồng hồ máy tính lúc nhận (trễ mạng vài chục ms) để ghép với số đọc tay.

| `k` | Khi nào | Trường chính |
|---|---|---|
| `start` | lúc bật vết | `v` phiên bản định dạng, `clock` |
| `link` | khi trạng thái dò / bố cục / mã lỗi đổi (và một bản nền lúc bật) | `st`, `stg`, `fail`, `att`, `wake`, `tim`, `echo`, `ecm`, `profile`, `tables`, `primary`, `verdict`, `lay`, `conf`/`cand`, `rank` = điểm từng bố cục, `dtc` |
| `lay` | khi bố cục đang dùng đổi | `id`, `table`, `min`, `f` = `[tín hiệu, byte, số byte, scale, bias, "K"/"C"/"R", naFF]`, `c` = byte chữ ký |
| `tx`, `rx` | mỗi khung trên dây K | `t`, `n` đếm, `len`, `h` hex (tối đa 96 byte, quá thì `cut`:1). Đường K một dây nên RX thường mở đầu bằng **echo** của khung vừa gửi |
| `pulse`, `mark` | xung đánh thức; đầu phiên | `lo`, `hi` (ms) |
| `val` | mỗi lần đọc xong bảng chính | `p` payload hex dùng để giải mã, `lay`, `cf` bố cục chắc chắn, `s` = `{tín hiệu: [giá trị, "K"|"C"]}` |
| `drop` | vòng đệm đầy | `n` bản ghi đã mất (người đọc chậm; không bao giờ cụt dòng) |

### 6.4 Chi phí và an toàn
* Vòng đệm 32 KB trong PSRAM; khi **không ai đăng ký thì tắt hẳn** (mỗi khung chỉ kiểm một cờ). Đóng kết nối là tự tắt.
* Tốc độ: khoảng 30 khung/giây × vài trăm byte là dưới 100 KB/s, thừa cho WiFi; nếu mạng nghẽn thì vòng đệm đầy và vết ghi `drop` chứ không làm chậm ECU.
* Vết **chỉ đọc**: không thêm lệnh nào gửi tới ECU. Chỉ đi qua DevLink đã xác thực bằng mã bí mật.
* Vết có thể chứa mã ECM và dữ liệu xe: để ngoài repo (mặc định `~/.motoecu-traces/`), không dán lên chỗ công khai.
* Thẻ nhớ: `sessions` và `pull` chỉ đọc; lệnh sửa / xóa vẫn chỉ có trên web và màn hình, nơi người dùng bấm xác nhận.
