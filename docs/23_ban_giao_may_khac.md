# 23. Bàn giao sang máy khác (2026-12-29)

Mục đích: máy thứ hai kéo repo về là dựng lại được **đúng môi trường** của máy này (firmware + web + **app Flutter + emulator**) và biết đang làm tới đâu. Đọc kèm `docs/12_ban_giao_viec_dang_do.md`, `docs/17_ket_qua_xe_that.md`, `docs/21_ke_hoach_dan_duong.md`, `docs/22_dan_y_giao_dien_app.md`.

## 1. Trạng thái
- Nhánh làm việc: `home-teal`. Lấy bản mới: `git pull`.
- **Firmware/web:** như `docs/12`, `docs/17`, `docs/20`. Flash `esp32s3` 95,9 % (còn ~83 KB). Chưa thử mọi thứ trên board thật ngoài những gì ghi ở docs/17.
- **App Flutter** (`app/`, mới): màn Xe (đồng hồ, ô số, thiết bị giả), thanh trạng thái, tab, sáng/tối theo `web/css/app.css`; **màn Bản đồ** (OSM, tìm địa điểm, chọn đích, tuyến, nén gói R1). 20 test qua. Chưa nối thiết bị thật, chưa có phần firmware nhận tuyến/GPS. Chi tiết và hạn chế: `docs/21` mục 11.
- Bộ chấm bố cục (`layout_scorer.cpp`) đã thêm luật tốc độ/vòng tua; `make -C tools/pc_tests test` qua 375/375 ở lần chạy cuối.

## 2. Dựng máy mới (làm theo thứ tự)
**Windows 11**: cài Git, VS Code, Node.js (cho `tools/web_tests`, `tools/dev`), WSL2 + Ubuntu-24.04 (`wsl --install -d Ubuntu-24.04`). Bật ảo hóa trong BIOS (cần cho emulator; kiểm: trong WSL `ls /dev/kvm`).
1. `git clone https://github.com/Kqviet1810/Moto_ECU_Master` vào đường dẫn không dấu/không khoảng trắng, ví dụ `D:\Projects\`; đặt `git config --global user.name/user.email` (repo công khai: dùng email noreply của GitHub).
2. **Firmware/test PC** (WSL): làm theo `docs/SETUP.md` (PlatformIO trong WSL; `sudo apt install -y g++ make python3 curl unzip xz-utils git`). Dựng: `PLATFORMIO_BUILD_DIR=$HOME/.cache/pio-build/moto ~/.platformio/penv/bin/pio run -e esp32s3`. Không bao giờ chạy hai `pio run` cùng lúc.
3. **App** (WSL): `bash tools/setup/setup_app_tools_wsl.sh` (cài JDK 17, Flutter 3.50.4, Android SDK 36, emulator + ảnh Android 34, tạo máy ảo `pixel_api34`; ~5 GB). Xong chạy `bash tools/setup/app_check.sh` (phải thấy `All tests passed`).
4. **VS Code**: mở thư mục repo bằng *Remote - WSL*, cài extension Dart + Flutter + PlatformIO. Xem giao diện: `cd app && flutter run -d web-server --web-port 8099 --web-hostname 0.0.0.0` rồi mở `http://localhost:8099` bằng *Simple Browser* (bản web chỉ sát điện thoại khoảng 70–80 %).
5. **Emulator Android** (tùy chọn, cần ~3 GB RAM trống): `/dev/kvm` phải ghi được. Từ **PowerShell Windows**: `wsl.exe -d Ubuntu-24.04 -u root chmod 666 /dev/kvm` (mất khi WSL khởi động lại), rồi trong WSL `bash tools/setup/emulator_start.sh`. Cài app: `adb install -r app/build/app/outputs/flutter-apk/app-debug.apk`. Đặt GPS giả: `adb emu geo fix <kinh_độ> <vĩ_độ>`; cấp quyền: `adb shell pm grant vn.ocddos.ocddos_app android.permission.ACCESS_FINE_LOCATION`. Tắt: `adb emu kill`.
6. Dựng APK: `cd app && flutter build apk --debug` (lần đầu ~9 phút vì Gradle tải NDK r28c; dựng trên `/mnt/d` chậm, đừng chạy cùng lúc với `flutter run`).

## 3. Cạm bẫy đã gặp (đỡ mất thời gian)
- **Shell không tương tác không đọc `~/.bashrc`** (Claude Code gọi `bash -lc`): phải `source tools/setup/app_env.sh` trước `flutter`/`adb`.
- **Smart App Control** chặn công cụ không ký trên Windows: mọi toolchain chạy trong WSL; đừng cài Flutter/Java/PlatformIO bản Windows và đừng tìm cách lách.
- **Sau khi sửa file từ Windows**, WSL (ổ `/mnt/d`) có thể thấy bản cũ: ghi lại từ WSL (`cat f > f.tmp && mv -f f.tmp f`) trước khi biên dịch.
- **Windows không có Python** (`py` thiếu): script Python chạy trong WSL. Khi thử lệnh có tiếng Việt, chạy từ WSL (Git Bash trên Windows làm hỏng dấu).
- **Git hỏng gói dữ liệu (đã gặp 2026-12-29):** `error: file .git/objects/pack/pack-….pack is not a GIT packfile`. Cách sửa không mất gì: `git clone --bare <repo> /đường/dẫn/tạm`, chép `pack-*.pack/.idx/.rev` mới vào `.git/objects/pack/`, xóa `multi-pack-index` và gói hỏng (giữ bản sao lưu), rồi `git fsck`. Nên dùng Git bản Windows cho thao tác repo; chưa rõ nguyên nhân gốc. `stash@{0}` cũ ("apple-preview…") đã mất nội dung.
- **Emulator** chậm/treo System UI ngay sau khởi động nguội: cấp `-memory 3072 -cores 4`, chờ thêm ~60 s, bấm "Wait" nếu có hộp thoại.
- Xóa file bằng đường dẫn tương đối/gần gốc bị công cụ chặn: dùng đường dẫn tuyệt đối. Đôi khi lệnh git bị trả "Repeat the identical Bash call once": gọi lại đúng lệnh đó một lần.

## 4. Không nằm trong git (chuyển tay nếu cần)
- **Bộ nhớ riêng của Claude** (`~/.claude/projects/.../memory`): không đi theo repo. Phần cốt lõi đã chép ở mục 5 và `CLAUDE.md`.
- **Sao lưu flash board** (chứa WiFi, khóa ghép, token DevLink), **vết ECU** (`~/.motoecu-traces/`), khóa ký cập nhật, mọi khóa API: giữ cục bộ, **không commit, không tải lên**.
- Bản đồ/ô/khóa Google: chưa có; khi có, khóa do người dùng nhập lúc chạy và lưu trong máy.

## 5. Quy tắc của người dùng (giữ nguyên)
Trả lời tiếng Việt, thẳng, không "màu mè"/neon, kiểm chứng trước khi khẳng định. Chỉ commit/push khi được yêu cầu; sửa giao diện thì cho xem trước rồi mới commit. Chỉ đọc ECU (không lệnh ghi/xóa, app cũng không có đường ghi/xóa). Repo công khai: không mật khẩu/khóa/dữ liệu cá nhân. Chỉ tắt chương trình nền do mình bật. Không tạo agent phụ nếu không được yêu cầu. Email commit: `Kqviet1810@users.noreply.github.com`.

## 6. Việc tiếp theo (gợi ý theo thứ tự)
1. **Chất lượng tìm địa chỉ** (docs/21 mục 11.5): thử 8 truy vấn cho thấy Nominatim sai/rỗng với "Vincom Bà Triệu", "ngõ 12 Láng Hạ", "gần Hồ Tây". Việc nên làm: giới hạn `countrycodes=vn` + ưu tiên quanh vị trí; cân nhắc Photon/Pelias; tùy chọn Google bằng khóa người dùng; định tuyến xe máy (Valhalla/GraphHopper) thay OSRM xe hơi. Ba dịch vụ OSM công cộng chỉ để phát triển.
2. **Giai đoạn 0 của docs/21:** xem sơ đồ IO33/IO34 cho GPS; thử Bluefy trên iPhone; đọc mã ChronosESP32.
3. **Firmware nhận tuyến R1** (định dạng ở `app/lib/map/route.dart`, kiểm thử khứ hồi ở `app/test/route_test.dart`) + đọc NMEA + bám tuyến, viết C++ thuần để chạy trong `tools/pc_tests`. Flash còn rất ít: xem docs/21 mục 8.
4. Màn Lỗi/Thêm của app (docs/22 bước 3), nối BLE thật (cần điện thoại thật + `adb` bên Windows hoặc không dây).
5. Chuyển `package:flutter/material.dart` sang `material_ui` (cảnh báo lỗi thời của Flutter 3.50), kiểm `mutation_check.sh`, ghi vết Vision lạnh→nóng bằng nhiệt kế hồng ngoại (docs/17), xem lại offset tốc độ `kK2c11` (d11 so với d13 ở nguồn khác; xem `ECU_RESEARCH/THONG_KE_BANG_DU_LIEU_HONDA.md`).
