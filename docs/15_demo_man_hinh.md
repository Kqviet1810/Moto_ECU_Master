# 15. Demo màn hình cảm ứng 3,5″ trên máy tính

Trang demo chạy **nguyên mã giao diện của firmware** (`firmware/MotoECU/src/ui/ui.h`, `assets.h`, `ecu_data.h` cùng LovyanGFX), vẽ vào bộ đệm
RGB565 480×320 giống hệt `canvas` trong `MotoECU.ino`, rồi đưa từng vùng đã đổi sang trình duyệt. Không có phần giao diện nào được vẽ lại bằng tay,
nên khi sửa `ui.h` thì demo đổi theo, và khi có màn thật sẽ không bỡ ngỡ về bố cục, chữ, màu, vùng chạm.

## Luồng trên màn hình (đã có trong mã thật)
1. **Màn hình mở đầu** (`P_HOME`): mở máy là vào đây, **không tự dò ECU**. Ba bước nhắc: tắt máy và bật khóa điện sang ON → cắm giắc chẩn đoán → nhấn
   **BẮT ĐẦU DÒ ECU**. Cạnh đó: ô chọn xe, chọn nguồn dữ liệu (mô phỏng / K-line thật), ba ô trạng thái Bluetooth · WiFi · USB (chạm để mở trang
   kết nối), nút "Ghép nối bằng mã QR", và nút "Xem thử bằng dữ liệu mô phỏng" (DEMO, không lưu lại).
2. BẮT ĐẦU → trang **Kết nối ECU** hiện tiến độ dò; dò xong tự sang trang số liệu. Dò không được thì ở lại, hiện 3 gợi ý kiểm tra.
   Trong trang đó có **Ngắt kết nối** (về màn hình mở đầu), **Xem số liệu**, **Trang đầu**.
3. **Chọn xe** (`P_VEH`): mặc định **Tự nhận diện (khuyên dùng)**. Chọn dòng xe (Air Blade / Vision / Khác) và đời (2015–2026) chỉ để thử trước cho nhanh;
   hiện chỉ `hintYear` đổi **thứ tự** thử của bộ dò (`profileForYear`), dòng xe mới là nhãn. Chọn sai không làm hỏng kết quả: bộ dò vẫn thử mọi
   cách và quyết định theo mã ECM đọc được.
4. **Thiết bị và kết nối** (`P_NET`, vào từ ô trạng thái, nút QR, hoặc Cài đặt → Kết nối): 4 tab giống trang web.
   *Đường truyền*: Bluetooth, WiFi (tắt / tự phát / WiFi nhà), cổng USB-C (Serial / Mạng / MIDI), kênh nạp code không dây (DevLink).
   *WiFi nhà*: nhập tên và mật khẩu bằng bàn phím trên màn hình (`P_KEYS`), trạng thái vào mạng và địa chỉ IP.
   *Ghép nối*: hai mã QR (vào WiFi của thiết bị + mở trang) hoặc một mã, tên + mã ghép nối, "Đổi mã ghép nối" (bấm hai lần).
   *Thông tin*: tên, địa chỉ, phiên bản, RAM, PSRAM, số máy đang xem, thời gian chạy.
   Thay đổi chỉ có hiệu lực khi bấm **Áp dụng và khởi động lại**; mật khẩu WiFi không bao giờ đọc ngược ra màn hình.
   Phía firmware: `netStatus()` / `netApply()` / `netNewKey()` trong `src/net/net_service.cpp`, nối ở `MotoECU.ino` (`feedNetInfo`, `netActionsTick`).

Bản build `headless` (không màn hình) vẫn khởi động ở DEMO và tự dò khi gõ `m` / `k`, vì không có nút BẮT ĐẦU.

## Chạy
```
bash tools/ui_preview/build_sim.sh native          # trong WSL/Linux, cần .pio/libdeps/esp32s3/LovyanGFX (có sau khi chạy pio run)
node tools/ui_preview/serve.mjs                    # Windows: tự gọi WSL; mở http://127.0.0.1:8090/
node tools/ui_preview/serve_test.mjs               # thử nhanh luồng (cần serve.mjs đang chạy)
```
VS Code: Ctrl+Shift+P → "Simple Browser: Show" → `http://127.0.0.1:8090/`.
Biến môi trường: `WSL_DISTRO` (mặc định Ubuntu-24.04), `SIM_BIN` (Linux/macOS: đường dẫn `sim_stream`).
Kiểm tra bản mô phỏng không cần trình duyệt: `~/.cache/ui_sim/native/sim_shot <thư mục ra>` (ghi ảnh PPM các trang và kiểm vài điều kiện).

## Tệp
| Tệp | Việc |
|---|---|
| `tools/ui_preview/ui_sim.cpp` | lớp nối: bắt chước `loop()` trong `MotoECU.ino` (cảm ứng → dữ liệu → feed → tick → render, ≤ 50 khung/s) và luồng ECU mô phỏng (dò → kết nối) |
| `tools/ui_preview/sim_stream.cpp` | chạy `ui_sim` theo thời gian thật, nói chuyện nhị phân qua stdin/stdout |
| `tools/ui_preview/sim_shot.cpp` | kịch bản chạm + chụp ảnh + kiểm tra (không cần trình duyệt) |
| `tools/ui_preview/serve.mjs` | máy chủ cục bộ (127.0.0.1) + WebSocket cầu nối tới `sim_stream` |
| `tools/ui_preview/web/` | trang demo (khung màn hình đúng tỉ lệ kính theo datasheet, cỡ 1×–4×, cỡ thật, lưới điểm ảnh, chụp PNG, ép giá trị để thử cảnh báo) |
| `tools/ui_preview/build_sim.sh` | dựng bằng clang trong Linux/WSL, **không cần SDL** (dùng nền `LGFX_LINUX_FB` của LovyanGFX, chỉ dùng sprite) |

`preview.cpp` / `run_preview.sh` / `screenshots/` là công cụ chụp ảnh cũ dùng SDL; vẫn giữ để tham khảo.

## Giống / không giống màn thật
**Giống từng điểm ảnh:** bố cục, phông, chữ tiếng Việt, icon, hình xe, màu RGB565 (đổi sang 8 bit như ST7796), vùng chạm, nhấn giữ, nút tự lặp, nhịp vẽ từng phần.

**Chỉ biết khi có màn:**
- màu / gamma / góc nhìn của tấm nền, chiều `invert`, `rgb_order` (xem bảng triệu chứng trong `firmware/MotoECU/README.md`);
- độ sáng đèn nền thật (demo chỉ làm tối gần đúng theo PWM);
- hiệu chuẩn và độ nhạy cảm ứng điện trở XPT2046 (demo coi như chạm đúng chỗ);
- trang "Kết nối ECU" khi nguồn là ECU mô phỏng: nội dung là **dữ liệu mẫu**, thời gian dò do demo tự đặt, không phải kết quả dò thật.

Kích thước vật lý lấy từ bản vẽ datasheet YT350S006-DRT (trang 4): vùng hiển thị 48,96 × 73,44 mm (bước điểm 0,153 mm), vùng chạm 49,56 × 74,04 mm,
kính 54,86 × 83,79 mm, hướng nhìn 12 giờ. "Cỡ thật" trên trang ước lượng theo 96 dpi nên chỉ gần đúng.

## Còn thiếu
Người dùng chỉ cần xem trong VS Code nên **không làm bản WebAssembly / GitHub Pages** (`build_sim.sh wasm` viết sẵn nhưng chưa dựng, cần emscripten; không cần).
Nếu sau này muốn đăng trang demo công khai thì mới cần làm.

Flash sau khi thêm các trang trên: 1,59 MB / 1,90 MB (**83,8 %**, còn khoảng 308 KB, RAM tĩnh 104 KB). Nhãn tiếng Việt (270 nhãn) lưu **nén DEFLATE không mất dữ liệu**
(391 KB → 154 KB) và giải nén lúc vẽ (`src/ui/inflate.h`, bộ đệm 5,5 KB). Icon và phông số để thô. Thêm nhãn mới ở `ui_extra.py` rồi chạy lại `gen_ui_assets.py`;
kiểm bộ giải nén: `gen_ui_assets.py --dump-raw labels.raw` rồi `inflate_test labels.raw` (so từng byte). Còn thiếu chỗ nữa thì: bỏ nhãn không dùng, hoặc module N8/N16 ở bản mạch sau.

## Màn hình dọc (320×480)

Cài đặt → Màn hình → **Hướng màn hình: Ngang | Dọc** (`Config.port`, mặc định ngang). Chọn dọc thì **mọi trang** dùng bản dọc: màn chào, mở đầu, đồng hồ + 7 ô, chi tiết, Cài đặt (lưới 8 hàng + 6 nhóm), Kết nối ECU (5 tab), Thiết bị và kết nối (5 tab xếp 2 hàng), chọn xe, bàn phím, điều khoản, đồng ý dữ liệu và các hộp xác nhận.

- Mã: `ui.h` (`portrait_`, `curW()/curH()`, các `Rect` theo chiều), `portrait_body.h` (đồng hồ, Cài đặt, mở đầu, màn chào), `portrait_pages.h` (các trang còn lại). `MotoECU.ino` gọi `syncOrient()` mỗi vòng rồi `applyOrientation()` (đặt lại rotation LovyanGFX + tạo lại bộ đệm 320×480).
- Cảm ứng không phải hiệu chuẩn lại: hiệu chuẩn lưu ở hướng gốc của tấm cảm ứng (rotation 0 = dọc).
- Chữ là nhãn dựng sẵn một dòng nên đoạn dài ở bản dọc dùng nhãn `*_P` đã ngắt dòng, sinh tự động bởi `PORTRAIT_WRAPS` trong `tools/ui_preview/gen_ui_assets.py`.
- Mô phỏng PC (`sim_shot`) có ca kiểm tra và ảnh `80_…`–`125_…` cho bản dọc. Trang web xem trước (`tools/ui_preview/web`) vẫn cố định 480×320, chưa hiển thị bản dọc.
- Flash sau khi thêm bản dọc: 91,6% (còn ~160 KB trong phân vùng app 1,875 MB).
