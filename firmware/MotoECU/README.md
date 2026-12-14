# MotoECU – firmware chính (ECU MONITOR cho xe Honda Vision)

Giao diện 480×320 nằm ngang (**LovyanGFX**, cảm ứng XPT2046) + lõi đọc K-line Honda (codec, phiên, bộ dò thông minh, giải mã).
**Trạng thái M0+M1+UI Kết nối ECU:** lõi đã chạy và được kiểm thử trên PC với bộ giả lập ECU độc lập; khi tắt DEMO, dữ liệu lấy từ
**ECU mô phỏng trong chip** (`SimEcuTransport`; UI hiện chip **DEMO** + dòng "ECU MÔ PHỎNG – không phải xe thật"). Driver K-line thật (`KLineTransport`, UART1 + L9637D) đã viết và biên dịch (M2), chọn được ở *Kết nối ECU → Nguồn ECU* (xem `docs/06_hop_dong_transport_va_bring_up_M2.md`). **Chưa thử trên xe/ECU thật; chưa chạy trên board.**
Kiến trúc: `docs/04_kien_truc_firmware.md` · M2: `docs/06_…` · giao thức/bố cục: `docs/05_dac_ta_giao_thuc_honda_kline.md` · test: `tools/ecu_sim/README.md`.

Cấu trúc: `MotoECU.ino` + `src/{ui,core,discovery,decode,profiles,protocol/honda,transport,services,config}`.

## Nạp bằng Arduino IDE
1. Cài thư viện **LovyanGFX** (Library Manager).
2. Mở thư mục này (`firmware/MotoECU/MotoECU.ino`; Arduino IDE tự biên dịch cả `src/**`).
3. Board **ESP32S3 Dev Module**, *USB CDC On Boot: Enabled*, *Flash Size: 4MB*, *PSRAM: QSPI PSRAM*.
4. Nạp. Lần chạy đầu màn hình hiện 4 dấu chữ thập → chạm vào lần lượt để hiệu chuẩn cảm ứng
   (làm lại bất cứ lúc nào: Cài đặt → Chung → *Hiệu chuẩn cảm ứng*).

Đèn nền điều khiển qua IO15 (mức CAO = sáng). Nếu màn **đen**: kiểm tra IO15 / Q7 / R32 trước.

## Chỉnh nếu màn hình hiện sai (trong `MotoECU.ino`, class `LGFX`)
| Triệu chứng | Sửa |
|---|---|
| Nền đen thành trắng/âm bản | `cfg.invert = true` |
| Đỏ ↔ xanh dương bị đảo | `cfg.rgb_order = true` |
| Hình lộn 180° | `lcd.setRotation(3)` rồi hiệu chuẩn lại |
| Sọc / nhiễu | hạ `cfg.freq_write` xuống 27 MHz hoặc 20 MHz |
| Không có PSRAM | tự chuyển sang vẽ thẳng ra panel (chậm, nhấp nháy). Bật PSRAM trong Tools |

## Cách dùng
* **Trang chính**: chạm vào một thẻ hoặc đồng hồ vòng tua → trang chi tiết (số lớn + biểu đồ 60 giây, chạm bất kỳ
  đâu để quay lại). Biểu tượng bánh răng → Cài đặt.
* **Kết nối ECU** (chạm vào chip trạng thái ở góc trên trái màn hình chính): *Tổng quan* (trạng thái, 5 giai đoạn dò, biến thể/timing đánh thức, echo, ECM ID, hồ sơ, bố cục, số khung, nối lại; nút **Kết nối / Hủy**) ·
  *Bảng* (số bảng có dữ liệu/rỗng/im lặng/lỗi, danh sách bảng `mã : số byte`; tùy chọn lần dò sau: **đời xe** chỉ đổi thứ tự thử và **chế độ kỹ thuật** quét 0x00–0xFF – vẫn chỉ lệnh đọc) ·
  *Bố cục* (kết luận **ứng viên / chưa chắc chắn / không nhận dạng**, xếp hạng 3 bố cục, số luật vi phạm) · *Mã lỗi* (đang có/đã lưu, **Đọc lại**; xóa mã lỗi bị khóa) ·
  *Phân tích* (nổ máy, vặn ga 20–30 s → bảng byte d0..d23 tô theo *theo/ngược vòng tua*, *hằng số*, *biến thiên*; **Lưu log** vào LittleFS `/rawlog.txt`, **Xuất Serial**).
  Giá trị chưa đối chiếu với xe thật có **chấm vàng** trên thẻ và nhãn "ứng viên" ở trang chi tiết. Bố cục `không nhận dạng` ⇒ không hiện số liệu.
* **Cài đặt**: *Chung* (độ sáng, DEMO, °C/°F, km/h↔mph, đặt giờ, hiệu chuẩn cảm ứng) · *Ô hiển thị* (chạm một ô để đổi
  thông số) · *Cảnh báo* (ngưỡng cảnh báo/báo động từng thông số; chạm vào ô số để bật/tắt ngưỡng) · *Vòng tua* (thang đo
  tối đa, vạch đỏ) · *Cảm biến* (hiệu chuẩn TPS).
* Cấu hình lưu vào flash (Preferences) sau ~1 giây yên. Cấu trúc cấu hình đã thêm *đời xe* và *chế độ kỹ thuật* và *nguồn ECU* (VERSION 5): lần nạp đầu sau khi cập nhật, cấu hình cũ được đặt lại mặc định. *Nguồn ECU* mặc định = Mô phỏng; chọn *K-line thật* chỉ khi K đã nối vào xe/ECU.
* **Tự kiểm bàn K-line** (`FEATURE_KLINE_BENCH`): Serial Monitor 115200 → gõ `b`, đọc cảnh báo, gõ `y` trong 15 s. Chỉ chạy khi dây K **không** nối vào xe, L9637D có 12 V. Xem doc 06 §4A.
* Đồng hồ **không có pin RTC**: chạy từ giờ đã đặt, mất khi tắt nguồn.

## Thông số có sẵn (11)
Vòng tua · Nhiệt độ động cơ (ECT) · Nhiệt độ khí nạp (IAT) · Góc mở bướm ga (TPS) · Áp suất nạp (MAP) · Cảm biến oxy (O2) ·
Điện áp ắc-quy · Tốc độ xe · Thời gian phun · Góc đánh lửa · Mã lỗi (DTC). Mặc định 7 ô: ECT, TPS, IAT, O2, ắc-quy, DTC, tốc độ.

> Số liệu hiện là **mô phỏng** (DEMO, hoặc ECU mô phỏng khi tắt DEMO). Việc ECU Honda Vision có trả đủ các thông số trên hay không (và công thức quy đổi)
> **chưa được xác minh** – xem `ECU_RESEARCH/`. Các ngưỡng cảnh báo mặc định chỉ mang tính tham khảo.

## Sinh lại hình/chữ (assets.h)
`src/ui/assets.h` do `tools/ui_preview/gen_ui_assets.py` sinh (Python + Pillow + cairosvg, phông Barlow – giấy phép SIL OFL, kèm trong
`tools/ui_preview/fonts/`): chữ tiếng Việt, icon nét mảnh 20 px, phông số và hình xe được vẽ sẵn thành ảnh vì phông có sẵn
của LovyanGFX không có dấu tiếng Việt. Hình xe do `tools/ui_preview/vision_art.py` vẽ (SVG, tự vẽ, đổi màu thân/viền được).
Thay bằng ảnh xe của bạn: `python3 gen_ui_assets.py --vision-png xe.png`.
Phong cách: nền đen trung tính, đồng hồ vòng tua dạng vạch (vạch đỏ sau ngưỡng), chỉ dùng cam/đỏ cho cảnh báo.

## Xem thử trên PC (không cần ESP32)
`tools/ui_preview/run_preview.sh <thư mục LovyanGFX> <thư mục ra>` (cần `libsdl2-dev`, cmake, g++, Pillow) →
ảnh PNG các màn hình trong `<thư mục ra>/shots/`.
