# HARDWARE_ANALYSIS

## 1. Kết luận ngắn
Phần cứng tối thiểu: **ESP32 (UART) + L9637D + điện trở kéo K→VS ~510 Ω + bảo vệ nguồn 12 V**. Mạch hiện tại của bạn (U10 L9637D, UART1 `PIN_K_TX=17`, `PIN_K_RX=21`, VCC 3,3 V; CAN qua SN65HVD230 trên IO4/IO5) đã đủ cho Honda K-line, quan sát K-line Yamaha và quan sát CAN. **Không cần đổi phần cứng cho giai đoạn nghiên cứu**, với một giới hạn: chỉ có **một** L9637D nên không làm được cầu 2 UART (đồng hồ ↔ ECU Yamaha); chỉ nghe.

## 2. L9637D (xác minh với datasheet ST, Doc ID 1765 Rev 8)
| Mục | Giá trị datasheet | Liên quan |
|---|---|---|
| Pinout SO8 | 1 RX, 2 LO, 3 VCC, 4 TX, 5 GND, 6 K, 7 VS, 8 LI | khớp [docs/01](../docs/01_danh_gia_so_do_rev1.0.md) |
| VS | 4,5–36 V (40 V xung), chịu đảo cực đến −24 V | nguồn xe 12–14,5 V OK |
| VCC | 3–7 V (tuyệt đối −0,3…7 V) | **3,3 V hợp lệ** (các repo ESP32 cũng dùng 3,3 V: redline-gauge "VCC → 3,3 V, không phải 5 V") |
| Chân K | −24 V … VS; hạn dòng ~60 mA; ngưỡng vào `VKhigh ≥ 0,55·VS`, `VKlow ≤ 0,45·VS` | ngưỡng tỉ lệ VS |
| TX | "TTL compatible"; K tắt nếu TX hở | tôi chưa đọc lại ngưỡng 2,5 V (có trong docs/01 từ lần trước) |
| RX/LO/TX | có điện trở kéo lên VCC tích hợp | RX ra 3,3 V trực tiếp vào ESP32 |
| Bảo vệ | tắt nhiệt chọn lọc ở chân K (160–200 °C) | |
| Tốc độ | bộ nhớ dốc có điều khiển (EMI thấp) | 10 400 baud dư dả |

Ghi chú tụ: Một người dùng (junkienl, Arduino Forum) chỉ nhận được trả lời đúng sau khi đổi tụ 100 nF → 10 nF trên đường K (tụ lớn làm méo cạnh). Đây là kinh nghiệm một người, chưa kiểm; nhưng đáng đo dạng sóng.

## 3. Điện trở kéo lên
- ECU Honda kéo K lên yếu (Air Blade 2023: 11,7 V không tải, 0,1 V với tải 1 kΩ) ⇒ **bộ đọc phải kéo lên VS qua 510 Ω–1 kΩ** (ab125; andreibaw dùng 510 Ω).
- Công suất: 12 V / 510 Ω ≈ 23,5 mA, 0,28 W; ở 14,5 V ≈ 0,41 W. Chỉ có xung thấp ngắn (70 ms) nên trung bình nhỏ, nhưng **nếu K bị chập xuống GND** thì dòng và công suất kéo dài. Bản BOM 25/11 của bạn dùng R34 = 510 Ω **R2512** → chịu được. Giữ footprint này; không hạ xuống 0603.

## 4. Các giải pháp phần cứng khác đã thấy
| Giải pháp | Ghi chú | Đánh giá |
|---|---|---|
| L9637D | Dùng trong ab125, andreibaw, thunder-gauge, SmartGauge, terrafirma2021, f1n41, sophienyaa | **Chọn** – đã chứng minh trên xe thật |
| MC33660 (NXP) | VBB 8–18 V, logic ratiometric theo VDD (5 V), ISO pin có kéo lên tích hợp, ứng dụng mẫu: 510 Ω + diode; **"No Longer Manufactured"** | Hết sản xuất; không dùng cho thiết kế mới |
| MC33290 (NXP) | Cùng họ, bản lưu trữ | Như trên |
| TH8056 (Melexis) | Datasheet đã tìm thấy: là bộ thu phát **CAN dây đơn (GMW3089, single-wire CAN)**, KHÔNG phải K-line | **Loại** – không phù hợp (đính chính vòng 1) |
| Si8621 / opto PC817 + transistor | SmartGauge liệt kê Si8621 và opto; HondaECU/Gonzo dùng opto cách ly cho cáp FTDI; ab125 có "mạch v1 2N2222" | Hoạt động, cạnh chậm hơn, nhiều linh kiện; cách ly hữu ích khi nối với laptop |
| ESP32 trực tiếp vào K 12 V | **Cấm**: SmartGauge "Never connect the 12 V K-line directly to an ESP32 pin" | Hỏng GPIO |

## 5. Tương thích ESP32-S3
- UART1 qua ma trận GPIO (IO17 TX, IO21 RX). Đặt baud 10400 chính xác tới <1 % (clock APB). Với luồng Yamaha ~15,4–16 kbaud cũng đặt được (UART ESP32 chia phân số).
- **Xung đánh thức phải bit-bang**: tạm đưa TX về GPIO output, mức thấp 70 ms, cao 120–130 ms, rồi `Serial1.begin()` lại (SmartGauge làm đúng cách này: `KLINE.end(); pinMode(TX, OUTPUT)…`). Không dùng break của UART (độ dài break không bằng 70 ms).
- **Echo**: L9637D RX luôn lặp lại những gì TX gửi vì chung một dây. Đọc echo, so khớp, bỏ (ab125 dùng để phát hiện chập/hở).
- UART0 (IO43/44) đã dành cho cầu USB của bạn; UART1 K-line; còn UART2 trống nhưng chưa có L9637D thứ hai.
- ESP32 TWAI (IO4/5) ở **chế độ listen-only** cho CAN Yamaha/Honda. SN65HVD230 3,3 V theo [docs/01](../docs/01_danh_gia_so_do_rev1.0.md). Với xe có sẵn CAN, không thêm điện trở 120 Ω kết thúc vì bus xe đã có (cần xác nhận bằng đo 60 Ω giữa CAN-H/L khi xe tắt trước khi thêm).

## 6. Bảo vệ
- Đảo cực/xung: L9637D tự chịu −24 V trên VS và K; các thiết kế tham chiếu thêm cầu chì 1 A trên dây 12 V (ab125), buck 6–32 V → 5 V (andreibaw), TVS.
- ECU để bàn: nguồn ≥ 2,5 A (HondaECU), 2 A cho lỗi CRC.
- Tuyệt đối không nối nhầm chân DLC (xem mâu thuẫn pinout ở [HONDA_RESEARCH](HONDA_RESEARCH.md)): đo K ~11,7 V và +12 V trước khi cắm.

## 7. Độ ổn định đã báo
| Thiết kế | Báo cáo |
|---|---|
| ab125 | ~7 lần/s, log đủ 11 trang DTC, chạy khi nổ máy |
| redline-gauge | tác giả: "chưa chạy trên xe" |
| terrafirma2021 | PCB tự thiết kế dùng được ELM emulation, nhưng chu kỳ khởi động ESP32 > ECU gây hỏng; cần công tắc nguồn trễ |
| SmartFI-Diag | không có kiểm chứng |

## 8. Vòng 2 – bổ sung phần cứng
- **Đính chính**: TH8056 là SWCAN (Melexis, `th8056-datasheet-melexis.pdf`), không dùng cho K-line. Lần trước tôi ghi "chưa tìm được datasheet" – giờ đã có và kết luận là loại.
- MC33660: End-of-Life; MC33290: lưu trữ. L9637D vẫn là lựa chọn đã chứng minh.
- hngvu245: điện trở kéo lên 510 Ω / 0,5 W + tụ 100 nF (lưu ý kinh nghiệm junkienl: tụ lớn làm méo cạnh – đo dạng sóng).
- atoid (DashBle/Dash/ECUemu): mạch cách ly quang (optocoupler) – chỉ tham khảo.
- Báo cáo Future 125 FI 2023 (lỗi echo): **không suy nguyên nhân**; chỉ ghi nhận ca thực địa. Kiểm: đo K ~11–12 V, pull-up, dạng sóng.
- Ý tưởng tuỳ chọn: tự phát hiện giao thức theo điện áp DLC (K-line 6–16 V, CAN 1,4–3,6 V; Honda R&D 2008). Cần chia áp bảo vệ ADC; chưa có dự án triển khai.
- Bo hiện tại của bạn đã đủ: K IO17/IO21, CAN IO4/IO5, SD CS IO9, UART0 IO43/IO44.
