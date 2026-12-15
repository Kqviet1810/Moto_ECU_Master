# 10 – Đối chiếu màn hình: datasheet ↔ sơ đồ 15/12/2026 ↔ firmware

Tài liệu: [YT350S006-DRT](datasheets/YT350S006-DRT_datasheet_EYA.pdf) (ST7796U, FPC 40 chân, 0,5 mm),
[HT35006 adapter](datasheets/HT35006_adapter_board_schematic_EYA.pdf) (chỉ đối chiếu phần chân màn hình),
[sơ đồ 15/12](schematic/Schematic_Moto-ECU-Master_2026-12-15.pdf), `firmware/MotoECU/MotoECU.ino` (class `LGFX`).
Ngày: 2026-12-15. Đọc từ sơ đồ bằng mắt; **chưa kiểm trên board có màn hình**.

## Kết luận
Chân, chế độ giao tiếp và cấu hình LovyanGFX **khớp** datasheet. Còn bốn việc chỉ xác nhận được khi có màn (mục "Cần kiểm").

## Bảng chân
| Chân FPC | Datasheet | Sơ đồ | Firmware |
|---|---|---|---|
| 5, 16, 37 | GND | GND | – |
| 6, 7 | VDDI/VDDA 2,8–3,3 V | 3,3 V | – |
| 8 | TE (không dùng, để hở) | để hở | – |
| 9 | CSX / SPI_CS | G10 | `pin_cs = 10` |
| 10 | DCX / SPI_DC | G16 | `pin_dc = 16` |
| 11 | WRX / SPI_SCL | G12 | `pin_sclk = 12` |
| 12 | RDX (nối VDDI hoặc GND) | GND | – |
| 13 | SPI SDA (MOSI) | G11 | `pin_mosi = 11` |
| 14 | SPI SDO | để hở | `readable = false` |
| 15 | RESET | G18 | `pin_rst = 18` |
| 17–32 | DB0–DB15 (không dùng) | nối GND | – |
| 33 | LED-A, 3,0–3,3 V | 3,3 V | – |
| 34–36 | LED-K | Q7 (AO3402) + R32 3,9 Ω | `pin_bl = 15`, cao = sáng |
| 38, 39, 40 | IM0, IM1, IM2 = 1,1,1 → SPI 4 dây | cả ba nối 3,3 V | bus SPI + chân DC |
| 1–4 | X-, Y-, X+, Y+ (điện trở) | XPT2046 | touch CS 14, IRQ 8, dùng chung SPI |

Panel 320×480 (`panel_width/height`) và SPI mode 0 trong code cũng khớp.

## Đèn nền
Datasheet: 6 LED song song, 15 mA mỗi LED, tổng ≤ 90 mA, VLED 3,0 / 3,1 / 3,3 V (min/typ/max), phải có điện trở giới hạn.
Ước tính với R32 3,9 Ω, nguồn 3,3 V: ~77 mA ở VLED 3,0 V, ~51 mA ở 3,1 V; VLED cao hơn thì mờ hơn. Đều dưới 90 mA. **Chỉ là ước tính.**

## Cần kiểm
1. **Hướng FPC:** sơ đồ không cho biết chân 1 nằm phía nào và connector tiếp xúc mặt trên hay dưới. Đối chiếu bản vẽ cơ khí (datasheet trang 4) với board trước khi cắm màn.
2. **Độ sáng đèn nền:** đo dòng thật khi có màn (hoặc đo áp trên R32).
3. **`cfg.invert`, `cfg.rgb_order`:** chỉ biết khi có màn (xem bảng triệu chứng trong `firmware/MotoECU/README.md`).
4. **Tốc độ SPI 40 MHz:** datasheet ST7796U chưa có trong repo nên chưa đối chiếu được giới hạn clock; nếu hình nhiễu, hạ `freq_write` xuống 27 hoặc 20 MHz.
