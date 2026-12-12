# DATA_DECODING

Quy ước: `d[n]` = byte dữ liệu thứ n **ngay sau** `02 len 71 <bảng>` (ab125 đánh số kiểu này). `p[n]` = chỉ số trong cả khung phản hồi (SmartGauge): `p[n] = d[n−4]`, và `D9 = p[4] = d[0]`.
Đã kiểm bằng script: log AB125 có 9 khung bảng (checksum, len đều đúng) và 438 dòng đã decode đều khớp công thức trong cột "Air Blade 2023" dưới đây. Giá trị trong log: RPM 0 (máy tắt), ECT 72 °C, IAT 30 °C, ắc quy 12,7 V, tốc độ 0. Các giá trị khi máy nổ/vặn ga lấy từ ghi chú của tác giả, tôi chưa kiểm.

## Bảng nhận dạng
| Bảng | Nội dung | Ghi chú |
|---|---|---|
| `0x00` | ECM ID = `d[0..4]` | SmartGauge: D9..D13; Autotronic ví dụ `01 02 32 0F 01 00 00 00 00 00` |
| `0x10`,`0x11`,`0x13`,`0x60`,`0x61`,`0x63`,`0x67` | "Bảng chính" các họ ECU khác | Chỉ một số ECU trả lời; Air Blade 2023 trả rỗng |
| `0x17` | "Bảng chính" Wave/Air Blade (K73, v.v.) | 19 byte dữ liệu (AB125), 24 byte khung |
| `0x20`/`0x70` | O2 bank 1 | 3 byte |
| `0x21`/`0x71` | O2 bank 2 | Air Blade trả rỗng |
| `0xD0` | 30 byte, gần toàn 0 | chưa rõ |
| `0xD1` | công tắc: số/kickstand, bơm xăng, quạt, động cơ | xem dưới |
| `0x73`/`0x74` | DTC đã lưu / hiện tại, trang 1–11 | |

## Bảng `0x17`: HAI cách đọc mâu thuẫn nhau (cần chọn theo ECU)
| Thông số | Air Blade 125 2023 (ab125, **A✓**) | Wave 110i/125i (SmartGauge `sgDecodeWaveMain`, B) |
|---|---|---|
| RPM | `d[0]*256 + d[1]` | `p[4]*256+p[5]` = `d[0]*256+d[1]` (**khớp**) |
| Điện áp TPS | `d[2] × 5/256` V | `p[6] × 5/256` = `d[2]` (**khớp**) |
| TPS | `d[3]` giá trị thô (0 khi nhả ga) | `p[7] × 0.5` % (= `d[3]×0.5`) |
| IAT | `d[7] − 40` °C (đã kiểm; log: 0x46→30 °C) | SmartGauge **không** đọc IAT cho bảng 17 |
| ECT | `d[9] − 40` °C (đã kiểm; log: 0x70→72 °C) | **`p[9] − 40` = `d[5] − 40`** (comment "D14") |
| Điện áp ắc quy | `d[10] / 10` V (đã kiểm: 0x7F→12,7) | `p[0x0E]/10` = `d[10]/10` (**khớp**) |
| Thời gian phun | chưa xác định (d[11..12]) | `(p[0x0F]*256+p[0x10])/200` ms = `d[11..12]` |
| Góc đánh lửa | chưa xác định | `p[0x11]/2 − 64` ° = `d[13]` |
| Nhiệt độ dầu (EOT) | – | `p[0x0D]−40` = `d[9]−40` !!! |
| Tốc độ | `d[15]` km/h | `p[0x13]` = `d[15]` (**khớp**) |
| Mode / fast-idle | – | `p[0x12]` = `d[14]`, bit 7 = fast-idle off |

**Mâu thuẫn:** `d[9]` được AB125 gọi là **ECT**, nhưng SmartGauge gọi `d[9]` là **EOT** (nhiệt độ dầu) và ECT là `d[5]`. Trên AB125 `d[4..5]` luôn là `FF FF`, nên `d[5]` không thể là ECT trên ECU đó; trên Wave 110i (không có cảm biến ECT riêng mà có EOT) khả năng cao là SmartGauge đúng cho Wave còn AB125 đúng cho Air Blade. Thunder Gauge (Wave 110i 2012) viết "Air Blade 125 2023: coolant temp ở byte 9" và "Wave 110i: bảng 0x17, không có MAP/IAT/tốc độ". **Kết luận: layout phụ thuộc ECU; phải chọn theo ECM ID. Đây là [SUY LUẬN], chưa kiểm trên cùng xe.**

Công thức TPS% mâu thuẫn: ab125 "thô", SmartGauge `×0.5`, sophienyaa `/16` (bảng 0x11 của CRF250L). Khuyến nghị: hiển thị **điện áp TPS** (nhất quán `×5/256` ở mọi nguồn) và TPS% sau khi **hiệu chuẩn min/max** tại chỗ, thay vì tin hệ số.

## Bảng `0x10`/`0x11` (họ CBR/CRF, andreibaw & sophienyaa)
Ví dụ CBR600RR 2005 (`02 16 71 10 2A 30 D4 87 2C 87 9F 3C E0 5D FF FF 8E 7A …`):
| Byte khung | Giá trị | Ý nghĩa | Công thức |
|---|---|---|---|
| 4–5 | `2A 30` | RPM | `hi*256+lo` (ví dụ = 10 800 rpm; mẫu minh họa) |
| 6 | `D4` | điện áp TPS | `×5/256` |
| 7 | `87` | TPS | tùy ECU |
| 8 / 9 | `2C` / `87` | điện áp ECT / ECT | `T = v − 40` |
| 10 / 11 | `9F` / `3C` | điện áp IAT / IAT | `v − 40` |
| 12 / 13 | `E0` / `5D` | điện áp MAP / MAP kPa | `kPa = v` |
| 16 | `8E` | ắc quy | `/10` = 14,2 V |
| 17 | `7A` | tốc độ | km/h |
Bố cục tương ứng "Layout A/B" trong SmartGauge: IAT/MAP ở D15..D18, ắc quy/INJ/IGT/SPEED ở D19..D26 (đã ghi trong `SG_MAIN_LAYOUTS`; nguồn là PDF không truy cập được).
Công thức chung (nhiều nguồn nhất trí): nhiệt độ `= v − 40`; điện áp cảm biến `= v × 5/256`; ắc quy `= v/10`; MAP kPa = giá trị thô.

## Bảng `0xD1` (số, kickstand, động cơ)
- andreibaw (CBR600RR): `d[0]`: `01` neutral/ly hợp, `00` vào số, `03` chân chống; `d[4]`: `01` động cơ chạy.
- SmartGauge: `p[4]` = số/bank/side-stand, `p[8]≠0` bơm xăng, `p[9]≠0` quạt.
- Air Blade 2023: 7 byte, "giống cờ trạng thái", chưa giải.

## Bảng `0x20`/`0x70` (O2)
SmartGauge: `p[4]×5/256` V (O2), `(p[5]−128)×100/128` % (STFT, 128 = 0 %), `p[6]×5/256` V (sưởi). Air Blade 2023: 4 byte, chưa rõ.
Mẫu từ 1000rr.net: `['ff','80','00']` khi lạnh, `['2e','80','01']` khi nóng: byte 2 là cờ vòng kín.
**Lưu ý**: O2 là cảm biến băng hẹp (narrowband). Không dùng để tính AFR thật; redline-gauge ghi "chỉ giàu/vừa/nghèo".

## DTC (xác nhận A✓ trên Air Blade 2023)
```
Yêu cầu:  72 05 74 <trang 1–11> cks      (hiện tại)
          72 05 73 <trang 1–11> cks      (đã lưu)
Trả lời:  02 0C 74|73 <trang> ?? m1 s1 m2 s2 m3 s3 cks     (12 byte)
Ví dụ lỗi 8-1: 02 0C 74 01 00 08 01 00 00 00 00 74
Không lỗi:     02 0C 74 01 00 00 00 00 00 00 00 7D
```
Mã `m-s` dùng bảng mã PGM-FI chung của Honda (1-x MAP, 7-x ECT, 8-x TPS, 9-x IAT, 11-1 tốc độ, 12-1 kim phun, 21-1 O2, 29-1 IACV, 54-x nghiêng). Bảng đầy đủ tiếng Việt: `firmware/kline-reader/src/dashboard.h` của ab125. Lỗi được ghi ngay vào "đã lưu" (0x73); đèn FI sáng đến khi xóa.

## Dữ liệu ECU cung cấp thật vs phần mềm tự tính
| Giá trị | Thật từ ECU | Tự tính |
|---|---|---|
| RPM, ECT, IAT, MAP, TPS (điện áp), ắc quy, tốc độ | ✓ | |
| Thời gian phun (ms) | ✓ (SmartGauge, `/200`; ab125 chưa xác nhận) | |
| Góc đánh lửa | ✓ (SmartGauge; chưa kiểm AB125) | |
| TPS % | Điện áp là thật; % phụ thuộc hiệu chuẩn | ✓ nếu tự quy đổi |
| Số (gear) | `0xD1` chỉ cho neutral/in gear | ✓ nếu tính từ tốc độ/RPM (Yamaha DataLogger, f1n41) |
| Tiêu thụ xăng | | ✓ (`inj × rpm × dt / hệ số`, seife/Gonzo) |
| AFR | | ✓ ước từ O2 hẹp, không chính xác |

## Yamaha
Luồng 5 byte: không có công thức công bố cho RPM/nhiệt trong nguồn tôi đọc được; terrafirma2021 giữ trong mã `yamaha/` và `ECU Log.txt` (chưa mở). Không bịa công thức. CAN MT-07: chưa có ID công bố.

---

# Vòng 2 – bổ sung giải mã (có kiểm bằng script)

Script kiểm: tôi chạy trên khung có sẵn trong repo/log (điều kiện: `Σ byte & 0xFF == 0` và `len == byte[1]`). Mức **A✓** chỉ gán cho khung tôi tự kiểm được.

## R2.1 Hai layout, không phải "mâu thuẫn ngẫu nhiên"
Mâu thuẫn TPS/ECT ở vòng 1 phần lớn là do **hai họ ECU khác nhau** dùng cùng số bảng nhưng khác bố cục:

| Họ | Bảng | Ví dụ | Bằng chứng |
|---|---|---|---|
| H11/H10 (CB500F, CRF250L, CBR600RR, CTX700, K25 bảng 11, hngvu) | `0x11` / `0x10` | CRF250L dump `Tables-With-Data-CRF250L` | khung checksum đúng, mức A✓ |
| Wave/BeAT (K25-901) | `0x17` / `0x67` | đầu giống bảng 11 (ECT d5; d6–9 = FF nghĩa là không có IAT/MAP) | B |
| Air Blade 2023 | `0x17` | RPM d0–1, TPS V d2, TPS thô d3, d4–5 = FF FF, IAT d7, ECT d9, ắc quy d10, tốc độ d15 | A✓ (log ab125) |

**Hệ quả**: bảng `0x17` của Wave KHÔNG cùng bố cục với bảng `0x17` của Air Blade 2023. Phải chọn decoder theo **ECM ID + dò bảng**, không theo số bảng.

## R2.2 Bố cục họ H11/H10 (offset d tính sau `02 len 71 tbl`)
| d | Trường | Công thức | Nguồn |
|---|---|---|---|
| 0–1 | RPM | 16 bit (hệ số theo từng repo, xem R2.4) | A✓ |
| 2 | TPS (V) | v×5/256 | A✓ |
| 3 | TPS thô | – | A✓ |
| 4 | ECT (V) | v×5/256 | A✓ |
| 5 | ECT (°C) | v−40 | A✓ |
| 6 | IAT (V) | v×5/256 | A✓ |
| 7 | IAT (°C) | v−40 | A✓ |
| 8 | MAP (V) | v×5/256 | A✓ |
| 9 | MAP (kPa) | thô | A✓ |
| 12 | Ắc quy | v/10 V | A✓ |
| 13 | Tốc độ | km/h | B |
| 14–15 | Kim phun | ÷256 ms (hngvu) hoặc ÷200 (SmartGauge) | **mâu thuẫn**, B |
| 16 | Đánh lửa | (v−128)×0,5 ° | B |
| 17 | IACV | hngvu | B |
| 19 | O2 | v/256 V (hngvu) | B |

Ví dụ CRF250L máy tắt, bảng 0x11: `13 19 71 11 00 00 1B 00 9E 3D 9E 3D 93 64 FF FF 69 00 …` → TPS 0,1 V; ECT/IAT 0x3D = 61 → 21 °C; MAP 0x64 = 100 kPa; ắc quy 0x69 → 10,5 V (nguồn bàn thử).

Ghi chú bảng khác (CRF250L): `0x70` và `0x20` ngắn (2 byte dữ liệu `9D 80`/`FF 80`) → O2 **narrowband**; `0xD1` gồm cờ chân chống nghiêng (d0 = 3 khi chân chống hạ) và trạng thái nổ máy (d5).

## R2.3 Dạng đọc bộ nhớ
`72 07 72 <bảng> <start> <len> cks` trả về cùng dữ liệu như `72 05 71 <bảng> cks` (Gonzo, `Honda-data-tables.pdf`). Chỉ đọc; không dùng để ghi.

## R2.4 Hệ số còn mâu thuẫn (không chốt)
- TPS %: ÷1,56 / 0–121 / ÷16 / ×0,5 / thô → **hiển thị TPS (V) + hiệu chuẩn min/max tại xe**.
- Kim phun: ÷256 ms (hngvu245) vs ÷200 (SmartGauge) → không công bố, ghi "?".
- andreibaw: offset bảng 0x10 lấy theo README; ví dụ trong README không qua checksum nên tôi không dùng làm vector kiểm thử.
- Autotronic: ví dụ bảng 11 trong README không qua checksum (là mẫu tay, không phải log).

## R2.5 DTC K25
Đọc theo trang như ab125: hiện tại `72 05 74 <1–11>`, đã lưu `72 05 73 <1–11>`. Trang rỗng trả `02 05 71 t cks` (cùng dạng "bảng rỗng").

## R2.6 Yamaha luồng 5 byte – **A✓ (tôi tự kiểm)**
Nguồn: file `ARD upload.zip` đính kèm trên Arduino Forum (bắt bằng logic analyzer, PulseView/sigrok), trích từ thư mục `Wheel speed/`.
- Khung gồm 6 byte trên một dây: `01 | b1 | b2 | b3 | b4 | cks` (byte `01` là lệnh poll của đồng hồ, 5 byte sau là trả lời ECU theo README terrafirma: `RPM : VSS : ERROR : TEMP : CHECKSUM`).
- **Checksum = (b1+b2+b3+b4) & 0xFF.** Trên 3147 khung, 3145 khớp; 2 khung sai là `01 01 01 01 01 01` (khả năng cao là chuỗi bắt tay `00 00 00 01 01` bị gom nhầm khi định dạng).
- Phạm vi giá trị trong lần bắt: b1 = 47–77 (nhiều nhất ~55), b2 = 0–10, b3 ∈ {0,1}, b4 = 42–50.
- **Hệ số quy đổi không được công bố**: tôi không suy ra RPM (vòng/phút), nhiệt độ hay km/h từ các giá trị này. Công cụ `Simple Yamaha Hex To Speed Calculator.py` của tác giả chỉ **cộng** các byte hex, không phải công thức đã chứng minh.
- Baud trong 26/28 phiên PulseView = **16 040**; 2 phiên `YamahaFlasher Sniffed` dùng 9 600 (đó là công cụ nạp/ghi ECU, ngoài phạm vi – xem ràng buộc "không ghi ECU").
- Nút bấm đồng hồ → byte lệnh: `CA` không nút, `CB` nút trên, `CC` nút dưới, `CD` cả hai (file `Button Hex Codes.txt`).

## R2.7 Yamaha CAN (MT-07) – B
Từ JackHat1/MT07_CAN_Project (MIT): `0x20A` RPM/tốc độ, `0x216` TPS, `0x236` số, `0x23E` ECT/IAT. **Mã không nhất quán** (byte 2 được dùng cho cả RPM lẫn tốc độ) nên đây là *giả thuyết cần bắt thật*, không phải bảng giải mã đã kiểm.
