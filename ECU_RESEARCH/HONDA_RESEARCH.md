# HONDA_RESEARCH

## Tóm tắt
Xe máy Honda PGM-FI (Keihin) dùng **K-line 10400 baud 8N1 với khung riêng** (header `0x72`/`0x02`, checksum `0x100 − Σ`), **không** phải OBD-II và không phải KWP2000 chuẩn ISO 14230 (không có byte định dạng/địa chỉ nguồn–đích kiểu `8x tgt src`). Đây là nhóm có bằng chứng tốt nhất: ≥7 dự án độc lập cho cùng kết quả (xem [PROJECT_CATALOG](PROJECT_CATALOG.md)).

## Hệ sinh thái
| Mặt | Điều đã biết | Nguồn / mức |
|---|---|---|
| Công cụ chính hãng | HDS (Honda Diagnostic System) trên xe máy; DTC cũng nháy qua đèn FI khi nối tắt chân SCS | A (ab125 mô tả SCS 4,7 V) |
| ECU | Keihin (mã `38770-xxx-xxx` đời cũ, `30400-xxxx-xxx` đời mới ở Indonesia/Thái); Shindengen (V850/RH850) xuất hiện ở xe mới | C (HondaECU, BikeStudio) |
| Cổng DLC | 4 chân đỏ (xe hiện đại) dưới ghế/hộc/đèn pha tùy xe; ô tô cũ 3 chân | C (henduino.github.io, sophienyaa) |
| Đọc live data | Bảng dữ liệu `71 <bảng>`; mỗi ECU trả một tập bảng riêng | A |
| Đọc DTC | `74`/`73` trang 1–11 | A✓ |
| Xóa DTC | `60 03` | A✓ (ab125); là lệnh ghi |

### Chân DLC: ba nguồn **mâu thuẫn**
- sophienyaa (CRF250L, giắc Sumitomo 6187-4441): `1 GND, 2 Reset, 3 +12V, 4 K-line`.
- SmartGauge: `1 GND, 2 K-line, 4 +12V` (chân 3 không dùng).
- redline-gauge (theo màu dây giắc): cam = K, xanh lá = GND, trắng/đen = +12 V sau khóa, nâu = SCS.
- HondaECU (chân **trên ECU** M16C 33P): `GND 10, +12V 1, K 30`.
→ **Đo bằng đồng hồ trên xe thật** trước khi cắm. Dấu hiệu theo ab125: K ~11,7 V khi không tải (idle), SCS ~4,7 V, +12 V chỉ khi bật khóa.

## Các đời / dòng đã thấy trong bằng chứng
| Xe | ECU | Bảng trả lời | Nguồn | Mức |
|---|---|---|---|---|
| Air Blade 125 2023 (VN) | không nêu mã | `17` (19 byte), `20` (4 byte), `D0`, `D1`; `10–13`, `21` rỗng | ab125-kline | A✓ |
| Wave 110i 2012 | – | `17`, `20`, `D1` (không MAP/IAT/tốc độ) | thunder-gauge | A |
| Wave 125i 2021 | 38770-K73-T61 | `17`, `20`, `D1` | facepot404 | A |
| Wave 110i/125i (ECU để bàn) | – | `17, 20, 70, 67, D1, 00` | SmartGauge | B |
| CBR600RR 2005 | – | `10`, `D1` | andreibaw | A |
| CRF250L | – | `11`, `D1` | sophienyaa | A |
| CTX700 | – | `00, 10, 11, 60, 61`… | Gonzo, seife | A |
| CBR1000RR | – | quét 0–255 | 1000rr.net | A |
| Honda K25 901 | – | `00`, `11`, `17` | Autotronic | A |
| CBR500R, VFR800, Varadero | – | đã có người nhắc dùng, không có kết quả công bố | forum | D |

## Điểm cần cảnh báo
1. **Layout khác nhau theo ECU** (mâu thuẫn TPS, ECT/EOT; [DATA_DECODING](DATA_DECODING.md)). Chiến lược: đọc `0x00` (ECM ID) → tra hồ sơ; không có hồ sơ → chỉ log HEX và hiển thị các trường "đã biết chắc" (RPM, điện áp TPS, ắc quy).
2. **Xe CAN**: CB1000R 2021: "K-line chỉ nối BCM và ABS; CAN chỉ nối ECU" (netcult HUD ECU Hacker manual, C). Thunder Gauge cảnh báo "xe có CAN sẽ không dùng được". Với PCX160/ADV160/Vario160/Air Blade 160/Winner X chưa có nguồn mở; thương mại ghi cả "CAN và K-LINE" cho nhóm xe 2021–2024. Cần thử trên xe thật: wake K-line không trả lời mà DLC có CAN-H/L → dùng chế độ CAN lắng nghe.
3. **Đừng tin "Honda dùng KWP2000 fast-init 25/25 ms"**: các dự án A đều dùng 70 ms thấp + 120–130 ms cao + gói `FE 04…`. SmartFI-Diag-Universal dùng 25/25 ms (mức D).
4. **Keihin vs Shindengen**: mọi tài liệu đọc live data mở tôi thấy đều từ ECU Keihin; Shindengen chỉ thấy trong công cụ ghi flash thương mại. Không có bằng chứng đọc live data Shindengen bằng giao thức này.
5. Cùng một xe có thể có **ECU khác tùy năm** ("Honda is extremely inconsistent", HUD ECU Hacker).

## Khuyến nghị cho dự án
Honda là mục tiêu đầu tiên: giao thức đã rõ, mạch của bạn (L9637D + ESP32-S3) đúng loại phần cứng mà `ab125`, `andreibaw`, `SmartGauge` dùng. Với xe của bạn (khả năng cao là Honda Việt Nam: Air Blade/Wave/Winner/Vision/Lead/SH), bước đầu tiên là **quét bảng chỉ-đọc và lưu HEX**, so với bảng trong [DATA_DECODING](DATA_DECODING.md).

---

# Vòng 2 – bằng chứng xe mới và ca lỗi

| Xe | Bằng chứng | Mức | Ghi chú |
|---|---|---|---|
| CB500F | sophienyaa/hngvu: họ H11 | B | cần log kèm ECM ID |
| CB650F | Arduino Forum | C | có đọc được, chi tiết hạn chế |
| CRF250L | sophienyaa, dump `Tables-With-Data-CRF250L` | A✓ | bảng 0x11/0x70/0x20/0xD1 |
| CBR600RR 2006 | báo cáo **không đáp wake** | C | chưa có nguyên nhân |
| Vario 125 (2019) | một báo cáo/ repo | C | |
| Scoopy eSP110 | một báo cáo | C | |
| PCX 2015 | báo cáo wake không đáp; MCU Innovations (thương mại) nói đọc được qua K-line | C | mâu thuẫn |
| Future 125 FI 2023 | báo cáo lỗi echo, **chưa giải quyết** | C | không suy nguyên nhân |
| PCX160 / ADV160 / Vario160 / Air Blade 160 / Winner X | chỉ có tuyên bố thương mại, một số nội dung trông như AI | C/D | **K-line hay CAN vẫn chưa xác minh** |
| CB1000R 2021 | K-line chỉ tới BCM/ABS, CAN tới ECU (HUD ECU Hacker manual) | C | |

Nguồn: Gonzo (`Honda-data-tables.pdf`, `gonzos.net/projects/ctx-obd`), 1000rr.net, Arduino Forum, Honda R&D Technical Review 2008. Chi tiết URL tại [SOURCES](SOURCES.md).

Kết luận: không có nguồn mở cho dòng 160 cc. Cách xử lý duy nhất đúng: chế độ quan sát (thử wake nhiều biến thể, nếu im thì nghe CAN listen-only) và **ghi log thật** trước khi thêm vào ma trận.
