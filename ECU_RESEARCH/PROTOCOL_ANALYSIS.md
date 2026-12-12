# PROTOCOL_ANALYSIS

Phân loại: **[XÁC NHẬN]** nhiều nguồn độc lập / log thật · **[RIÊNG]** giao thức riêng nhà sản xuất · **[SUY LUẬN]** suy từ mã · **[CHƯA KIỂM]**.
Không áp dụng OBD-II ô tô cho xe máy: ELM327 không đọc được Honda K-line (ab125, sophienyaa).

## 1. Honda K-line (xe máy PGM-FI) — [XÁC NHẬN] [RIÊNG]

### Tầng điện
- Một dây K, nghỉ ở mức cao ~12 V. Kiểu ISO 9141-2 về điện nhưng **không dùng khung ISO**: dùng L9637D được (sophienyaa, andreibaw, ab125).
- ECU kéo K lên yếu: đo trên Air Blade 2023 ~11,7 V không tải, tụt ~0,1 V với tải 1 kΩ. **Bộ đọc phải tự kéo lên VS qua ~510 Ω–1 kΩ** (ab125; andreibaw dùng 510 Ω).
- 10400 baud, 8N1. Echo: mọi byte gửi bị đọc lại vì chung một dây → phải đọc và so khớp rồi bỏ (ab125 dùng để phát hiện lỗi dây).
- Chân SCS (~4,7 V) trên DLC: nối GND qua 1 kΩ để đèn FI nháy mã; không cần dùng.

### Khung
```
[hdr][len][data…][cks]
hdr  : 0x72 (tester → ECU)   0x02 (ECU → tester)
len  : tổng số byte cả khung (kể hdr và cks)
cks  : (0x100 − Σ các byte trước) & 0xFF   → cộng cả khung = 0x00
```
Đã kiểm: `72 05 00 F0 99`, `72 05 71 17 01`, `72 05 71 D1 47`, `72 05 60 03 26`, `72 05 71 00 18`, `FE 04 72 8C` đều khớp công thức; 9 khung bảng trong log AB125 đều hợp lệ (`len` = số byte, tổng = 0).

### Đánh thức (hai biến thể đều có bằng chứng)
```
1. K ở mức cao ≥ 300 ms
2. K kéo thấp 70 ms
3. K cao 120–130 ms
4. Gửi wake:  A) FE 04 FF FF  (Gonzo, ab125, andreibaw, 1000rr.net, PuffTheMagic)
              B) FE 04 72 8C  (sophienyaa, f1n41, Autotronic K25-901, redline, SmartGauge)
   ECU không trả lời gói A; với gói B, ECU Autotronic trả 0E 04 72 7C (echo + trả)
5. Chờ 200 ms
6. Gửi init:  72 05 00 F0 99   → ECU trả  02 04 00 FA
```
SmartGauge thử A rồi dự phòng `2C 54 4E 23` ("TN"). **Chưa rõ vì sao hai biến thể cùng hoạt động**; nên thử cả hai (B trước theo SmartGauge/Autotronic, rồi A) và ghi lại ECU nào cần cái nào. Gurumeditation CBR500R dùng `FE 00 FF 00` (checksum điền khi chạy) – cũng có thể là cùng họ.

### Duy trì kết nối
- ECU ngủ nếu im lặng **~2–3 s** (andreibaw, Autotronic). Mọi yêu cầu hợp lệ là keep-alive.
- Sau khi bộ đọc khởi động lại trong lúc ECU còn phiên cũ, vài lần wake đầu có thể không được trả lời; vài giây sau ECU hủy phiên (ab125).
- ECU cần nguồn ≥ 2,5 A khi để bàn; 2,0 A vẫn chạy nhưng tốc độ chậm và lỗi CRC (HondaECU).

### Yêu cầu (request)
| Lệnh | Khung | Ý nghĩa | Nguồn |
|---|---|---|---|
| Init | `72 05 00 F0 99` | mở phiên | tất cả |
| Đọc bảng | `72 05 71 <t> cks` | trả `02 len 71 <t> data… cks`; bảng không có → `02 05 71 <t> cks` | tất cả |
| Đọc ECM ID | `72 05 71 00 18` | bảng `0x00` | Gonzo, Autotronic, HondaECU |
| Đọc bộ nhớ | `72 07 72 11 00 14 F0` | "query 0x72": địa chỉ + độ dài | Gonzo |
| DTC hiện tại | `72 05 74 <trang> cks`, trang 1–11 | 3 cặp (mã chính, mã phụ)/trang | ab125, SmartGauge, HondaECU |
| DTC đã lưu | `72 05 73 <trang> cks` | như trên | như trên |
| Xóa DTC | `72 05 60 03 26` | **ghi** vào ECU (xóa mã); ECU trả `02 05 60 01 98` | ab125 (đã thử), HondaECU |

Ghi chú về **xóa DTC**: đây là lệnh ghi (dù nhẹ). Đề xuất để mặc định **tắt**, chỉ bật khi máy không nổ và người dùng xác nhận (cách ab125/SmartGauge/facepot đều làm vậy).

Các lệnh `0x7E…` (ghi flash/EEPROM) có trong HondaECU: **loại**.

### Phản hồi lỗi/timeout
- ab125: cửa sổ chờ trả lời + so khớp echo; không có trả lời → thử lại; sau nhiều lần → wake lại.
- SmartGauge: đếm lỗi liên tiếp (`sgConsecutiveFail`) → `sgScheduleReconnect()` → nghỉ → wake lại, tự dò bảng.
- Chu kỳ: ab125 ~7 lần/s (một bảng 0x17), SmartGauge/redline ~4 Hz (0x17 + 0x20), andreibaw cấu hình được.

## 2. Honda – biến thể 9600 baud (ô tô trước 2002) — [RIÊNG, KHÁC]
kerpz/ArduinoHondaOBD, softr8/p30obd: 9600 8N1, DLC 3 chân, khung kiểu `cmd num loc len crc`, `crc = 0xFF − (sum − 1)`. **Không dùng cho xe máy 10400.** Honda máy phát EU7000is: đảo cực UART (`invert=true`), mức 5 V.

## 3. Yamaha

### 3a. Đồng hồ ↔ ECU, luồng 5 byte (xe đời cũ) — [XÁC NHẬN bởi 1 tác giả + nhiều người dùng] [RIÊNG]
- Đồng hồ gửi `FE`, ECU trả `00 00 00 01 01`. Sau đó đồng hồ gửi `01` liên tục; ECU trả khung 5 byte: `RPM : VSS : ERROR : TEMP : CHECKSUM` (terrafirma2021).
- Chế độ chẩn đoán: người dùng bấm 2 nút → đồng hồ gửi `CD` ~7 s rồi vào menu YDS.
- Đã nghe được: **chuỗi immobilizer 54 byte bắt đầu `0x3E`**, xảy ra 2 lần (khởi động và lúc bấm đề); **không được nói chuyện với ECU trong lúc này**; sau immobilizer có trễ 1280 ms trước khi đồng hồ poll.
- Tốc độ: không có byte tốc độ trực tiếp; đếm xung bánh xe qua nhiều khung (Tmax 500 báo xung xuất hiện cả dòng `01` lẫn `02`).
- **Baud mâu thuẫn:** 15 384 bps (kaele, "5th FI ECU"), 15 625 bit/s (tài liệu immobilizer), 16 040 (mã ESP32 `Serial1.begin(16040…)`). Cần đo lại bằng logic analyzer trên xe thật; ESP32-S3 UART đặt được baud tùy ý nên không phải rào cản.
- Hạn chế: vì đồng hồ là bên khởi tạo, ESP32 chỉ chen vào được bằng cách thay đồng hồ, hoặc làm cầu 2 UART.

### 3b. KWP2000 trên YZF-R125 — [CHƯA KIỂM, mức C]
Forum (TriB, 11/2021): máy chẩn đoán thương mại gửi `FE FE FE 00` rồi lặp `C1 33 F0 81 65` (format byte `C1` = địa chỉ chung, đích `33`, nguồn `F0`, service `0x81` StartCommunication, cks `65`). Chuẩn ISO 14230, **địa chỉ 0x33 cho Yamaha** khớp ghi chú trong mige69/ESP32_ELM327 (`ecuAddress 0x33 Yamaha`). Chưa có log trả lời của ECU nào.

Kiểm checksum: `C1+33+F0+81 = 0x265` → `0x65` ✓ (cộng 8 bit).

### 3c. YDT (công cụ dealer) — [CHÍNH THỨC, thiếu khung]
Yamaha Technical Review 48: bộ chuyển YDT có 3 chế độ: CAN (ISO 15765/11898), K-line (ISO 14230), giao tiếp "FI Diagnostic Tool" cũ. Tức là xe Yamaha đời mới có thể là CAN hoặc KWP2000 K-line, đời cũ dùng kiểu riêng. Không có khung lệnh công khai.

### 3d. CAN Yamaha lớn (MT-07/09, R7, R1) — [CHƯA KIỂM]
500 kbit/s, cổng 4 chân Sumitomo (2014–2020: CAN-H xanh/đỏ, CAN-L xanh/đen, +VB đỏ/đen, GND đen) hoặc OBD Euro5 đỏ (pin 2 CAN-H, 5 CAN-L, 3 GND, 4 +12V). Kênh theo AiM: RPM, Gear, Speed, CoolantTemp, IAT, TPS, Error, MIL. ID CAN không công bố; phải bắt gói (Ilian dùng cách đổi thông số rồi quan sát).

## 4. Các yêu cầu còn lại trong đề bài
| Nội dung | Honda | Yamaha |
|---|---|---|
| Timeout | ~2–3 s im lặng thì ECU ngủ | đồng hồ poll 15 ms (kaele); ECU timeout chưa đo |
| Polling | 4–7 Hz bằng 1 bảng | đồng hồ ~15 ms/khung |
| Phát hiện lỗi truyền | checksum + echo + len | checksum cuối khung |
| Giải mã | [DATA_DECODING](DATA_DECODING.md) | chưa có công thức công bố |

---

# Vòng 2 – bổ sung giao thức

## R2.a Wake: có ECU không đáp
- Hai khung wake A-level: `FE 04 FF FF` (Gonzo, ab125, andreibaw) và `FE 04 72 8C` (sophienyaa, Autotronic [ECU trả `0E 04 72 7C`], hngvu, redline, SmartGauge). Thời gian: K cao ≥ 300 ms → thấp 70 ms → cao 120–130 ms → khung wake → chờ 200 ms → init `72 05 00 F0 99` → `02 04 00 FA`.
- **Báo cáo thực địa không đáp**: PCX 2015, CBR600RR 2006, Future 125 FI 2023. Không có nguồn nào chốt nguyên nhân (Future 125: lỗi echo, chưa rõ). → Không được tuyên bố wake "phổ quát"; cần danh sách thử nhiều biến thể và chẩn đoán điện (đo K khi bật khóa, kiểm pull-up, dạng sóng).
- ISO 14230 StartCommunication (fast-init) chỉ nên là **thử nghiệm tuỳ chọn**; dự án SmartFI-Diag dùng 25/25 ms mâu thuẫn mọi nguồn A nên không lấy làm chuẩn.

## R2.b Dạng đọc bộ nhớ
`72 07 72 <bảng> <start> <len> cks` ≡ `72 05 71 <bảng> cks` về dữ liệu trả về. Chỉ dùng như lựa chọn đọc; không dùng lệnh ghi.

## R2.c Yamaha
- Luồng cũ đồng hồ↔ECU: đồng hồ gửi `FE` → ECU `00 00 00 01 01`; poll `01` → `RPM:VSS:ERROR:TEMP:CHECKSUM` (checksum = tổng 4 byte dữ liệu, A✓ trên 3145/3147 khung bắt thật, xem [DATA_DECODING](DATA_DECODING.md) R2.6).
- Chế độ: Normal / CO / Diag (`0xCD` khoảng 7 s rồi menu YDS). Immobilizer: poll 54 byte `0x3E` hai lần; **không nói chuyện với ECU trong lúc này**; chờ ~1280 ms sau immo.
- Baud ứng viên: 15 384 / 15 625 / **16 040** (26/28 phiên bắt thật dùng 16 040) / 16 064 (iwasz, XJ6SA).
- KWP2000 `C1 33 F0 81 65` (YZF-R125, 1 bài forum, mức C).
- CAN 500 kbps (MT-07/09/R7); AiM R3 2015–17 dùng K-line qua giắc YDT 3 chân (dây vàng/xanh); R1/R6 có chân K riêng. YDT hỗ trợ CAN, K-line và chẩn đoán FI đời cũ.
- Yamaha SEA (Exciter/NMAX/Aerox/Mio…): **không có dự án mở**; chỉ có công cụ thương mại.

## R2.d Phát hiện giao thức theo điện áp DLC (ý tưởng, mức C)
Honda R&D Technical Review 2008: K-line 6–16 V, CAN 1,4–3,6 V. Có thể đo bằng ADC (qua chia áp) để quyết định thử K-line hay CAN. Chưa thấy dự án nào triển khai; cần xác nhận trên xe thật.

## R2.e Ghi chú ESP32 (phụ)
Không có số liệu mới từ nguồn; khuyến nghị phần cứng giữ như [HARDWARE_ANALYSIS](HARDWARE_ANALYSIS.md).
