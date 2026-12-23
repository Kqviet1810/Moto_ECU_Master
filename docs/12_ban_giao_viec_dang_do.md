# 12. Bàn giao cho Claude ở máy kế tiếp (cập nhật 2026-12-22, cuối ngày)

Đọc hết tệp này trước khi làm. Ghi nhớ của Claude nằm riêng từng máy, nên **những gì cần nhớ đều ở đây**.
Nhánh làm việc từ 20/12: **`V1.1`** (V1 đóng băng ở commit a0d8c17, thẻ `V1`, nhánh `setup-platformio`). Các phần cũ dưới đây nhắc `setup-platformio` là trước V1.1.
**MỚI (tối 2026-12-17): board đã nối xe thật và đọc được ECU. Đọc `docs/17_ket_qua_xe_that.md` TRƯỚC**: bảng giải mã đã kiểm, việc dở (chân chống, hiệu chuẩn tốc độ), thẻ SD hỏng, các bẫy. Các dòng "chưa chạy trên board" bên dưới là cũ.
**MỚI (2026-12-22): đọc mục "Phiên 20–22/12 (V1.1)" ngay dưới đây TRƯỚC** (cập nhật phần mềm cho khách, bỏ LittleFS, dò ECU tự lặp, thương hiệu ỐC, điều tra đánh thức chập chờn).
**(2026-12-19): đọc mục "Phiên 2026-12-19" ngay dưới đây TRƯỚC**, rồi mới tới 2026-12-18 (màn hình dọc, Cài đặt mới, flash 4 MB, đèn nền, giờ SNTP).

## Phiên 23/12 — giao diện mới trên nhánh `home-teal` (MỚI NHẤT, đọc trước)
**Công cụ, cách vẽ, web mô phỏng: đọc `docs/20_giao_dien_va_cong_cu.md`.** Công việc nằm trên nhánh **`home-teal`** (tách từ `setup-platformio`), **chưa gộp vào nhánh mặc định**, người dùng chưa duyệt hết.
- Làm xong (xem được ở mô phỏng http://127.0.0.1:8090/ sau `build_sim.sh native` + `node tools/ui_preview/serve.mjs`): **Trang chủ, Kết nối ECU, Cài đặt, Thiết bị & kết nối** theo ảnh thiết kế + ảnh nền 480×320 do người dùng đưa; **hai tông màu** (Ngọc / Xanh) chọn ở Cài đặt → Màn hình → Màu giao diện (`cfg.light`); ô "Đọc ECU" trang chủ đã bỏ tô sáng theo yêu cầu.
- Kiểm: mô phỏng `SIM CHECK OK (0 loi)` ở cả hai tông (`SIM_TINT=1`); build `esp32s3` (flash **98,6 %**, còn ~28 KB; RAM 37 %), `headless` và `hwtest` đạt; `make -C tools/pc_tests test` 374/375 (vẫn là ca cũ "CONFIDENT sai" 4/600).
- **Chưa làm / chưa kiểm**: build `release` (lần chạy bị hỏng do lỡ chạy hai `pio` cùng lúc: chạy lại riêng một mình); **chưa chạy trên board thật** (tốc độ giải mã JPEG, kéo thanh độ sáng có giật không, màu thật); chưa cập nhật README; chưa áp phong cách mới cho trang Số liệu/Đọc ECU (chúng chỉ đổi màu theo tông).
- Thay đổi hành vi cần biết: nhãn không dùng bị tự bỏ khi sinh `assets.h` (tiết kiệm ~54 KB); trang Cài đặt đổi tab/nút theo bố cục mới nên **kịch bản `sim_shot.cpp` bấm theo toạ độ mới**; thanh quay lại của trang Kết nối là logo ở góc trên trái.
- Việc kế tiếp: (1) người dùng xem lại hai tông và góp ý; (2) `pio run -e release`; (3) nạp thử board, đo độ trễ; (4) khi duyệt thì gộp `home-teal` vào `setup-platformio` / nhánh mặc định; (5) cập nhật README.
- Máy này còn một tệp rỗng `tmp_edit.py` ở thư mục gốc của Git Bash (tạo nhầm khi thử shell, ngoài repo, xóa tay được).

## Phiên 20–22/12 (V1.1)
Người dùng nói bằng **tiếng Việt, rất thẳng, ghét "màu mè"/neon, chỉ chấp nhận kết quả đã kiểm**: chụp ảnh mô phỏng xem TRƯỚC khi nạp giao diện; nạp mà chưa xem là lỗi nặng.
Mọi thứ dưới đây **build được và qua test PC nhưng CHƯA chạy trên board thật** (board lúc cuối phiên không cắm USB, không trên WiFi).

### 1. Cập nhật phần mềm cho máy khách (việc lớn nhất, đọc `docs/19_cap_nhat_phan_mem.md`)
- Cài đặt → **Cập nhật**: từ thẻ SD (`.ocfw`) hoặc WiFi (GitHub Releases `releases/latest/download/latest.json`). Gói ký ECDSA P-256; máy kiểm chữ ký, số bản mới hơn, SHA-256 rồi mới chuyển khe; hỏng thì tự quay về bản cũ.
- Mã: `src/update/` (`fw_package.h` thuần, test PC; `fw_installer.*` ghi flash + mbedtls; `updater.*` luồng WiFi và bước SD trong `loop()`), giao diện `settings_body.h` (`setUpdate`), dữ liệu `UpdInfo` trong `ecu_data.h`, nối ở `MotoECU.ino` (`updateUiTick`).
- Công cụ: `tools/release/make_keys.py` (một lần), `sign_fw.py` (đóng gói + ký, ra `dist/`, không vào git). Bản bán ra: `pio run -e release` (DevLink tắt).
- **KHÓA KÝ RIÊNG CHỈ CÓ TRÊN MÁY 1**: `~/.ocddos-keys/release_p256.pem`, ngoài repo. Máy 2 **không ký được** cho tới khi người dùng chép khóa sang an toàn. Đừng tạo khóa mới (sẽ không khớp khóa công khai trong `update_pubkey.h`, và máy đã nạp sẽ từ chối).
- **Bảng phân vùng đổi** (`partitions.csv`: bỏ LittleFS, hai khe app 0x1F0000) ⇒ máy đang chạy bản cũ **phải nạp cáp một lần**; đừng thử cập nhật qua mạng sang bản này.
- Flash bản bán ra 1.932.077 / 2.031.616 (95,1 %, còn ~99 KB). Đừng thêm tính năng lớn mà chưa đo.
- **Việc phải thử trên board** (danh sách ở mục 7 của docs/19): kiểm chữ ký mbedtls, ghi flash, HTTPS, SD; GitHub Release đầu tiên người dùng tự tạo (không có công cụ `gh`).

### 2. Bỏ bộ nhớ trong (LittleFS)
Phiên đo chỉ lưu trên **thẻ SD**; không có thẻ thì không lưu (`storage_service.cpp`). Nhật ký thô ra file đã bỏ (`logBegin(toFile)` luôn false, nút "Lưu log" sẽ báo lỗi; còn nút gửi ra Serial). Người dùng báo bản cũ "đọc 2 xe là reset" giống lúc đầy bộ nhớ trong: **chưa xác nhận nguyên nhân** (chưa đọc được lý do reset vì board offline). Nếu còn reset sau khi nạp bản mới: `devlink.mjs info` có `esp_reset_reason`, và `log`.

### 3. Dò ECU: đánh thức chập chờn (người dùng đòi kết quả, không nhận giải thích)
- Phát hiện phía mình: máy chỉ dò khi bấm BẮT ĐẦU và **dừng sau 18 lần (~43 s)**, trong khi ECU hay chỉ trả lời sau 15–55 s tính từ lúc dò. Đã sửa: tối đa 72 lần/lượt (`PROBE_MAX_WAKE_ATTEMPTS`), danh sách thử ưu tiên xung 70/120 (tất cả 20 lần thành công đều dùng 70/120: 17 kiểu A, 3 kiểu B), và `EcuService::step` **tự làm lượt mới** khi hết lượt mà ECU im lặng (chỉ nguồn K-line thật; Hủy/Ngắt dừng; `setRetryRounds(n)` chỉ để test).
- Đã kiểm: đường đánh thức (`kline_transport`, `honda_session`, `prober`) **không đổi** từ 17/12 tới V1, V1 chỉ thêm chẩn đoán; xung đo đúng 70,023/120,002 ms, K nghỉ cao, không nhiễu. Vết 20/12: 22 xung A/70 y hệt thất bại rồi lần 23 thành công ⇒ không phải do độ dài xung. **Vì sao ECU sẵn sàng muộn: chưa biết** (nghi cần thời gian sau khi bật khóa điện, người dùng bác giả thuyết này; chưa có số đo từ lúc bật khóa).
- **Thí nghiệm quyết định, chưa làm**: bật khóa điện, ghi giờ, bấm BẮT ĐẦU một lần, để yên; đọc vết (`~/.motoecu-traces/`, `tools/dev/probe_diag.py`) xem nối sau bao lâu kể từ lúc bật khóa.

### 4. Giao diện thương hiệu ỐC (ốc sên cưỡi xe máy) và đơn giản hóa
- Logo ỐC thay chữ M/MOTRIX (`oc_assets.h` sinh bởi `tools/ui_preview/gen_oc_assets.py` từ `brand/oc_logo.png`); tên thương hiệu cuối cùng chưa chốt (OCDDOS chỉ là mẫu thử của người dùng).
- Cài đặt còn: Màn hình (chỉ xoay 0/180), Ô hiển thị, Vòng tua, Kết nối (Liên kết + WiFi; DevLink luôn bật ở bản dev), **Cập nhật**. Bỏ: màn dọc, giao diện sáng, trang thông tin, điều khoản/đồng ý (`sanitize()` ép). Trang ECU chỉ còn Tổng quan + Chi tiết (13 ô giải mã; dấu "~" là giá trị ước lượng IAT/INJ/IGN).
- K2C bảng 0x17: TPS hệ số 0,625, **bỏ hai hàng MAP** (chưa xác nhận trên xe).
- Còn thiếu: ghi chú trang web (`web/index.html`, `gen_web_brand.py`) và README, docs còn tên MOTRIX; đổi trang web phải xem trước (`node tools/dev/preview.mjs`) và đợi "chốt".

### 5. Công cụ và bẫy trên máy Windows này
- Chụp ảnh giao diện không cần SDL/WSL: `bash tools/ui_preview/sim_windows.sh <thư mục>` (cần đã `pio run` một lần để có LovyanGFX trong `.pio/libdeps`; g++ của scoop). Trang Cập nhật: `UI_SIM_MAIN=sim_update.cpp bash tools/ui_preview/sim_windows.sh <thư mục>`. `sim_screens.cpp` chụp mọi trang chính.
- Sinh lại nhãn/icon: `PYTHONUTF8=1 PYTHONIOENCODING=utf-8 py -X utf8 tools/ui_preview/gen_ui_assets.py` (máy này thiếu DLL cairo; script đã chịu được và dùng lại icon cũ trong `assets.h`; nhãn mới thêm ở `ui_extra.py`).
- Build: `PYTHONUTF8=1 ~/.platformio/penv/Scripts/pio.exe run -e esp32s3` (hoặc `-e release`). Nạp: `node tools/dev/devlink.mjs flash .pio/build/esp32s3/firmware.bin` (cùng mạng, board IP trước đó 192.168.1.143; **không dùng được cho máy khách**).
- Test PC trên Windows: `make build/unit_tests build/link_tests build/storage_tests` trong `tools/pc_tests` rồi chạy từng tệp `.exe` (`make test` tổng thể hỏng vì `device_native.cpp` cần `sys/select.h`: chạy trong WSL). Kết quả cuối phiên: unit 999, link 829, storage 294 đạt. Bộ giả lập ECU: `py -X utf8 tools/ecu_sim/run_tests.py --dut tools/pc_tests/build/dut_runner.exe` = 374/375 đạt.
- **Test còn trượt (thật, chưa xử lý)**: "CONFIDENT sai ≤ 0,5 % trên 600 ECU lạ" đo được 4/600 (V1 là 0/600). Nguyên nhân: bỏ hai hàng MAP của K2C 0x17 làm bố cục này dễ khớp nhầm dữ liệu ngẫu nhiên (cả 4 ca bị nhận là `k2c_t17`). Cần quyết: siết điều kiện chấm điểm hay giữ.
- `cairosvg` import ném `OSError`, không phải `ImportError` (đã vá `gen_ui_assets.py`).

### Việc kế tiếp (theo thứ tự)
1. **Người dùng cắm USB board** → nạp cáp bản `esp32s3` 1.1.0 (bảng phân vùng mới) → kiểm màn hình, vào Cập nhật.
2. Thử cập nhật từ SD với bản `1.1.1` (đổi tạm `kFwVersion`, ký, chép vào SD), rồi các ca xấu (docs/19 mục 7). Sau đó WiFi qua release thử.
3. Thí nghiệm khóa điện ở mục 3; đọc lý do reset nếu còn reset khi đọc 2 xe.
4. Xóa phiên cũ còn trong bộ nhớ trong của máy 1 (chưa hỏi người dùng xóa; bản mới bỏ LittleFS nên bảng phân vùng mới tự bỏ chúng khi nạp cáp).
5. Xử lý test "CONFIDENT sai"; đổi tên thương hiệu trong web/README/docs khi người dùng chốt tên.
6. Hỏi người dùng có muốn đẩy `V1.1`, `setup-platformio` (commit V1 chưa đẩy) và thẻ `V1` lên GitHub không. **Chưa đẩy gì** tới lúc viết dòng này.

## Phiên 2026-12-19
- **Trang chủ MOTRIX 5 ô** (`home_menu_body.h`, `home_assets.h` sinh bởi `tools/ui_preview/gen_home_assets.py`). Chọn xe đã bỏ, ECU tự nhận diện.
- **Cài đặt và Thiết bị & kết nối** viết lại chung một khung (`settings_body.h`): cột mục bên trái, bản dọc là hàng biểu tượng.
- **Kết nối ECU** (`link_v2_body.h`): bỏ tab Bố cục và chế độ kỹ thuật; bảng xếp theo số byte; mã lỗi có bảng giải thích (nghĩa mã **chưa đối chiếu sổ sửa chữa**).
- Bỏ công tắc DEMO và nguồn dữ liệu trên màn; chỉ còn nút **Dùng thử giao diện** (Thiết bị & kết nối → Thông tin).
- **SW1 là phím chức năng**, không tắt nguồn nữa. Chưa xác nhận trên board rằng cắm điện là tự chạy.
- Đã nạp cáp bản này lên board (flash 95,3 %, còn ~91 KB). Người dùng đang thử. Lần khởi động sau nạp không nhận thẻ SD.
- Phần mã mới **chưa chạy trên xe**.
- Tài liệu 01–07 và sơ đồ cũ đã gỡ (còn trong lịch sử git); sơ đồ và mạch in mới ở `docs/schematic/`, `docs/pcb/`.
- Nhánh mặc định `claude/determined-johnson-rob9he` đã được đẩy tiến bằng `setup-platformio`. Vẫn làm việc trên `setup-platformio`.

### Trạng thái cuối ngày 19/12
- Mọi thay đổi đã đẩy lên `setup-platformio` và nhánh mặc định. CI (build 3 env, test PC, test web) và GitHub Pages đạt ở commit 9eaa835.
- Mô phỏng: `SIM CHECK OK (0 loi)`. `make -C tools/pc_tests test` thoát mã 0. Flash esp32s3 95,3 %, RAM tĩnh 36,2 %.
- README trang đầu đã viết lại; khi thêm tính năng nhớ sửa bảng trạng thái trong đó.
- Board (máy 1): đã nạp bản giao diện mới (sau đó mã chỉ đổi chú thích). Lần khởi động đó không nhận thẻ SD (lưu vào LittleFS)
  và không vào được WiFi nhà đã lưu nên tự phát AP dự phòng.
- **Chỉ có trên máy 1, không lên git:** hai `git stash` (thiết kế đã bị người dùng bỏ, không cần lấy lại) và bản sao lưu flash 4 MB
  trước khi nạp. Bản sao lưu chứa mật khẩu WiFi và mã ghép nối: **không bao giờ đưa lên repo**.

### Việc kế tiếp
1. Chờ người dùng góp ý sau khi thử trên board: chạm cột mục Cài đặt, bản dọc, nút SW1, cắm điện có tự chạy không.
2. Thử giao diện mới trên xe thật (chưa làm).
3. Xem lại thẻ SD và WiFi nhà không kết nối được.
4. Hỏi người dùng: có xóa luôn docs 08–18 không (mới xóa 01–07); có thêm file LICENSE không; dòng "About" trên GitHub người dùng tự sửa.
5. Flash chỉ còn khoảng 91 KB: cân nhắc trước khi thêm nhãn hoặc tính năng.

## Phiên 2026-12-18 (tóm tắt để máy kế tiếp nhận)
**Phần cứng:** lỗi "màn chớp trắng, không chỉnh được độ sáng" là **chập thật ở mạch đèn nền** (G15 → Q7 AO3402 + R32 3,9 Ω, R31 10k kéo xuống). Người dùng đã tự sửa, màn và độ sáng chạy tốt (đã xác nhận). Mã PWM: 12 kHz, 9 bit, gamma 2,2, duty 6,5..255, bật dần sau khung hình đầu; đèn nền tắt ngay từ constructor trước `setup()` (`MotoECU.ino`: `brightnessDuty/applyBrightness/backlightFadeIn`). `hwtest` có lệnh `bltest`. Lưu ý nhầm số chân: IO15 = chân 8 của module; FPC chân 15 = RESET.

**Giao diện (`firmware/MotoECU/src/ui/`):**
- Cài đặt thiết kế lại: lưới 8 ô + trang từng nhóm (`CAT_*`); sửa nút Quay lại tràn, canh giữa MOTRIX.
- Bỏ chỉnh giờ tay; thêm "Hiển thị giờ" (`Config.showClock`, giờ SNTP qua WiFi nhà: `syncWallClock` trong .ino, `feedWallClock` trong ui). Chưa kiểm trên board.
- Xoay 180° (`Config.rot`) và **màn hình dọc 320×480** (`Config.port`, Cài đặt → Màn hình → Hướng). Mọi trang có bản dọc: `ui.h` (`portrait_`, `curW/curH`, `lcdRotation`, `syncOrient`), `portrait_body.h` (đồng hồ, Cài đặt, mở đầu, màn chào), `portrait_pages.h` (Kết nối ECU, Thiết bị và kết nối, chọn xe, điều khoản, đồng ý, bàn phím, hộp xác nhận). `.ino`: `applyOrientation()` tạo lại bộ đệm hình; màn QR ghép nối cũng có bản dọc. Cảm ứng không cần hiệu chuẩn lại (lưu ở hướng gốc, khóa Prefs `cal2`, có `calibrateInset`).
- Nhãn chữ: `gen_ui_assets.py` (`LABEL_LEVELS` 16 mức xám cho nhẹ flash; `PORTRAIT_WRAPS` sinh nhãn `*_P` ngắt dòng cho bản dọc). `assets.h` là tệp sinh ra, chạy lại `py tools/ui_preview/gen_ui_assets.py` (cần `PYTHONUTF8=1`).
- Chi tiết: `docs/15_demo_man_hinh.md` (mục Màn hình dọc), `docs/14`, `docs/16` (số liệu flash).

**Flash:** bảng phân vùng mới (`partitions.csv`): app0/app1 mỗi cái 0x1E0000 (1,875 MB), LittleFS 192 KB. **Phải nạp bằng cáp lần đầu** vì bảng phân vùng đổi (LittleFS bị định dạng lại). Dùng 91,6 % (còn ~160 KB); `storage_service.cpp` `minFreeBytes` = 48 KB. Đừng thêm nhãn/tính năng lớn mà chưa cân nhắc.

**Kiểm thử:** mô phỏng PC `tools/ui_preview/sim_shot.cpp` (ca kiểm tra + ảnh, có ca dọc `80_…`–`125_…`; `ui_sim.cpp` đã đổi cỡ bộ đệm động). Trên Windows: g++ đối chiếu các tệp .o LovyanGFX rồi chạy `sim_shot.exe <thư mục ảnh>`. Web xem trước `tools/ui_preview/web` vẫn cố định 480×320, **chưa hiển thị bản dọc**.

**Chưa làm / còn mở:** thử trên board: SNTP giờ, các trang dọc (chỉ mới xem ảnh mô phỏng), bàn phím dọc; thẻ SD vẫn không đáng tin; giữ nguyên các việc mở cũ ở `docs/17` (byte 0xD1 số 3/5, hiệu chuẩn tốc độ điểm thứ hai, tỉ lệ INJ/IGN, ý nghĩa d14, đọc bảng 0x20/0xD1 trong firmware, đổi nhãn d8/d9 thành nhiệt độ dầu, thẻ SD có thương hiệu, trả cấu hình về DEMO trước khi tháo board khỏi xe). Tùy chọn: hiệu chuẩn cảm ứng mặc định nướng sẵn trong firmware.

**Ghi chú bản thương mại (nhắc WiFi, cam kết dữ liệu, điều khoản miễn trừ): `docs/18_ban_thuong_mai_ghi_chu.md`, mới là yêu cầu, chưa làm mã.**

## Mục đích thật của dự án (người dùng nói rõ ngày 2026-12-17)
ESP32 chỉ là cái cầu. Điều quyết định là **Claude trong VS Code đọc không dây cuộc trò chuyện giữa thiết bị và ECU, rồi xác nhận
giải mã có đúng không để hiệu chỉnh**. Luồng đó đã làm xong phần mềm (DevLink trace, `docs/13` mục 6) nhưng **chưa chạy trên board
và chưa có byte nào từ ECU thật**. Mọi việc kế tiếp nên hướng về chỗ này trước khi thêm tính năng mới.
Điều trung thực cần nhớ: vết chứng minh được firmware giải mã đúng theo bố cục đã khai và bố cục nào khớp dữ liệu; còn độ chính xác
so với xe thật cần **một số tham chiếu độc lập đo cùng lúc** (đồng hồ xe, máy chẩn đoán). Một điểm tham chiếu không phân biệt được
sai hệ số hay sai độ lệch, phải có từ hai điểm trở lên (lệnh `calibrate`).

## 0. Bắt đầu trên máy này
1. `git fetch` rồi `git switch setup-platformio` và `git pull`.
2. Chưa cài gì thì theo `docs/SETUP.md` (WSL Ubuntu-24.04, PlatformIO trong WSL; cần thêm Node 18 trở lên trên Windows).
3. Kiểm tra mọi thứ còn chạy:
   ```
   node tools/web_tests/web_tests.mjs                                   # 34 đạt
   # trong WSL, tại thư mục repo:
   make -C tools/pc_tests test                                          # 955 + 829 + 294 + 375 đạt (unit, link, storage, mô phỏng ECU)
   make -C tools/pc_tests build/device_native
   node tools/web_tests/e2e_link.mjs && node --test tools/web_tests/e2e_devlink.mjs tools/web_tests/trace_tests.mjs
   pio run -e esp32s3 -e headless -e hwtest                             # flash ~95,3% (còn ~91 KB)
   ```
4. Xem trang: `node tools/dev/preview.mjs` rồi mở `http://127.0.0.1:8080/?demo` trong VS Code (Simple Browser).
   Thử trang do thiết bị phát mà không cần board: `node tools/dev/fakedev.mjs 8099 --trusted`.
   Giao diện màn hình cảm ứng 3,5″ (mã `ui.h` thật chạy trên PC): xem `docs/15_demo_man_hinh.md` (`build_sim.sh native`, rồi `node tools/ui_preview/serve.mjs`, mở `http://127.0.0.1:8090/`).

## 1. Cách làm việc người dùng đã yêu cầu
- Trả lời **bằng tiếng Việt**.
- Sửa giao diện web: **mở bản xem trước trong VS Code cho người dùng xem và góp ý; chỉ commit/push khi người dùng nói "chốt"**.
  Cũng không tự commit/push việc khác khi chưa được bảo.
- Giao diện muốn: đầy đủ, đơn giản, hiệu quả, bố trí hợp lý, giống thật, không "quá AI"; chi tiết, không thô; màu không tối;
  không thích vuông vức; hiện đại.
- Kết nối muốn: **ghét kiểu bắt điện thoại đổi sang WiFi của thiết bị mới vào được trang**; thích quét QR là vào thẳng,
  thích cắm cáp USB-C, muốn nhiều đường cho người dùng chọn.
- Làm việc trên **2 máy Windows 11**.

## 2. Quy ước bất di bất dịch
- **Chỉ đọc ECU.** `FEATURE_ECU_WRITE=0`, `SafetyPolicy` chặn ghi/xóa. Mọi đường mới (web, BLE, USB) phải đi qua `EcuService`,
  không chạm thẳng transport K-line.
- **Không bao giờ điều khiển** G37 (giữ nguồn) ngoài ý định, G19/G20 (USB). Khi thử trên bàn **không nối J1 (K-line, CAN) vào xe**
  với các lệnh `kline`, `pinscan`, `ecu12`, `boot`, `rst`.
- Smart App Control của Windows để bật; **không lách**. Build và nạp trong WSL.
- Repo **công khai**: không đưa email thật, mật khẩu WiFi, mã ghép nối, mã DevLink hay dữ liệu cá nhân vào commit.
  Tác giả commit: `Kqviet1810 <Kqviet1810@users.noreply.github.com>`. Máy chưa đặt `user.name/email` thì dùng
  `git -c user.name=... -c user.email=... commit` (không tự đổi cấu hình git của người dùng).
- Mật khẩu WiFi do người dùng **tự gõ** trên Serial hoặc trang thiết bị, không hỏi qua chat.

## 3. Đang ở đâu
| Phần | Trạng thái |
|---|---|
| Trang web 0.4 (số liệu, biểu đồ, mã lỗi, thư viện Air Blade/Vision, lịch sử, báo cáo, ghép nối QR, cài đặt thiết bị, đo độ trễ) | xong, đã chốt, đăng GitHub Pages |
| Firmware giao thức đợt A–E (Serial, BLE, WiFi + trang nhúng, USB mạng, MIDI) | build được, kiểm trên PC, **chưa chạy trên board/điện thoại** |
| DevLink (nạp + đọc Serial qua WiFi) | như trên |
| Lưu trữ phiên đo (thẻ SD / LittleFS): tự ghi mỗi phiên + chat hex, "Xe của tôi", trang Lưu trữ trên HMI và web (`docs/16`) | xong phần mềm, kiểm trên PC; **chưa thử trên board** (SD chung bus SPI với màn hình) |
| DevLink trace (`devlink.mjs trace/analyze/check/calibrate/sessions/pull`, đọc thẻ SD qua DevLink) | xong phần mềm, kiểm trên PC (mô phỏng ECU + `device_native`), **chưa thử trên board** |
| Đợt F (relay, HID, ESP-NOW, WebRTC) | **chưa được duyệt** |

Đọc thêm: `11_web_giao_thuc.md` (giao thức, tệp nào làm gì), `14_ket_noi_va_ram.md` (cách nối, nút bấm, lệnh, RAM,
**danh sách thử trên board**), `13_devlink.md` (nạp không dây).

## 4. Việc kế tiếp
0. **Flash còn khoảng 160 KB (91,6 % sau màn hình dọc, phân vùng app 1,875 MB)**: đừng thêm tính năng lớn mà chưa cân nhắc; nếu thẻ SD làm hỏng màn hình thì build `-DFEATURE_SD_STORE=0`. Đã làm: DevLink trace (docs/13 mục 6). Còn làm: trang "Vết" trên web, `web/knowledge/`, EEPROM (docs/16 mục 0).
   Chưa hỏi xong người dùng: có muốn thử giảm flash (tắt `FEATURE_USB_NET/USB_MIDI/BLE`, mDNS, ảnh Vision, đo LTO/-Os) không. Cũng chưa làm: kiểm thử tự động khẳng định `SafetyPolicy` từ chối mọi lệnh ghi/xóa (người dùng đã hỏi "có ghi đè ECU không", câu trả lời hiện tại: không, theo mã và kiểm trên mô phỏng).
0b. **Thứ tự thử trên board khi có board** (đây là đường tới mục đích thật): (a) nạp bản mới bằng cáp, (b) bật DevLink (việc 3 dưới), (c) `devlink.mjs trace --seconds 20 --show` trên mô phỏng/bàn thử trước, (d) nối ECU thật bằng bản có DevLink, chạy `trace --ref "rpm=…,ect=…,vbat=…"` kèm số đọc trên đồng hồ/máy chẩn đoán cùng lúc, (e) `check`, rồi `calibrate --ref-file` nếu lệch. Thử riêng: SD chung SPI với màn hình có làm nhấp nháy không khi trace chạy.
1. **Board không bật lại sau khi thử tắt bằng SW1** (việc chặn đường). Sau khi nạp bản `headless` cũ và giữ rồi thả SW1, board tắt,
   cổng USB biến mất, rồi không lên lại (Windows không thấy thiết bị `303a`). Chưa xác nhận do firmware hay do mạch. Cần người dùng:
   giữ SW1 khoảng 3 giây, kiểm tra cáp, đèn STDBY/CHRG, đo 3V3 và VSYS. Không bật lại được bằng SW1 thì nghi **lỗi thiết kế chốt nguồn**
   (SW1 → U7 → Q4 → EN_BUCK, G37 → Q14 giữ; R19 100k + C13 4,7 µF khiến EN tắt sau khoảng 0,5–1,2 s).
   **Không sửa code cho khớp, phải tìm nguyên nhân mạch.**
2. Nạp firmware mới **bằng cáp** (bảng phân vùng đổi, LittleFS cũ bị định dạng lại) rồi thử theo mục 8 của `14_ket_noi_va_ram.md`.
   Điểm dễ hỏng nhất vì chưa từng chạy: USB mạng/MIDI (TinyUSB), BLE chung sóng với WiFi, RAM còn trống, K-line khi WiFi bật.
3. Bật DevLink trên board (`:wifi sta ...`, `:dev on`, `:dev`), rồi trên **từng máy** chạy
   `node tools/dev/devlink.mjs config --host <tên>.local --token <mã>`. Từ đó Claude nạp và đọc Serial không cần cáp.
4. Thử quét QR bằng điện thoại thật (màn hình thiết bị: nhấn nhanh SW1; chưa có màn thì in từ trang `#/device`).

### Phần cứng khác chưa thử (hwtest)
Đã chạy được (`all`): chip, I²C (0x40, 0x50), EEPROM, XPT2046, CAN tự kiểm, ADC, các chân. Chưa chạy:
| Lệnh | Điều kiện |
|---|---|
| `pinscan` (chập/hở 33 chân) | board cắm USB, J1 để hở |
| `pwrbtn`, `poweroff` | sau khi giải quyết việc 4.1 |
| `kline` (B1–B5) | cấp 12 V giới hạn dòng vào J1.1/2, GND J1.3/4, J1.7 để hở, **không nối xe** |
| `ecu12`, `boot`, `rst` | nghi Q10/Q12 vẽ sai: cực G nối GND; cần đo bằng đồng hồ |
| `uart`, `cn1`, `lcdpins` | khi có dây/màn |
| Sạc pin (`chg`) | cần pin Li-Po |

Sau đó: nối K-line thật vào ECU/xe bằng bản `headless` (phím `k`). **Chưa có byte nào đi qua dây K thật.**

### Còn mở (hỏi người dùng khi tới lúc)
- iPhone đang dùng cổng USB-C hay Lightning (ảnh hưởng đường cáp).
- Thu thập dữ liệu người dùng để bổ sung kho kiến thức: chỉ khi **đồng ý rõ ràng**, ẩn danh; hiện mới có xuất tệp.
- Kho kiến thức: thiếu ECM ID Air Blade 2024–2026, mã ECU Vision 2025–2026, nhiều thông số đời trước 2019; **chỉ bố cục bảng 0x17
  của AB125 2023 là đã kiểm trên xe thật**. Mỗi mục phải có nguồn và mức tin cậy, không điền đoán.
  Sửa `ab2023_t17` trong firmware thì sửa cả `web/knowledge/vehicles.json` (có kiểm thử đối chiếu).

## 5. Màn hình (khi có panel)
Đối chiếu datasheet ở `10_doi_chieu_man_hinh.md`. Cần kiểm: chiều và mặt tiếp xúc FPC chân 1, dòng đèn nền (ước 50–77 mA, giới hạn
90 mA), `invert`/`rgb_order`, SPI 40 MHz (chưa có datasheet ST7796U trong repo). SDO (chân 14) không nối nên không đọc được ID panel;
tùy chọn nối dây sang G13.

Giao diện trên màn hình đã có thêm (chạy thử bằng demo trên PC, **chưa thử trên board**): màn hình mở đầu với nút BẮT ĐẦU (không còn tự dò ECU),
chọn xe (mặc định tự nhận diện), trang "Thiết bị và kết nối" 4 tab giống trang web, bàn phím nhập WiFi. Chi tiết và cách chạy: `15_demo_man_hinh.md`.
Nhãn trong `assets.h` sinh bằng `tools/ui_preview/gen_ui_assets.py` (thêm nhãn mới ở `ui_extra.py`; id nhãn nay là 16 bit vì quá 255 nhãn; nhãn lưu nén DEFLATE, xem `15_demo_man_hinh.md`).
Khi có màn: kiểm chữ nhỏ (cỡ 12–13) có đọc được không, vùng chạm các ô chip năm/đời xe (cao 30 px) có bấm trúng không, và đổi WiFi → khởi động lại.

## 6. Phần cứng cần sửa ở bản mạch sau
- Q10/Q12 (ECU_BOOT/ECU_RST): cực G nối GND trên sơ đồ, chỉ còn diode thân; cần đo rồi sửa.
- Q4 có thể thừa (một diode OR có thể thay Q4/Q14/R20/R21/R29), **cần kiểm tra ngưỡng EN của SY8089 trước**, chưa kiểm chứng.
- Cổng USB-C: CC có R 5,1 k kéo xuống nên board là thiết bị; điện thoại làm host sẽ cấp 5 V vào đường sạc (tới khoảng 0,44 A qua
  TP4056, R13 2,7 k). Cân nhắc khi dùng cáp điện thoại ↔ thiết bị.
- U14 (ADS1115) và U15 (MT3608) hiện chưa hàn.

## 7. Mẹo và bẫy đã gặp
- PlatformIO: `espressif32@6.12.0` (core Arduino-ESP32 2.0.17, bản đã kiểm chứng). Arduino IDE từng dùng core 3.3.12, **không giống nhau**;
  đừng nâng core nếu không cần (lớp USB NCM được thêm thẳng vào 2.0.17).
- Build trong WSL: `export PLATFORMIO_BUILD_DIR=$HOME/.cache/pio-build/moto` (nhanh hơn nhiều so với `/mnt/d`).
- Từ git-bash gọi WSL: đặt `MSYS_NO_PATHCONV=1`, viết lệnh vào tệp `.sh` rồi `wsl -d Ubuntu-24.04 --exec bash -l <tệp>`
  (`bash -c` qua `wsl --` làm `$` bị giãn sớm).
- `python3` trong git-bash trên Windows là bản giả của Store; chạy Python trong WSL.
- Bản làm việc trên Windows lẫn CRLF và LF; khi vá tệp bằng script phải giữ kiểu xuống dòng.
- Thêm tệp vào `web/` thì thêm vào `FILES` và tăng `VERSION` trong `sw.js` (có kiểm thử nhắc).
- `usbipd`: busid khác nhau giữa các máy, xem bằng `usbipd list`.
- Kiểm QR bằng bộ giải mã độc lập (tùy chọn, cần `zxing-cpp`, `numpy`): `node tools/web_tests/qr_dump.mjs | python3 tools/web_tests/qr_check.py`.

## 8. Lịch sử nhánh `setup-platformio`
4083776 cấu hình build/CI → 81bb553 sơ đồ 2026-12-15 → 979b873 hwtest + headless → 7a783d0 sửa MAC → 2233499 đối chiếu màn hình →
78a85cb nút nguồn (chưa xác nhận trên board) → 0549e31 pinscan + tools/board → 01bce06 web → 266acc4 bàn giao → 2f66772 web 0.2 →
d98582e web 0.3 → 69e22a2 web 0.4 + liên lạc A–E + QR + DevLink → c80a4a3 màn hình cảm ứng + web ECU →
14c204c lưu trữ thẻ SD → 83c1f39 DevLink trace → bản bàn giao 2026-12-17 → 5fceba5 MOTRIX + giao diện sáng/tối → màn hình dọc, Cài đặt mới, flash 4 MB, đèn nền (2026-12-18, commit chứa tệp này).
