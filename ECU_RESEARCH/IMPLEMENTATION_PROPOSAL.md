# IMPLEMENTATION_PROPOSAL

**Phạm vi**: chỉ là đề xuất. Giai đoạn nghiên cứu này **không sửa firmware** (`firmware/MotoECU/` giữ nguyên). Mọi thứ dưới đây là kế hoạch cho giai đoạn sau, cần bạn duyệt.

## 1. Nguyên tắc
- **Chỉ đọc**: whitelist lệnh `00 F0` (init), `71 <bảng>`, `74/73 <trang>`. Không lệnh `0x7E…`, không ghi bộ nhớ. Xóa DTC (`72 05 60 03 26`) mặc định **tắt**; chỉ bật thủ công khi máy tắt và người dùng xác nhận.
- Không động chạm chuỗi immobilizer; không nối thêm vào bus Yamaha khi chưa biết giao thức.
- Không tin hệ số chưa kiểm: hiển thị giá trị thô + giá trị giải mã đã kiểm; trường chưa chắc ghi "?".
- Cụm đọc ECU là **tác vụ độc lập**; UI/TFT/SD lỗi không được làm ECU task đứng.

## 2. Phần cứng (đã có sẵn trên bo của bạn)
| Chức năng | Chân | Ghi chú |
|---|---|---|
| K-line TX/RX (UART1 → L9637D) | IO17 / IO21 | VCC L9637D 3,3 V hợp lệ; R34 510 Ω kéo lên VS |
| CAN (TWAI → SN65HVD230) | IO4 / IO5 | listen-only |
| SD (log) | CS IO9 | |
| UART0 | IO43 / IO44 | USB serial |
Không cần thêm linh kiện. Kiểm trước khi cắm: đo chân K ~11–12 V khi bật khóa, xác định đúng chân DLC (xem mâu thuẫn trong [HONDA_RESEARCH](HONDA_RESEARCH.md)).

## 3. Kiến trúc
```
ESP32 → L9637D (K-line) → ECU
          ↓ byte thô
   Ring buffer (HEX + timestamp µs)
          ↓
   Frame parser (len, checksum, echo)
          ↓
   Decoder registry (chọn theo ECM ID)
          ↓
   Serial Monitor / SD log / TFT
```
- FreeRTOS: task `ecu_task` ghim 1 lõi (ưu tiên cao), giao tiếp với UI qua queue; ring buffer 4 KB + log HEX song song (Serial và SD, ghi SD ở task khác).
- Máy trạng thái: `IDLE → WAKE → INIT → PROBE → POLL → RECONNECT`.
  - WAKE: K cao ≥ 300 ms; thấp 70 ms; cao 120–130 ms (bit-bang TX); thử lần lượt hai khung A-level `FE 04 FF FF` và `FE 04 72 8C` (không biết ECU nào cần khung nào); chờ 200 ms. ISO 14230 StartCommunication chỉ là thử nghiệm tuỳ chọn. Một số ECU (PCX 2015, CBR600RR 2006, Future 125 FI 2023) không đáp: ghi log và dừng, không tự suy diễn.
  - INIT: `72 05 00 F0 99` → mong `02 04 00 FA`.
  - PROBE: đọc `0x00` (ECM ID) rồi quét `0x17,0x67,0x10,0x11,0x13,0x60,0x61,0x63,0x20,0x70,0xD1`; lưu danh sách bảng có dữ liệu.
  - POLL: 1–2 bảng chính, 4–7 Hz; mọi yêu cầu cũng là keep-alive (ECU ngủ sau ~2–3 s).
  - RECONNECT: sau N lỗi liên tiếp (checksum/echo/timeout), nghỉ ≥ 1 s rồi WAKE lại.
- Timeout: chờ phản hồi một khung ~100–200 ms (giá trị khởi điểm, **cần chỉnh theo log thật**; nguồn không chốt con số).
- Phát hiện lỗi: `len`, checksum, so khớp echo.

## 4. Cấu trúc lệnh
```
Khung = [hdr][len][data…][cks]; cks = (0x100 − Σ trước) & 0xFF
Init        : 72 05 00 F0 99
Đọc bảng t  : 72 05 71 t cks
ECM ID      : 72 05 71 00 18
DTC hiện tại: 72 05 74 p cks   (p = 1..11)
DTC đã lưu  : 72 05 73 p cks
```
Hàm tính `cks` phải dùng chung cho gửi và kiểm nhận.

## 5. Decoder
- Registry: `ecmId → bảng + công thức`. Hồ sơ: **AB125 2023** (A✓); họ **H11/H10** (CB500F, CRF250L, CBR600RR… – bố cục A✓ trên dump CRF250L); **Wave/K25** (B); **chưa rõ** (chỉ hiển thị trường chắc chắn). Vector kiểm thử đơn vị: khung checksum-đúng đã kiểm (CRF250L bảng 0x11, log ab125).
- ECM ID lạ → chỉ hiển thị trường chắc chắn nhất (RPM, điện áp TPS, ắc quy, DTC) + HEX thô.
- TPS% theo hiệu chuẩn min/max tại chỗ, không dùng hệ số cố định.

## 6. Kế hoạch kiểm thử
1. **Bàn thử** (nếu có ECU rời, nguồn ≥ 2,5 A): gửi wake/init, kiểm khung `02 04 00 FA`.
2. **Xe đứng yên, bật khóa, máy tắt**: init, `0x00`, quét bảng; lưu HEX; đối chiếu log ab125 (ắc quy ~12,7 V, ECT/IAT hợp lý).
3. **Nổ máy, cầm chừng**: RPM, ECT, TPS (V), ắc quy tăng khi nổ.
4. **Vặn ga nhẹ**: TPS (V) và RPM đổi mượt; không có DTC mới.
5. **Đọc DTC** các trang 1–11 (chỉ đọc).
6. **Mất kết nối**: rút K-line giữa chừng → phải RECONNECT, không treo.
7. **Rà log**: xem checksum/echo lỗi, tỷ lệ timeout, độ trễ chu kỳ.
8. **Yamaha**: chế độ nghe K-line (đo baud, lưu HEX) và CAN listen-only 500 kbps (lưu ID) – không gửi gì.

## 7. Rủi ro còn lại
- Layout bảng thay đổi theo ECU; xe CAN không dùng K-line ECU; Yamaha SEA chưa có giao thức; hai biến thể wake chưa rõ khi nào cần cái nào; chân DLC có nguồn mâu thuẫn.

## 8. Repo tham chiếu
ab125-kline (chính), SmartGauge (dò bảng/reconnect), facepot404 (whitelist), andreibaw và sophienyaa (bảng 0x10/0x11). Chi tiết: [REPOSITORY_ANALYSIS](REPOSITORY_ANALYSIS.md).

## 9. Vòng 2 – bổ sung đề xuất
- **Yamaha**: chế độ nghe K-line với baud ứng viên 16 040 / 15 625 / 15 384 / 16 064; khung 6 byte `01 b1 b2 b3 b4 cks` (cks = Σ b1..b4). Chỉ ghi HEX, **không quy đổi** giá trị vì hệ số chưa công bố.
- **Yamaha CAN**: listen-only 500 kbps; ID MT-07 `0x20A/0x216/0x236/0x23E` chỉ là giả thuyết cần bắt thật.
- **Xe 160 cc / không đáp**: chế độ quan sát; nếu wake im, nghe CAN listen-only.
- **Tùy chọn**: đo điện áp DLC bằng ADC (có chia áp) để gợi ý K-line (6–16 V) hay CAN (1,4–3,6 V).
- Không sửa firmware trong giai đoạn nghiên cứu; mọi thứ trên là đề xuất.
