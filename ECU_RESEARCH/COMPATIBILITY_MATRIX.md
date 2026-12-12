# COMPATIBILITY_MATRIX

Chỉ ghi "Có bằng chứng" khi có log/mã chạy trên xe thật. README repo ≠ đã chạy trên xe. Ô trống/`?` = chưa có bằng chứng, **không được hiểu là hỗ trợ**.

Quy ước mức: A✓ tôi tự kiểm artefact · A log/xác nhận tác giả trên xe thật · B mã không xác nhận · C tài liệu gián tiếp · D suy đoán/không nhất quán.

## Honda
| Xe | Giao tiếp | Bằng chứng | Mức | Đọc được (theo nguồn) | Với firmware của bạn |
|---|---|---|---|---|---|
| Air Blade 125 (2023, VN) | K-line 10400, khung riêng | ab125-kline, log thật | **A✓** | RPM, TPS (V), IAT, ECT, ắc quy, tốc độ, DTC | Khả thi ngay |
| Wave 110i (2012) | K-line | Thunder Gauge | A | RPM, ECT/EOT?, TPS; không MAP/IAT/tốc độ | Khả thi, cần kiểm layout |
| Wave 125i (2021, ECU K73-T61) | K-line | facepot404 | A | bảng 17, 20, D1 | Khả thi |
| Wave 110i/125i (bàn) | K-line | SmartGauge | B | + inj, ignition (công thức chưa kiểm) | Tham khảo |
| CBR600RR (2005) | K-line | andreibaw | A | bảng 10, D1 | Khả thi (nếu có xe) |
| CRF250L | K-line | sophienyaa | A | bảng 11, D1 | Khả thi |
| CTX700 / CBR1000RR / K25 901 | K-line | Gonzo, seife, 1000rr.net, Autotronic | A | bảng 00/10/11/17… | Khả thi |
| CBR500R, VFR800, Varadero | K-line? | chỉ nhắc đến trên forum | D | ? | Chưa khẳng định |
| CB500F | K-line, họ H11 | sophienyaa / hngvu | B | bảng 0x11 | Cần log + ECM ID |
| CB650F | K-line? | Arduino Forum | C | ? | Chưa khẳng định |
| Vario 125 (2019) / Scoopy eSP110 | K-line? | báo cáo lẻ | C | ? | Chưa khẳng định |
| Future 125 FI (2023) | **chưa xác minh** – báo cáo wake/echo lỗi | 1 báo cáo | C | – | **Không hỗ trợ khẳng định** |
| PCX (2015) | wake thử không đáp; MCU Innovations nói đọc được | thương mại | C | – | Mâu thuẫn, chưa khẳng định |
| CBR600RR (2006) | báo cáo không đáp | 1 báo cáo | C | – | Chưa khẳng định |
| PCX160, ADV160, Vario160, Air Blade 160, Winner X, Click, SH | K-line hay CAN? | không có nguồn mở; thương mại ghi cả CAN và K-line | C/D | ? | **Chưa khẳng định**; thử wake, nếu im thì nghe CAN |
| CB1000R 2021+ | CAN (ECU), K-line chỉ BCM/ABS | HUD ECU Hacker manual | C | ? | K-line ECU không dùng được |
| Honda máy phát EU7000is | UART đảo 5 V | repo riêng | A | – | Không phải xe máy |
| Ô tô Honda trước 2002 | 9600 baud | kerpz, p30obd | B | – | Không áp dụng |

## Yamaha
| Xe | Giao tiếp | Bằng chứng | Mức | Đọc được | Với firmware của bạn |
|---|---|---|---|---|---|
| Xe đời cũ có đồng hồ poll ECU (luồng 5 byte) | Luồng riêng, 16 040 baud (26/28 phiên bắt), checksum = tổng 4 byte dữ liệu | terrafirma2021 + zip bắt tín hiệu | **A✓** (khung/checksum) | RPM, VSS, lỗi, nhiệt (hệ số **chưa công bố**) | Chỉ **nghe**; không có hệ số quy đổi |
| Tmax 500 (2006) | như trên | người dùng trên repo | C | – | – |
| YZF-R125 (2008) | KWP2000 `C1 33 F0 81 65` | 1 bài forum | C | chưa có log trả lời | Chưa khẳng định |
| MT-07/09, R7 | CAN 500 kbps | JackHat1, Ilian, AiM | B/C | RPM, số, tốc độ, ECT, IAT, TPS, lỗi (theo AiM); ID MT-07 0x20A/0x216/0x236/0x23E (mã không nhất quán) | Nghe CAN listen-only; ID cần bắt thật |
| R3 (2015–17), R1/R6 | K-line qua giắc YDT (R3 vàng/xanh) | AiM PDF | C | – | Chỉ nghe, chưa có giao thức |
| Exciter, NMAX, Aerox, Grande, Mio, Sirius, Freego | Không rõ (pinout ECU có KLINE/CAN/IMMO) | không có nguồn mở | D | ? | **Không có bằng chứng**; cần ghi lại trên xe thật |
| Yamaha outboard | KWP-like riêng | jhurff | D | – | Ngoài phạm vi |

## Cách dùng bảng
- Xe không nằm trong dòng A/A✓ → chạy chế độ **quan sát** (log HEX), không gửi lệnh ghi, rồi mới thêm vào bảng khi có log.
- Thêm xe mới vào bảng chỉ khi có file log kèm ECM ID.
