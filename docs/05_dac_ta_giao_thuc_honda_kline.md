# 05 – Đặc tả giao thức Honda K-line dùng trong firmware (và độ tin cậy)

Mọi mục dưới đây ghi **mức bằng chứng**. Không có mục nào đã được kiểm trên **xe Vision K2C thật**.
Mức: **A✓** = đối chiếu với log thật (Air Blade 125 2023, `tools/pc_tests/fixtures/ab125_real_log.txt`); **B** = từ mã nguồn/tài liệu cộng đồng (SmartGauge, andreibaw, …); **H** = giả thuyết từ báo cáo K2C, cần test xe.

## 1. Tầng vật lý & đánh thức
| Mục | Giá trị | Mức |
|---|---|---|
| Tốc độ | 10400 baud 8N1, bán song công (echo của byte phát có thể quay lại RX) | B, log A✓ (có echo) |
| Fast init | K cao nghỉ ≥ 300 ms → thấp 70 ms → cao 120 ms | B |
| Khung đánh thức A | `FE 04 72 8C` → ECU trả `0E 04 72 7C` | B |
| Khung đánh thức B | `FE 04 FF FF` → không trả lời (đợi ~200 ms) | B; log AB125 dùng B |
| Init | `72 05 00 F0 99` → `02 04 00 FA` | A✓ |
| Không có “đánh thức vạn năng” | PCX 2015, CBR600RR 2006, Future 125 FI 2023 báo không phản hồi | B (báo cáo diễn đàn) |

→ firmware thử có hệ thống nhiều biến thể/timing (không giả định một cách duy nhất) và ghi lại tổ hợp thành công vào báo cáo.

## 2. Khung
`[hdr][len][svc][args…][cks]`, `len` = tổng số byte của khung (gồm hdr và cks), `cks = (0x100 − Σ các byte trước) & 0xFF`.
Yêu cầu hdr `0x72`; đáp hdr `0x02` (đáp đánh thức hdr `0x0E`). Bảng rỗng: `02 05 71 <t> cks`. Bảng có dữ liệu: `02 len 71 <t> d0 d1 … cks`.
Mức: A✓ (checksum/len của mọi khung trong log AB125 đúng; 15/15 khung ví dụ trong báo cáo K2C cũng đúng theo bộ kiểm độc lập).

## 3. Dịch vụ dùng (chỉ đọc)
| Svc | Dạng | Ý nghĩa |
|---|---|---|
| `0x00` | `72 05 00 F0 99` | init |
| `0x71` | `72 05 71 <bảng> ck` | đọc bảng |
| `0x72` | `72 07 72 <bảng> <start> <len> ck` | đọc bộ nhớ (cùng dữ liệu bảng) – chưa dùng |
| `0x73` / `0x74` | `72 05 73|74 <trang 1..11> ck` | DTC lưu / hiện hành; đáp `02 0C 74 <trang> 00 m1 s1 m2 s2 m3 s3 ck` |
| `0x60` | `72 05 60 01 28` | **xóa DTC – BỊ KHÓA** |

## 4. Bố cục dữ liệu (offset `d[n]` = byte dữ liệu thứ n ngay sau `02 len 71 <bảng>`)
| Bố cục | Bảng | Các trường | Chữ ký | Mức |
|---|---|---|---|---|
| `ab2023_t17` | 0x17 | RPM d0–1; TPS_V d2×5/256; TPS d3; IAT d7−40; ECT d9−40; VBAT d10/10; tốc độ d15 | d4,d5 = FF FF | **A✓** (log thật, 438 dòng khớp) |
| `wave_t17` | 0x17 | RPM d0–1; ECT d5−40; EOT d9−40; VBAT d10/10; INJ d11–12/200; IGN d13/2−64; tốc độ d15 | d6..8 = FF | B |
| `h11_t11` / `h11_t10` | 0x11 / 0x10 | RPM d0–1; ECT d5−40; IAT d7−40; MAP d9; VBAT d12/10; tốc độ d13 | – | B (CRF250L/CBR) |
| `k2c_t17` | 0x17 | RPM d0–1; ECT d5; IAT d7; MAP d9 (**sai**: d8/d9 = nhiệt độ dầu, FF khi không lắp); VBAT d10; INJ d11–12×0,004; IGN d13; tốc độ **d15** | – | VBAT và tốc độ (một điểm) đã kiểm trên xe K2CF thật 2026-12-17; còn lại **H**. Xem docs/17 |
| `k2c_t11` | 0x11 | như trên đến VBAT d10; SPEED d11; INJ d12–13; IGN d14 | – | **H** |

ECM ID tham chiếu (**chưa kiểm**, nguồn thứ cấp): K2CA-V11 = `01 03 FD 11 01`; K2CF-VA1 = `01 04 DF 11 01`.

### Những chỗ báo cáo K2C tự mâu thuẫn / không khớp nguồn khác
1. Phần 1 xếp offset byte ở “Cấp 2 – cần test thật”, phần 5 lại gán “Đã xác minh” → coi là **chưa xác minh**.
2. ECT ở byte khung 9 (= d5) **khớp bố cục Wave/SmartGauge**, không khớp Air Blade (ECT d9). Hai họ này có thể giống nhau hoặc khác nhau trên K2C – đây chính là việc bộ dò phải phân xử bằng dữ liệu thật.
3. Hệ số INJ: ×0,004 (báo cáo) / ÷200 (SmartGauge = ×0,005) / ÷256 (hngvu) → không chốt; UI chỉ nhãn “ứng viên”.
4. TPS%: ÷1,56 / ×0,5 / ÷16 / thô → hiển thị **TPS (V)** và hiệu chuẩn min/max tại xe.

## 5. Quy tắc chấm điểm bố cục (`layout_scorer.cpp`)
Mỗi bố cục ứng viên được giải mã trên N khung (mặc định 8, cách 100 ms) rồi cộng/trừ điểm:
- **Dải vật lý** (điểm tỉ lệ độ “khó trúng ngẫu nhiên”): VBAT 8–16,5 V (+25/−40) · RPM 0–14000 (+10/−30) · ECT −40…150 (+10/−25) · MAP 10–105 kPa (+8/−20) · IAT −40…120 (+6/−20) · EOT (+4/−10) · tốc độ/INJ/IGN/TPS_V (+1). Cảm biến cơ bản báo “không có” (FF) bị phạt.
- **Chữ ký byte cố định** (chỉ khi có bằng chứng): lệch → −40 + vi phạm; khớp → +8/byte.
- **Quan hệ**: ECT không được thấp hơn IAT quá 20 °C.
- **Ổn định theo thời gian**: VBAT dao động ≤ 0,8 V; nhiệt độ không nhảy > 5 °C/100 ms; RPM không nhảy > 4000.
- Kết luận `CONFIDENT` khi: 0 vi phạm, điểm ≥ 40, ≥ 3 khung, cách bố cục thứ hai ≥ 15 điểm; `AMBIGUOUS` nếu 0 vi phạm nhưng thiếu khung/khoảng cách; còn lại `NONE`.

**Hiệu chuẩn:** trọng số/ngưỡng được chỉnh trên dữ liệu **tổng hợp** (giả lập) + 1 log thật tĩnh (xe tắt máy). Chưa được kiểm trên Vision K2C. Đo trên 600 ECU “bố cục lạ” giả lập: 0 lần CONFIDENT sai (đo riêng 1000 mẫu: 1 lần, ~0,1 %).

## 6. Kế hoạch test xe thật (để nâng mức)
1. Cắm máy đọc, **chỉ đọc**; ghi log thô (SD) mọi khung gửi/nhận, kèm thời điểm.
2. Xe tắt máy → nổ không tải → vặn ga nhẹ/đều → đạp số/tăng tốc (khi xe chạy bánh sau nhấc lên): ghi cả chuỗi để `byte_analyzer` tìm byte theo RPM/TPS/tốc độ.
3. So đồng hồ gốc: nhiệt độ nước, tốc độ, điện áp ắc quy → xác nhận hệ số.
4. Ghi lại: ECM ID thật, tổ hợp (biến thể, timing) đánh thức thành công, echo có/không, bảng nào trả dữ liệu.
5. Cập nhật `profile_db.cpp` (ECM ID, bố cục, `CONF_CONFIRMED`) rồi thêm log vào `tools/pc_tests/fixtures/` và kịch bản phát lại.
