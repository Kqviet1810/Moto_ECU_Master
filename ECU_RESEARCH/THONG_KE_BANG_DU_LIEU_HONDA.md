# THỐNG KÊ CÁCH ĐỌC BẢNG DỮ LIỆU ("MAP") ECU HONDA: TỔNG QUÁT, AIR BLADE, VISION

Ngày tổng hợp: 2026-12-25. Bổ sung cho [DATA_DECODING.md](DATA_DECODING.md) và [HONDA_RESEARCH.md](HONDA_RESEARCH.md) (không thay thế).

Quy ước giống DATA_DECODING: `d[n]` = byte dữ liệu thứ n **ngay sau** `02 len 71 <bảng>`. `p[n]` = chỉ số trong cả khung (tính từ byte `02`): `p[n] = d[n-4]`.
Mức tin cậy: **A✓** = đã đối chiếu trên xe thật bằng giá trị độc lập; **B** = nguồn công khai, chưa tự kiểm; **C** = chỉ có tuyên bố, hoặc nguồn không rõ; **Ours** = vết xe thật của dự án này (chưa có số đo độc lập).

## 0. Phạm vi và giới hạn của lần tìm này
- "Bảng map" ở đây hiểu là **bảng dữ liệu K-line** (`72 05 71 <bảng>`: 0x10, 0x11, 0x17, 0x20, 0xD0, 0xD1...). Mục 5 nói riêng về **map hiệu chuẩn** (phun xăng/đánh lửa) trong flash.
- Công cụ tìm kiếm có hạn chế: công cụ chính bị giới hạn lượt, công cụ phụ chỉ trả kết quả bằng tiếng Anh/Mỹ, **không cho truy cập sâu vào diễn đàn** (otofun, tinhte, webike.vn, các nhóm Facebook không tìm ra bài nào). Gần như toàn bộ kiến thức công khai nằm ở **GitHub, tài liệu PDF của Gonzo, diễn đàn pgmfi.org (đã đóng), Arduino Forum, cơ sở dữ liệu hãng bán công cụ**.
- Đã đọc nguyên văn hoặc phần liên quan: 13 nguồn. Chỉ xem trích đoạn từ kết quả tìm kiếm: khoảng 10 nguồn (đánh dấu "trích đoạn").
- **Không có nguồn công khai nào có bảng byte cho Vision.** Dữ liệu Vision duy nhất là vết xe thật của chính dự án (docs/17).

## 1. Thống kê nguồn đã đối chiếu
| # | Nguồn | Xe | Bảng | Đọc | Ghi chú |
|---|---|---|---|---|---|
| 1 | Gonzo "Honda Data Tables" PDF (22/5/2015) + trang CTX-OBD | CB600F PC41, CBR1000RR SC57, CBR600RR PC37, CTX700, VFR1200 | 00, 10/60, 11/61, 16, 20/70, 21, D0, D1 | nguyên văn | Nguồn gốc của hầu hết repo khác. Có dữ liệu thô từng byte |
| 2 | AutotronicCommunity/Honda_Keihin_KLine_Protocol | Keihin (không nêu xe) | 00, 11, 17 | nguyên văn | Có ví dụ khung 0x11 và 0x17 thật; quy tắc 2 giây |
| 3 | andreibaw/Honda_K-Line_KWP2000 | CBR600RR 2005 | D1, 10 | nguyên văn | Bố cục 0x10 đầy đủ, D1 giải bit |
| 4 | atoid/Dash | CB500F | 11, D1 | nguyên văn | Bảng 0x11 đầy đủ 21 byte, có đoán AFR/tiêu hao |
| 5 | phduc775 Winner 150 2016 | Winner 150 | 11 | nguyên văn | Payload 20 byte; **vị trí tốc độ ghi `[17]` mâu thuẫn** (xem mục 4) |
| 6 | quangvd917/ab125-kline | **Air Blade 125 2023** | 17, 20, D0, D1, 73/74, 60 | nguyên văn | Duy nhất có kiểm trên xe, log gốc công khai |
| 7 | mvtcode/EspHondaKLine | Winner X v4/CBR150/Sonic 150; Air Blade 125 2023/Lead/Vario | 11 (25 B), 20 (8 B), D1 (11 B); 17 (24 B) | nguyên văn | Chỉ nêu độ dài khung, không nêu byte |
| 8 | 6711519163-hub/K-Gauge-Duo (Thái) | Honda PGM-FI + Yamaha | 17, 20 | phần liên quan | Giải mã 0x17 theo `p[n]`: ECT ở `p9` (= `d5`) |
| 9 | tunglor25/app_motor_dashboard_kline | Air Blade 125 eSP+ | 17 (fallback 11), 10, D1, D0, 00, 74/73, 60 | nguyên văn | Tuyên bố có MAP, Baro, O2, STFT/LTFT, chân chống/phanh/đề trong 0x17/0x10. **Không có bảng byte, chưa thể tin (C)** |
| 10 | sophienyaa/Honda-Motorcycle-ECU-Tools | CRF250L | 11, D1 | phần liên quan | RPM ở `p9..10` (khác Dash `p4..5`: do lấy theo echo) |
| 11 | seife/honda-ecu-minidash | CTX700 | 11 | nguyên văn | Dùng `inj × rpm × dt` để tính tiêu hao |
| 12 | kerpz/ArduinoHondaOBD | Honda trước 2002 | giao thức OBD0/1 cũ | nguyên văn | **Khác giao thức** (địa chỉ bộ nhớ, không có bảng) |
| 13 | softr8/p30obd, Bntangroot/speed32 | P30 (ô tô), Vario LED cũ | — | trích đoạn | Không có bảng byte dùng được |
| 14 | MCU Innovations (cơ sở dữ liệu giao thức) | Vision 110 2012–2016, Scoopy, PCX... | — | trích đoạn | Phân loại **Keihin KLINE PGMFI** hoặc **Shindengen KLINE PGMFI** theo xe |
| 15 | BikeStudio ECU database | Vision 110 K44/K44F; Scoopy K2F | — | trích đoạn | Có mã ECU, nhà sản xuất, MCU |
| 16 | motorcycle-tuning.com (XDF) | 1.318 mã ECU, gồm Vision 110 2011–2016 | map hiệu chuẩn | trích đoạn | Sản phẩm bán, không xem được nội dung |
| 17 | kelvinvalencio/cbr250rr-ecu-binary-definition | CBR250RR (Keihin SH7058) | map flash | phần liên quan | Địa chỉ + kích thước bảng phun/đánh lửa (mục 5) |
| 18 | MotoEditor, OldSkullTuning | MSX125; "Vision 110i" Shindengen | map hiệu chuẩn | trích đoạn | Chỉ có số lượng bảng, không có địa chỉ |
| 19 | pgmfi.org, Arduino Forum "Bike interface OBD" | CBR1000RR, CTX700 | 11 | trích đoạn | Diễn đàn gốc của giới hacker Honda. Chỉ thấy luồng liên quan |
| 20 | Scribd (nhiều bản) | nhiều | lệnh K-line, mã lỗi, offset | trích đoạn | Chất lượng thấp, **không dùng làm bằng chứng** |

## 2. Khung giao thức: các nguồn nhất trí
| Mục | Giá trị | Số nguồn nhất trí |
|---|---|---|
| Tốc độ | 10400 baud, 8N1, một dây K (có echo) | 8/8 (riêng kerpz/p30obd cũ: 9600) |
| Đánh thức | K thấp 70 ms, cao 120–130 ms, rồi `FE 04 FF FF` (hoặc `FE 04 72 8C`) | 6/6 (Autotronic dùng `72 8C`, các nguồn còn lại `FF FF`) |
| Khởi tạo | `72 05 00 F0 99` → `02 04 00 FA` | 6/6 |
| Hỏi bảng | `72 05 71 <bảng> <cks>` | 8/8 |
| Đáp | `02 <len> 71 <bảng> <d...> <cks>`; `len` tính cả header và cks | 8/8 |
| Checksum | `(0x100 − tổng các byte trước) & 0xFF` | 8/8 |
| Giữ phiên | hỏi liên tục mỗi 2–3 s (Autotronic: tối đa 2 s rồi ECU ngủ) | 3 nguồn |
| ECM ID | bảng `0x00`, ví dụ `02 0F 71 00 01 02 32 0F 01 00 ...` | 4 nguồn |
| Mã lỗi | `72 05 74 <trang>` hiện tại, `72 05 73 <trang>` đã lưu, trang 1–11, 3 mã/trang | ab125, tunglor25, HondaECU |

## 3. Bảng dữ liệu nào có ở xe nào (độ dài dữ liệu `d`, không tính header và cks)
| Bảng | Họ xe có | Độ dài `d` | Nội dung | Mức |
|---|---|---|---|---|
| `0x00` | tất cả | 10 (ví dụ) | ECM ID / mã nhận dạng | A✓ (AB, Ours) |
| `0x10` | CBR600RR, CBR1000RR, CRF | 17 | Bảng chính họ CBR (có MAP) | B |
| `0x11` | CB600F, CB500F, CTX700, CRF250L, Winner/CBR150/Sonic (25 B khung) | 20–21 | Bảng chính họ "H11" (có MAP, IAT) | B |
| `0x17` | Air Blade 125 2023, Lead, Vario (24 B khung), Wave 110i/125i, **Vision K2CF (Ours)** | 19 | Bảng chính xe ga/xe số nhỏ (không có MAP) | A✓ (AB), Ours (Vision) |
| `0x20`/`0x70` | CB600F, CBR, CTX700 (3 B), Winner (8 B khung), AB (4 B), Vision (3 B) | 3–4 | O2 băng hẹp + cờ vòng kín. Vision: byte 0 đổi `6E` → `3D` khi nổ máy | B |
| `0x21`/`0x71` | CBR, VFR1200 | 1–6 | O2 bank 2 | B. AB/Vision rỗng |
| `0xD0` | CB600F, CBR, VFR1200, AB (30 B), Vision (23 B) | 23–30 | Chưa rõ. Vision: byte 11–12 = `0B B8` (3000) khi nổ máy | Ours |
| `0xD1` | CB600F, CBR, CB500F, VFR1200, AB (7 B), Vision (6 B) | 5–7 | Cờ trạng thái: số/chân chống, máy chạy | B; Vision: byte 4 = máy chạy |
| `0x73`/`0x74` | tất cả | 12 B/trang | DTC | A✓ (AB) |

Số bảng rỗng: Air Blade 2023 trả rỗng `0x10–0x13`, `0x21`. Vision K2CF (Ours) rỗng `0x10–0x13`, `0x21`, `0x60/61/63/71`. Hai xe **giống nhau về tập bảng có dữ liệu**: `0x17`, `0x20`, `0xD0`, `0xD1` (Vision thêm `0x67` toàn 0, `0x70`).

## 4. Giải mã bảng: đối chiếu các họ

### 4.1 Họ H11: bảng 0x10 / 0x11 (có MAP)
| `d[n]` | Thông số | Công thức | Nguồn nhất trí | Mâu thuẫn |
|---|---|---|---|---|
| 0–1 | RPM | `d0·256 + d1` | Gonzo, Dash, andreibaw, Winner, Autotronic, sophienyaa | không |
| 2 | Điện áp TPS | `×5/256` | 6/6 | không |
| 3 | TPS % | **chưa chốt** | — | `÷16` (Gonzo/sophienyaa), `×0,5` (SmartGauge/Winner/ta), `×0,625` (báo cáo K2C), thô 0–121 (Dash) |
| 4 / 5 | Điện áp ECT / ECT | `×5/256` / `−40` | 6/6 | không |
| 6 / 7 | Điện áp IAT / IAT | `×5/256` / `−40` | 6/6 | không |
| 8 / 9 | Điện áp MAP / MAP kPa | `×5/256` / giá trị thô | 5/5 | không |
| 10–11 | — | luôn `FF FF` | Gonzo, Dash, andreibaw | có thể O2/EOT không lắp |
| 12 | Ắc quy | `÷10` V | Gonzo, Dash, Winner | không |
| 13 | Tốc độ km/h | thô | Gonzo, Dash | **Winner ghi `[17]`: sai chỉ số** (cùng bảng, Winner cũng ghi ắc quy `[12]` nên `[17]` là lỗi) |
| 14–15 | Thời gian phun | 16 bit, hệ số chưa chốt | Gonzo, Dash, seife | `÷250` ms (K-Gauge, bảng 0x17), `÷200` (SmartGauge), `×0,004` (báo cáo K2C): ba hệ số khác nhau |
| 16 | "Đánh lửa" hay "AFR" | **chưa chốt** | — | Winner: thô; Dash: `÷16` = AFR |
| 17–21 | chưa rõ | — | Dash đoán tiêu hao | chưa kiểm |

Độ dài khung: bảng 0x11 = 25 byte (`0x19`); bảng 0x10 = 22 byte (`0x16`).

### 4.2 Họ 0x17: HAI biến thể (khác nhau ở vị trí nhiệt độ)
| `d[n]` | Air Blade 125 2023 (ab125, **A✓**) | Wave / K-Gauge / báo cáo K2C | Vision K2CF (Ours) |
|---|---|---|---|
| 0–1 | RPM 16 bit | RPM 16 bit | RPM 16 bit, hợp lý, chưa có số độc lập |
| 2 | điện áp TPS `×5/256` | giống | giống (`×5/255` trong bố cục K2C) |
| 3 | TPS % thô (0 khi nhả ga) | `×0,5` | hợp lý, chưa đối chiếu |
| 4–5 | **luôn `FF FF`** | điện áp ECT, **ECT `−40`** | điện áp ECT, ECT `−40` (hợp lý máy nguội/ấm) |
| 6–7 | điện áp IAT, **IAT `−40`** (kiểm: 30 °C) | điện áp IAT, IAT `−40` | giống, chưa xác nhận |
| 8–9 | điện áp ECT, **ECT `−40`** (kiểm: tăng 29 → 76 °C khi nóng) | EOT ở `d9` (`−40`), `d6..d8` = `FF` ở Wave | **`FF FF`** (cảm biến không lắp) |
| 10 | ắc quy `÷10` (kiểm: 12,5 V tắt, 14,5 V nổ) | giống | **chắc chắn**: 11,7 V nghỉ, ~14 V sạc |
| 11–12 | chưa rõ (đổi theo lượng phun) | thời gian phun | thang chưa chốt |
| 13 | chưa rõ (tăng theo tải) | góc đánh lửa `×0,5 − 64` | **đáng ngờ** (52° ở 3600 v/p) |
| 14 | ~128 nhả ga, ~107 mở ga | byte chế độ / fast-idle (bit 7) | 135/104/84/114: chưa giải |
| 15 | **tốc độ km/h** (trễ hơn RPM) | tốc độ | **tốc độ**, một điểm đối chiếu (26 km/h) |
| 16–18 | luôn 0 | — | luôn 0 |

**Quan sát then chốt:** có hai ô nhiệt độ (`d4–5` và `d8–9`). Air Blade (làm mát bằng nước) dùng ô `d8–9` làm ECT và để ô `d4–5` trống (`FF FF`). Wave, báo cáo K2C và **Vision K2CF** dùng ô `d4–5` và để ô `d8–9` trống. Vision 110 làm mát bằng không khí, nên ô `d4–5` trên Vision rất có thể là **nhiệt độ thân máy/đầu xi-lanh** chứ không phải nước làm mát. Đây là **suy luận**, cần xác nhận bằng cách đo thân máy bằng nhiệt kế tia hồng ngoại lúc máy nguội → nóng.

### 4.3 Bảng 0xD1 / 0x20
| Bảng | Byte | Nghĩa | Nguồn |
|---|---|---|---|
| D1 | `d0` (CBR/CB) | `01` số mo/ly hợp, `00` vào số, `03` chân chống; bit 7 = máy tắt (Dash) | Gonzo, andreibaw, Dash |
| D1 | `d4` | máy chạy (`01`), tắt (`00`); các giá trị khác (`13`, `09`, `05`) lúc chạy | Dash, Gonzo, **Vision (Ours)**: `00` → `01` |
| D1 | `d3`, `d5` (Vision) | chưa rõ; chưa thử nhấc chân chống | Ours |
| 20 | `d0` | O2 `×5/256` V; vết Vision `6E` → `3D` | SmartGauge, K-Gauge, Ours |

## 5. Map hiệu chuẩn trong flash (phun xăng, đánh lửa), khác với bảng dữ liệu
Đây là thứ giới thợ "độ ECU" gọi là "map". **Không đọc được qua bảng K-line `0x71`.** Phải đọc flash qua chế độ bootloader/ghi-xóa của hãng.

| Mục | Thông tin công khai | Nguồn / mức |
|---|---|---|
| Khung bảng phun CBR250RR (Keihin SH7058) | **25 × 35** ô (MAP/TPS 25 cột × RPM 35 hàng), ô 16 bit, hệ số `÷1000`; 8 bảng phun (2 xi-lanh × 4) + 1 bảng bù TPS×RPM; trục MAP 25, RPM 35, TPS 25 (`÷6,61`) | kelvinvalencio, B (tác giả nhắc "đừng tin tuyệt đối") |
| MSX125 2013–2016 (38770-K20-901) | 4 bảng phun, 3 bảng đánh lửa, 1 bảng ETV, trục TPS và RPM | MotoEditor, trích đoạn |
| ECU Honda Vision 110 đời 2012–2016 | Keihin **R8C**, mã `38770-KZV-K02/T03`; nạp được qua giao thức Keihin K-line (đọc/ghi flash) | MCU Innovations |
| Vision 110 K44F (VN 2017) | `30400-K44F-V01` | BikeStudio |
| Vision 110 2023–2024 | `30400-K2C-D21` (cửa hàng phụ tùng chính hãng) | parts-honda, C |
| XDF/bản đồ bán sẵn | motorcycle-tuning.com liệt kê 1.318 mã ECU gồm Vision 110 2011–2016 (`38770-KZL-933/C31/E12/E13/E31/E71`); OldSkull có "Vision 110i" loại Shindengen | trích đoạn, **chưa xem được nội dung** |
| Air Blade 125/150/160 | **Không tìm thấy** địa chỉ/kích thước map nào công khai | — |

Kết luận mục 5: với Air Blade và Vision **không có bảng map công khai miễn phí**; chỉ có công cụ thương mại (HDiag Pro, ECU Workbench, REMAPTOOL). Máy của dự án chỉ đọc bảng dữ liệu, nên không đọc map.

## 6. Bảng thống kê chốt: theo xe
| Xe | Giao thức | Bảng dữ liệu chính | Đã có byte thật? | Giải mã đã chắc | Còn thiếu |
|---|---|---|---|---|---|
| **Air Blade 125 2023** | K-line 10400, `0x72` | `0x17` (19 B) | Có, log công khai + dự án | RPM, TPS V, IAT, ECT, ắc quy, tốc độ, DTC, xóa DTC | TPS %, phun, đánh lửa, d11–14, `0x20`, `0xD0`, `0xD1` |
| Air Blade 125 eSP+ (tunglor25) | K-line, `0x72` | `0x17` / `0x10` | Không công bố | — | **Không tin**: tuyên bố có MAP/Baro/O2/STFT/chân chống trong 0x17, trái với ab125 (không có MAP, `d4–5` = FF) |
| Air Blade 150/160 | chưa rõ (có thể CAN) | chưa rõ | Không | — | toàn bộ |
| **Vision K2CF/K2CA (2021+)** | K-line 10400, `0x72` (**Ours**) | `0x17` (19 B) | Chỉ có vết của dự án | ắc quy; tốc độ (1 điểm); khung/checksum | RPM, TPS, nhiệt độ, phun, đánh lửa cần số độc lập |
| Vision 110 2012–2016 | Keihin K-line (MCU Innovations) | chưa rõ | Không công bố | — | toàn bộ |
| Wave 110i/125i | K-line | `0x17` | SmartGauge (B) | RPM, ECT/EOT d5/d9, ắc quy | — |
| Lead, Vario | K-line | `0x17` (24 B khung) | EspHondaKLine (chỉ độ dài) | — | byte |
| PCX, SH, Click (Shindengen) | K-line Shindengen (MCU Innovations) / có thể CAN | chưa rõ | Không | — | toàn bộ |
| CBR/CRF/CB/CTX/VFR (Gonzo) | K-line | `0x10`/`0x11`, `0x20`, `0xD1` | Có (PDF dữ liệu thô) | mục 4.1 | TPS %, phun, `d16+` |

## 7. Mâu thuẫn còn mở (xếp theo độ ảnh hưởng đến Vision/Air Blade)
1. **Ô nhiệt độ của Vision:** `d4–5` hay `d8–9`? Xe làm mát gió nên có thể là nhiệt độ thân máy (mục 4.2). Ảnh hưởng nhãn "Nhiệt độ nước" trên màn hình, và cảnh báo quá nhiệt.
2. **Vị trí tốc độ:** `d15` (bảng 0x17, AB và Vision) so với `d13` (bảng 0x11). Hai bảng khác nhau, không mâu thuẫn thật, nhưng bố cục K2C 0x11 trong profile_db ghi tốc độ ở `d11` (từ báo cáo K2C) khác `d13` của Gonzo/Dash: **nên rà lại bố cục `kK2c11`** (chỉ khác nếu ECU thật dùng bảng 0x11).
3. **TPS %:** năm hệ số khác nhau. Khuyến nghị cũ vẫn đúng: hiện điện áp TPS và TPS % sau hiệu chuẩn min/max trên xe.
4. **Thời gian phun:** `÷250`, `÷200`, `×0,004`. Cần một số đo độc lập (đồng hồ chẩn đoán).
5. **Lệnh đánh thức:** `FE 04 72 8C` (Autotronic) so với `FE 04 FF FF` (5 nguồn). Cả hai ECU thật của dự án đều thức với `FF FF`; `72 8C` chưa thử.

## 8. Việc nên làm tiếp (không cần mua thêm gì)
1. Trên Vision: ghi vết lúc máy nguội → nóng, kèm nhiệt kế tia hồng ngoại đo thân máy, để chốt mục 7.1.
2. Chạy lại `0xD1` với chân chống nhấc/hạ để giải `d3`, `d5` (đã ghi trong docs/17).
3. Đọc thử bảng `0x11` trên Vision (đã có trong danh sách quét; xe trả rỗng ở lần đầu): xác nhận lại bằng vết, vì AB cũng rỗng.
4. Tìm nguồn tiếng Việt trực tiếp (otofun, tinhte, webike.vn, nhóm Facebook): công cụ hiện tại không vào được; cần người dùng dán link bài.
5. Nếu cần map hiệu chuẩn: chỉ có đường thương mại; ngoài phạm vi thiết bị "chỉ đọc bảng dữ liệu".
