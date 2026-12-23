# 20. Giao diện màn hình, trang web mô phỏng và bộ công cụ làm giao diện (cập nhật 2026-12-23)

Tệp này gom **mọi thứ cần để làm tiếp giao diện màn hình ở máy khác**: cách vẽ, công cụ sinh tài nguyên, hai trang web xem thử, cách kiểm tra.
Tình trạng việc đang dở ở `docs/12_ban_giao_viec_dang_do.md` (mục "Phiên 23/12"). Mô tả chi tiết bản mô phỏng: `docs/15_demo_man_hinh.md`.

## 1. Nguyên tắc làm giao diện (người dùng yêu cầu, đừng bỏ)
- **Xem trước rồi mới nạp/commit.** Mọi thay đổi giao diện: chụp ảnh mô phỏng hoặc mở web mô phỏng cho người dùng xem, chỉ commit khi họ nói được.
- Người dùng đưa **ảnh thiết kế** (480×320 hoặc phóng 3,2×) và muốn khớp. Cách đúng: **đo điểm ảnh bằng PIL** (so ảnh mô phỏng với ảnh thiết kế), không nhìn bằng mắt.
  Họ từng chê "tối quá", "vệt sáng mờ", "dán ảnh nền lên", "biến dạng chi tiết" → **ảnh nền do họ cung cấp được đưa vào nguyên điểm ảnh** (chỉ nén JPEG), phần động (chữ, số, nút, vòng) vẽ bằng mã.
- Không đưa mật khẩu/khóa/dữ liệu cá nhân lên repo công khai.

## 2. Cách màn hình được vẽ (480×320, RGB565)
- Toàn bộ giao diện là mã trong `firmware/MotoECU/src/ui/`: lớp `ui::App` (`ui.h`) và các tệp `*_body.h` được `#include` **bên trong lớp**.
  Vẽ vào bộ đệm `canvas` 480×320 trong PSRAM rồi đẩy ra panel. **Mỗi lần có thay đổi, trang được vẽ lại toàn bộ** (`needFull_`), không có vẽ từng phần ngoài trang Số liệu.
- Chữ/icon là **mặt nạ alpha** nén sẵn (`assets.h`, sinh bởi `gen_ui_assets.py`), vẽ bằng `draw::mask`. Chữ ASCII (IP, tên xe...) dùng phông dựng sẵn `ascii()`.
- **Trang có ảnh nền** (Trang chủ, Kết nối ECU, Cài đặt, Thiết bị & kết nối): ảnh JPEG 480×320 trong flash, `drawJpg` (tjpgd của LovyanGFX, JPEG nền chuẩn 4:4:4).
  - Trang chủ: `home_teal_assets.h` (hàng 0..239 là JPEG, dưới là màu phẳng) + năm ô vẽ bằng mã (`home_menu_body.h`).
  - Kết nối ECU / Cài đặt: `page_bg_assets.h` (4 ảnh = 2 trang × 2 tông). `App::sceneBg(kind)` giải mã **một lần** vào sprite PSRAM `scn_` rồi chép lại mỗi lần vẽ (nếu không đủ PSRAM thì giải mã thẳng).
  - `draw::sceneOn`: khi bật, `draw::mask` **đọc lại điểm ảnh đang có trên bộ đệm** (`readRect`) rồi pha chữ lên đó, nên chữ nằm đúng trên nền chuyển sắc, không viền hộp; tham số `bg` bị bỏ qua. `render()` tự tắt cờ trước khi vẽ trang; trang có nền bật bằng `sceneBg()`. Trang bật cờ phải luôn vẽ lại toàn bộ.
- **Hai tông màu**: `cfg.light` (0 = "Ngọc" xanh ngọc, 1 = "Xanh" xanh dương), đổi ở Cài đặt → Màn hình → Màu giao diện. `col::applyTint()` (ui.h) đặt cả bảng màu (BG, CARD, BORDER, ACCENT, SEL0/SEL1...) theo tông; các trang không có ảnh nền (Số liệu, Đọc ECU, bàn phím...) tự đổi theo. Màu đã đo từ ảnh thiết kế.
- Bẫy LovyanGFX: hằng số màu dạng số nguyên trần bị hiểu là RGB565 → luôn ép `(uint32_t)` / `uint32_t(0x...)`. Màn RGB565 nên xám trung tính ra ngả màu nếu giá trị không là bội của 8 (R,B) / 4 (G).
- Trang Kết nối ECU: một màn Tổng quan (vòng trạng thái, tiêu đề lớn theo trạng thái, ô 3 thông số, nút) + màn Bảng (13 đại lượng; vào bằng cách chạm ô 3 thông số, về bằng nút Tổng quan). Logo ở đầu trang = nút quay lại.
- Cài đặt/Thiết bị & kết nối dùng chung `drawShell()` (`settings_body.h`): cột mục bên trái (mục chọn tô chuyển sắc), vùng nội dung `{172,54,298,258}` — **hẹp hơn bản cũ 42 px**, trang mới thêm vào phải vừa khung này. Bản màn dọc đã bỏ (V1.1).
- **Flash là ràng buộc lớn nhất**: esp32s3 đang 98,6 % (còn ~28 KB). Chi tiết ở mục 5.

## 3. Công cụ sinh tài nguyên (`tools/ui_preview/`)
Chạy bằng Python **trong WSL**: `PYTHONUTF8=1 ~/pdfenv/bin/python <script>` (có PIL, numpy; không có scipy). Máy Windows không có Python trực tiếp (xem docs/12 mục 5 nếu cần dùng `py`).

| Script | Sinh ra | Ghi chú |
|---|---|---|
| `gen_ui_assets.py` (+ `ui_extra.py`) | `ui/assets.h`: nhãn tiếng Việt, icon, phông số, hình xe | Thêm nhãn/icon mới ở `ui_extra.py` (`EXTRA_LABELS`, `EXTRA_ICONS`; icon ghi trong `BIG_ICONS` vẽ 24 px). **Tự bỏ nhãn không còn mã nào gọi tên** (`prune_unused_labels`; đặt `UI_KEEP_ALL_LABELS=1` để tắt) → phải thêm mã dùng nhãn **trước** khi sinh lại. Diff `assets.h` lớn là bình thường |
| `gen_page_bg.py` | `ui/page_bg_assets.h` | Nén 4 ảnh `brand/bg_{link,set}_{teal,blue}_480.png` thành JPEG (`PG_Q`, mặc định 85) |
| `gen_home_teal.py` | `ui/home_teal_assets.h` | Ảnh nền trang chủ `brand/bg_{teal,blue}_480.png` (JPEG hàng 0..239, q 93) + đo màu ô và cắt mặt nạ chữ/icon từ ảnh thiết kế `home_*_ref.png` |
| `gen_oc_assets.py`, `gen_home_assets.py`, `gen_brand_assets.py`, `gen_web_brand.py`, `vision_art.py` | logo ỐC, ảnh cũ, màn chào, logo trang web | phần lớn còn dùng cho màn chào và web |

Ảnh nguồn: `tools/ui_preview/brand/`. **Cặp tệp theo trang**: `bg_*_480.png` = ảnh nền người dùng đưa (đưa nguyên vào firmware); `*_ref.png` = bản thiết kế đầy đủ (chỉ để đo màu và so sánh). Muốn đổi nền: thay PNG 480×320 cùng tên rồi chạy script tương ứng + build.
Sau khi sửa tệp từ phía Windows, **ghi lại tệp từ phía WSL trước khi biên dịch** (`cat f > f.tmp && mv -f f.tmp f`) vì ổ drvfs/9p đôi khi giữ bản cũ.

## 4. Web mô phỏng và cách kiểm tra
- **Mô phỏng màn hình chạy nguyên mã giao diện thật** (LovyanGFX trên PC):
  ```
  bash tools/ui_preview/build_sim.sh native            # trong WSL, cần .pio/libdeps/esp32s3/LovyanGFX (có sau pio run)
  node tools/ui_preview/serve.mjs                      # trang web http://127.0.0.1:8090/ (tự gọi WSL sim_stream; chuột = cảm ứng)
  ```
  Sau khi sửa mã giao diện: dựng lại (lệnh trên) rồi **tải lại trang / khởi động lại serve.mjs**.
- **Kiểm tra + chụp ảnh không cần trình duyệt**: `~/.cache/ui_sim/native/sim_shot <thư mục>` (trong WSL) chạy kịch bản bấm toàn bộ luồng, ghi `NN_ten.ppm` và in `SIM CHECK OK (0 loi)`. Dòng `AUDIT ... de nhau` ở trang Số liệu là cảnh báo chữ số liền kề, không phải lỗi.
  `SIM_TINT=1 sim_shot <thư mục>` chạy cả kịch bản ở tông xanh dương. Kịch bản bấm theo **toạ độ cố định**: đổi bố cục nút (Ngắt kết nối, Trang đầu, ô 3 thông số, nút quay lại...) thì sửa `sim_shot.cpp`.
- Trên Windows không có WSL: `bash tools/ui_preview/sim_windows.sh <thư mục>` (cần g++, đã `pio run` một lần). `sim_screens.cpp` chụp mọi trang chính, `sim_update.cpp` trang Cập nhật.
- **Trang web của thiết bị** (`web/`): `node tools/dev/preview.mjs` → http://localhost:8080 (xem trước rồi mới đẩy; người dùng phải nói "chốt").
- Đo so sánh với ảnh thiết kế (mẫu): ghép ảnh `.ppm` mô phỏng cạnh `brand/*_ref.png` rồi xem hoặc tính sai khác điểm ảnh bằng PIL; ảnh thiết kế 3,2× thì thu nhỏ bằng `Image.BOX` về 480×320.
- Kiểm tra khác: `make -C tools/pc_tests test` (WSL), build 4 env: `PLATFORMIO_BUILD_DIR=$HOME/.cache/pio-build/moto ~/.platformio/penv/bin/pio run -e esp32s3|release|headless|hwtest` (**không chạy hai lần pio cùng lúc**).

## 5. Dung lượng flash (esp32s3, khe app 2.031.616 byte)
Thêm 4 ảnh nền (62,6 KB) được bù bằng: bỏ ảnh nền/logo trang chủ dọc cũ (~31 KB), **tự bỏ nhãn không dùng (~54 KB)**. Còn ~28 KB. Nếu cần thêm: hạ `JPEG_Q` trang chủ (93 → 90 giảm ~6 KB mỗi ảnh), `PG_Q` (85 → 80 giảm ~11 KB tổng), bỏ mã màn dọc (`portrait_body.h`, `portrait_pages.h`, nhãn `*_P`; V1.1 không dùng), hoặc xem `kWeb*` (~120 KB trang web nhúng).

## 6. Những gì CHƯA kiểm trên board thật
Tốc độ giải mã JPEG / chép sprite khi kéo thanh độ sáng (mỗi lần kéo vẽ lại cả trang), màu thật trên panel, hai tông màu, vòng trạng thái khi dò ECU thật, trang Cập nhật trên bố cục hẹp mới. Nếu kéo thanh độ sáng giật: vẽ riêng thanh trượt thay vì vẽ lại cả trang.
