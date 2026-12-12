# ECU_RESEARCH – Đọc dữ liệu ECU xe máy Honda & Yamaha bằng ESP32

Ngày nghiên cứu: 03/12/2026. Phạm vi: **chỉ đọc/chẩn đoán**, không ghi flash, không vô hiệu hóa bảo vệ, không đụng immobilizer. Không sửa firmware.
Thư mục này **chưa commit** (chờ bạn xem). Đã có **Vòng 2** (bổ sung dưới cùng).

## Cách đọc mức bằng chứng
| Mức | Ý nghĩa |
|---|---|
| **A✓** | Có log/mã thật **và tôi đã tự kiểm lại** (chạy script lên log) |
| **A** | Repo/bài viết có log, mã, ảnh dao động ký hoặc video của xe thật, tôi đọc được mô tả/mã nhưng chưa kiểm artefact |
| **B** | Có mã triển khai giao thức, chưa thấy bằng chứng chạy trên xe (hoặc tác giả ghi rõ "chưa thử trên xe") |
| **C** | Tài liệu, thảo luận, sơ đồ, hoặc nguồn chính thức mô tả phương pháp |
| **D** | Suy luận, tự đoán, hoặc mâu thuẫn với bằng chứng mức A |

## Trả lời 10 câu hỏi

**1. Dự án mã nguồn mở nào đọc được ECU Honda?** Có nhiều, tất cả cùng một giao thức K-line riêng của Honda (10400 baud, khung `72 len cmd … cks`):
`quangvd917/ab125-kline` (A✓), `andreibaw/Honda_K-Line_KWP2000` (A), `sophienyaa/Honda-Motorcycle-ECU-Tools` (A), `tn-nonthawat/thunder-gauge` (A, Wave 110i), `facepot404/Honda-ECU-Logger` (A, Wave 125i), `oJudgeStore/SmartGauge_for_Honda` (B), `seife/honda-ecu-minidash` (A, CTX700), tài liệu Gonzo CTX-OBD (A), HondaECU của RyanHope/Adeen117 (A, nhưng có ghi flash nên chỉ tham khảo phần đọc). Chi tiết: [PROJECT_CATALOG.md](PROJECT_CATALOG.md).

**2. Dự án nào đọc được ECU Yamaha?** Ít và khác hẳn Honda. Bằng chứng mạnh nhất là `terrafirma2021/Yamaha-DataLogger` (A, ESP32-S3 + L9637D): đọc luồng 5 byte giữa đồng hồ và ECU (XT660X 2005 và các đời tương tự), không phải chẩn đoán chủ động. MT-07 dùng CAN 500 kbps (`JackHat1/MT07_CAN_Project`, B). **Không tìm thấy dự án mở nào đọc ECU Yamaha phun xăng ở Đông Nam Á (Exciter, NMAX, Aerox, Grande, Mio…) qua giao thức YDT.** Chỉ có công cụ thương mại đóng.

**3. Có dự án ESP32/C3 giống kiến trúc của mình không?** Có. Gần nhất: `SmartGauge_for_Honda` (ESP32 + TFT 3.5" cảm ứng 320×480 + K-line), `ab125-kline` (ESP32-C3 + L9637D), `andreibaw` (ESP32-S3 + L9637D), `terrafirma2021` (ESP32-S3 + L9637D). Chưa dự án nào có thêm CAN (SN65HVD230) và cả Honda lẫn Yamaha trong cùng một thiết bị với bằng chứng thật. `josapratama/SmartFI-Diag-Universal` nói làm được nhưng giao thức tự đoán (mức D, xem [REPOSITORY_ANALYSIS.md](REPOSITORY_ANALYSIS.md)).

**4. Giao thức nào đã được chứng minh?**
- Honda K-line 10400 8N1, đánh thức 70 ms thấp + 130 ms cao, `FE 04 …`, `72 05 00 F0 99`, đọc bảng `72 05 71 <bảng> cks`: **A✓**.
- Honda đọc/xóa DTC (`0x74/0x73` đọc, `72 05 60 03 26` xóa): A✓ trên Air Blade 2023 (có tạo lỗi thật 8-1).
- Yamaha luồng 5 byte đồng hồ↔ECU (16 040 baud): **A✓** về khung và checksum (vòng 2); hệ số quy đổi chưa công bố.
- Yamaha CAN 500 kbps (MT-07): B/C.
- KWP2000 chuẩn (`C1 33 F0 81 65`) trên YZF-R125: C.

**5. Đọc được RPM, TPS, nhiệt độ, điện áp không?** Honda: **có**, RPM, TPS, ECT, IAT, điện áp ắc quy, tốc độ (tùy ECU), MAP, thời gian phun, góc đánh lửa, O2, ECM ID, DTC. Yamaha (đời cũ): RPM, tốc độ, nhiệt độ nước, mã lỗi, số. Chi tiết công thức và chỗ mâu thuẫn: [DATA_DECODING.md](DATA_DECODING.md).

**6. Phần cứng tối thiểu?** ESP32 + một transceiver K-line (L9637D) + điện trở kéo K lên 12V (~510 Ω) + bảo vệ nguồn. **Mạch của bạn đã có đủ** (U10 L9637D, UART1 IO17/IO21, VCC 3,3V hợp lệ theo datasheet 3–7V). Xem [HARDWARE_ANALYSIS.md](HARDWARE_ANALYSIS.md).

**7. Repo nào tái sử dụng trực tiếp?** Về **sự kiện giao thức** thì dùng được cả ab125-kline, SmartGauge, andreibaw, sophienyaa. Về **mã** (đã đọc nội dung giấy phép ở vòng 2): MIT = sophienyaa/ECU-Tools, seife, JackHat1, atoid; GPL-3.0 = andreibaw, facepot404, f1n41, aster94, Adeen117…; **SmartGauge = CC BY-NC-ND 4.0 (không dùng lại)**; **ab125-kline, hngvu245, Autotronic… không có LICENSE** (mặc định giữ mọi quyền). Khuyến nghị: tự viết lại từ đặc tả (không copy mã).

**8. Dự án tốt nhất?** `quangvd917/ab125-kline`: log thật, kiểm tạo lỗi thật, đọc và xóa DTC, bằng chứng đo được. Tài liệu nền: Gonzo CTX-OBD.

**9. Một firmware cho cả Honda lẫn Yamaha được không?** Honda: được ngay, bằng chứng đủ. Yamaha: được về mặt kiến trúc (cùng phần cứng K-line + CAN), nhưng **giao thức Yamaha SEA chưa có tài liệu mở**, phải bắt gói trên chính xe trước khi viết decoder. Đề xuất: tầng driver tách riêng, Honda trước, Yamaha ở chế độ "sniff + log HEX" trước.

**10. Trình tự thử nghiệm?** [IMPLEMENTATION_PROPOSAL.md](IMPLEMENTATION_PROPOSAL.md), phần "Kế hoạch thử nghiệm" (bench → xe tắt máy → nổ máy → DTC).

## Lưu ý quan trọng
- **Layout bảng dữ liệu khác nhau giữa các họ ECU Honda**: vòng 2 xác nhận có (ít nhất) **hai layout**: họ H11/H10 (bảng `0x11`/`0x10`, kiểm bằng khung checksum đúng) và bảng `0x17` (Air Blade 2023 ≠ Wave/K25). Công thức TPS % vẫn mâu thuẫn → hiển thị TPS (V) + hiệu chuẩn. Đừng hardcode; nhận dạng theo ECM ID (bảng `0x00`) và quét bảng.
- **Honda đời mới có thể dùng CAN** (CB1000R 2021: K-line chỉ tới BCM/ABS). Chưa xác định cho PCX160/ADV160/Vario160/Air Blade 160. Cần đo chân DLC trên xe cụ thể.
- Một số kết quả tìm kiếm là **mã tự đoán** (`jhurff/yamaha-ecu-tool` là xe thuyền, `SmartFI-Diag-Universal` Yamaha/Honda plugin). Đã loại.
- Phần chưa làm xong: xem "Vòng chưa hoàn thành" trong [SEARCH_LOG.md](SEARCH_LOG.md) (đã cập nhật vòng 2).

## Cập nhật vòng 2 (kết quả)
**Đã làm xong:**
- **Đính chính**: TH8056 là bộ thu phát **CAN dây đơn**, không phải K-line → loại. SmartGauge là CC BY-NC-ND 4.0 (trước đây tôi ghi "chưa rõ"). ab125-kline **không có LICENSE**.
- **Yamaha, A✓ (tôi tự kiểm)**: mở được zip bắt tín hiệu trên Arduino Forum (1,36 MB). Khung 6 byte `01 | RPM | VSS | ERR | TEMP | CKS`, **CKS = tổng 4 byte dữ liệu**, 3145/3147 khung đúng; 16 040 baud (26/28 phiên). **Không có hệ số quy đổi** nên tôi không suy ra vòng/phút hay °C.
- **Honda**: dump CRF250L (sophienyaa) kiểm được; bố cục H11/H10 đã lập bảng; wake có hai khung A-level; có ca **không đáp** (PCX 2015, CBR600RR 2006, Future 125 FI 2023 – chưa rõ nguyên nhân).
- **Mới đọc**: hngvu245, atoid (3 repo), sophienyaa/Dash, JackHat1 (ID CAN MT-07: `0x20A/0x216/0x236/0x23E`, mã không nhất quán), AutotronicCommunity, abyryn (D), bài iwasz (XJ6SA 16 064 baud), PVTech, AiM R3/R1/R6, Honda R&D 2008 (điện áp DLC: K 6–16 V, CAN 1,4–3,6 V), luận văn học thuật. URL thật nay ở [SOURCES](SOURCES.md).
- **Diễn đàn**: 1000rr.net, Arduino Forum (4 thread), Hackaday, MHH đã tìm; Issues đã đọc cho ab125, sophienyaa, thunder-gauge, SmartGauge, andreibaw.

**Vẫn chưa làm được (thành thật):**
- Mã `yamaha/`, `ECU Log.txt`, `Yamaha Protocol Analysis.zip` **trong repo terrafirma2021**: GitHub từ chối (403/404). Dùng zip trên Arduino Forum thay thế.
- Reddit, EEVblog, Electro-Tech-Online, ECU Connections: không tìm thấy nội dung liên quan.
- PCX160/ADV160/Vario160/Air Blade 160/Winner X: **không có nguồn mở**; K-line hay CAN chưa biết.
- Yamaha SEA (Exciter/NMAX/Aerox/Mio…): chưa có giao thức mở; hệ số RPM/nhiệt của luồng 5 byte chưa công bố.
- Hệ số TPS %, kim phun (÷256 vs ÷200), nguyên nhân Future 125 không đáp: chưa chốt.

## Mục lục
[SEARCH_LOG](SEARCH_LOG.md) · [PROJECT_CATALOG](PROJECT_CATALOG.md) · [HONDA_RESEARCH](HONDA_RESEARCH.md) · [YAMAHA_RESEARCH](YAMAHA_RESEARCH.md) · [PROTOCOL_ANALYSIS](PROTOCOL_ANALYSIS.md) · [HARDWARE_ANALYSIS](HARDWARE_ANALYSIS.md) · [DATA_DECODING](DATA_DECODING.md) · [REPOSITORY_ANALYSIS](REPOSITORY_ANALYSIS.md) · [COMPATIBILITY_MATRIX](COMPATIBILITY_MATRIX.md) · [IMPLEMENTATION_PROPOSAL](IMPLEMENTATION_PROPOSAL.md) · [SOURCES](SOURCES.md)
