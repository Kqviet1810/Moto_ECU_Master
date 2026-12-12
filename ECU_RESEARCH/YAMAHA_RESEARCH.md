# YAMAHA_RESEARCH

## Tóm tắt
Yamaha **không có một giao thức duy nhất**. Bằng chứng mở chia làm ba nhóm rời nhau, và **không có dự án mở nào đọc ECU Yamaha phun xăng ở Đông Nam Á (Exciter, NMAX, Aerox, Grande, Mio, Sirius…)** mà tôi tìm được. Mức độ chắc chắn thấp hơn Honda rõ rệt.

| Nhóm | Mô tả | Bằng chứng | Mức |
|---|---|---|---|
| 1. Đồng hồ ↔ ECU, luồng 5 byte | Đồng hồ poll ECU, ECU trả `RPM:VSS:ERR:TEMP:CKS`; baud ~15,4–16 k | terrafirma2021 (ESP32-S3, log + giả lập), kaele.com (15 384 bps) | A (xe đời cũ), C (kaele) |
| 2. Chẩn đoán K-line chuẩn KWP2000 | `C1 33 F0 81 65`, địa chỉ ECU 0x33 | Arduino Forum (YZF-R125), mige69/ESP32_ELM327 (ghi `0x33 Yamaha`) | C |
| 3. CAN 500 kbps | MT-07/09, R1, R7 (Euro 4/5) | JackHat1 (ESP32 + MCP2515), Ilian (Pi), AiM | B/C |
| Công cụ dealer YDT | CAN (ISO 15765/11898) + K-line (ISO 14230) + giao tiếp FI Diagnostic Tool cũ | Yamaha Technical Review 48 | C (nguồn chính) |

## Chi tiết nhóm 1 (luồng 5 byte)
- Đồng hồ gửi `FE`; ECU trả `00 00 00 01 01`. Sau đó `01` lặp: ECU trả khung 5 byte `RPM : VSS : ERROR : TEMP : CHECKSUM`.
- `CD` (khi bấm 2 nút trên đồng hồ) → chế độ chẩn đoán/CO/YDS menu (~7 s). Tác giả nói "nếu đã poll `01` thì không vào được YDS trừ khi reset init".
- Immobilizer (4D60 transponder – Immobox – ECU) chen vào: **54 byte bắt đầu `0x3E`, xảy ra 2 lần**; sau đó trễ 1280 ms. Bất kỳ thiết bị nào nói chuyện với ECU lúc đó sẽ làm hỏng xác thực. → **Thiết bị của chúng ta phải im lặng cho tới khi chuỗi này kết thúc.**
- ESP32 phải **chạy trước ECU** khi làm cầu (tác giả dùng công tắc nguồn ngoài) vì chu kỳ khởi động.
- Với dữ liệu: RPM, VSS (xung bánh xe, không phải km/h), ERROR, TEMP; "số" được suy từ tốc độ/RPM (học tỷ số truyền), nên **không phải dữ liệu ECU**.
- Mâu thuẫn baud: 15 384 (kaele), 15 625 (tài liệu immobilizer), 16 040 (mã). Cần đo lại.
- Người dùng khác báo: Tmax 500 2006 hiển thị cả dòng `01` và `02`, xung tốc độ trải trên cả hai.

## Chi tiết nhóm 2 (KWP2000)
Forum (TriB, 11/2021): với YZF-R125 2008, máy chẩn đoán thương mại gửi `FE FE FE 00` (đã có xung fast-init) rồi lặp `C1 33 F0 81 65`. Nghĩa chuẩn ISO 14230: byte định dạng `C1` (địa chỉ chung, độ dài 1), đích `0x33`, nguồn `0xF0`, service `0x81` StartCommunication, checksum `0x65` (đã kiểm). **Không có log trả lời.** Nhận xét của TriB: dòng xe lớn (R6, R1, MT) khác dòng 125 cc và scooter; dòng lớn chỉ có giắc nối tắt đọc mã lỗi trên đồng hồ.

## Chi tiết nhóm 3 (CAN)
- Cổng MT-07 2014–2020: Sumitomo 4 chân dưới đuôi xe (CAN-H xanh/đỏ, CAN-L xanh/đen, +VB đỏ/đen, GND đen); 2021+: OBD Euro5 đỏ dưới yên (pin 2 CAN-H, 5 CAN-L, 3 GND, 4 +12V).
- 500 kbit/s. ID không công bố; Ilian tìm ID bằng cách đổi một thông số mỗi lần rồi xem byte nào đổi (RPM, tốc độ, số, ECT, IAT, xăng, odo, đèn).
- Với xe CAN, đồng hồ gốc cần vẫn gắn: AiM cảnh báo gỡ đồng hồ sẽ tắt chức năng an toàn. **Chỉ nghe (listen-only)**, không gửi.

## Tình trạng với xe Yamaha Đông Nam Á
- Pinout ECU (autotroniccommunity): các họ ECU Exciter/MX King, NVX/Aerox/NMAX, Mio, Grande, Freego, Janus, PG-1 đều liệt kê `KLINE`, `CAN-H`, `CAN-L`, `IMMO`. Tức là dây có sẵn, nhưng không nói xe nào dùng đường nào.
- Công cụ thương mại: "Yamaha K-Line" cho Exciter 2019–2020, Grande 2019–2020 (MotoScan); YDiag Pro; không công bố khung.
- Luận văn PNB Bali (2026): ESP32 + Android để chẩn đoán ECU xe máy (K-line), nhưng bản trích không nêu khung lệnh Yamaha.

## Loại bỏ
- `jhurff/yamaha-ecu-tool`: xe thuyền outboard; Local ID "guessed/inferred".
- `SmartFI-Diag-Universal` Yamaha plugin: tự đặt baud 9600, slow-init 0x7A, khung `72 05 00 73 16` (mượn khung Honda).
- Phân tích khóa immobilizer (terrafirma2021): ngoài phạm vi.

## Khuyến nghị
1. Làm Honda trước.
2. Với Yamaha: **chế độ quan sát** (không phát gì) trên xe của bạn. K-line: nghe, đo baud, lưu HEX; CAN: `listen-only` 500 kbps lưu ID. Chỉ sau khi có log mới viết decoder.
3. Nếu xe là Exciter/NMAX đời mới, kiểm tra `IMMO` trước khi cắm (không phát lệnh trong lúc immobilizer).

---

# Vòng 2 – bổ sung Yamaha

- **Đã mở được dữ liệu terrafirma2021**: file zip bắt logic analyzer trên Arduino Forum (không phải repo GitHub). Giải mã khung 6 byte và checksum = tổng 4 byte dữ liệu, A✓ (xem [DATA_DECODING](DATA_DECODING.md) R2.6). Repo `terrafirma2021/*` vẫn **không clone được** (403/404) nên mã `yamaha/`, `ECU Log.txt`, `Yamaha Protocol Analysis.zip` chưa mở trực tiếp.
- Baud: 15 384 / 15 625 / 16 040 (26/28 phiên bắt) / 16 064 (iwasz.pl, XJ6SA K-line với Arduino Mega).
- Các repo terrafirma khác: Yamaha-DataLogger, Yamaha-K-line-Tool, Yamaha-K-line-sniffer, Yamaha-ECU-DASH-Emulator. Chưa đọc mã, chưa kiểm giấy phép.
- AiM: R3 2015–17 K-line qua giắc YDT (vàng/xanh); R1/R6 K-line; MT-07/09/R7 CAN.
- MT-07 CAN ID (JackHat1, B): `0x20A`, `0x216`, `0x236`, `0x23E`; mã không nhất quán, cần bắt thật.
- PVTech có bài "Yamaha K-line ECU protocol" (C).
- Diễn đàn Arduino "Bike interface OBD" (panmich): trao đổi chung, không có giao thức xác minh.
- Yamaha SEA vẫn **không có nguồn mở**.
