# REPOSITORY_ANALYSIS

Ghi chú đọc mã từ các repo đã `git clone` (trừ terrafirma2021 – clone lỗi, chỉ đọc README qua web). Mức: A✓ = tôi đã tự kiểm artefact; A/B/C/D xem [README](README.md). **Giấy phép (vòng 2 đã đọc nội dung)**: GPL-3.0 = andreibaw, facepot404, f1n41, aster94, Adeen117, blaisejarrett, MotoLink, AlexDev-TH, Honda-Motorcycle-Dash; MIT = sophienyaa/ECU-Tools, seife, JackHat1, atoid, SmartFI-Diag; **SmartGauge = CC BY-NC-ND 4.0** (không dùng lại, có kèm quảng cáo QR Shopee); không có LICENSE: ab125-kline, hngvu245, abyryn (x2), jhurff, kerpz, Artid1994, Autotronic. Repo không có LICENSE = mặc định mọi quyền được giữ → **không sao chép mã**, chỉ tham khảo đặc tả.

## Bảng tóm tắt
| Repo | Nền tảng | Có LICENSE | Mức | Dùng làm gì |
|---|---|---|---|---|
| quangvd917/ab125-kline | ESP32 + L9637D, Air Blade 125 2023 | không | **A✓** | Tham chiếu chính: wake, echo, bảng 0x17, DTC |
| oJudgeStore/SmartGauge_for_Honda | ESP32 | CC BY-NC-ND 4.0 | B | Tự dò bảng, reconnect, layout theo ECU |
| andreibaw/Honda_K-Line_KWP2000 | Arduino/ESP, CBR600RR | GPL-3.0 | A | Bảng 0x10, 0xD1, keep-alive |
| sophienyaa/Honda-Motorcycle-ECU-Tools | ESP32/Arduino, CRF250L | MIT | A | Bảng 0x11, DLC, wake kiểu B |
| facepot404/Honda-ECU-Logger | Wave 125i 2021 | GPL-3.0 | A | Danh sách lệnh cho phép (whitelist) |
| seife/honda-ecu-minidash | ESP32 | MIT | A | Tính tiêu thụ, hiển thị |
| Adeen117/HondaECU | Python + cáp FTDI | GPL-3.0 | A | Tham chiếu lệnh ECM ID/DTC; phần flash **loại** |
| blaisejarrett/Honda-Gen-PGM-FI-Interface | – | GPL-3.0 | B | Chỉ tham khảo |
| f1n41/ESP32-Motorcycle-Dash | ESP32 | GPL-3.0 | B | Wake kiểu B, tính số từ tốc độ |
| kerpz/ArduinoHondaOBD, UNI | Arduino | không | B | Ô tô 9600 baud – **không dùng** |
| aster94/Keyword-Protocol-2000 | Arduino | GPL-3.0 | B/D | KWP2000 chuẩn ISO; Honda xe máy không theo |
| jhurff/yamaha-ecu-tool | Python, outboard | không | D | Loại |
| josapratama/SmartFI-Diag-Universal | – | MIT | D | Loại (nhiều chỗ không nhất quán) |
| fpoussin/MotoLink, AlexDev-TH/TunerPro-HondaECU, Sirawit45/josave-tuner | công cụ tune/ghi | – | ngoài phạm vi | Chỉ ghi nhận, không dùng |
| terrafirma2021/Yamaha-DataLogger | ESP32-S3, Yamaha | chưa kiểm (repo 403/404) | A (README + zip bắt tín hiệu A✓) | Duy nhất có log Yamaha thật |

## Ghi chú theo repo

### ab125-kline (A✓)
- Luồng: wake `FE 04 FF FF` → chờ 200 ms → init `72 05 00 F0 99` → vòng đọc bảng 0x17 (~7 Hz) → đọc DTC theo trang.
- **So khớp echo** từng byte gửi: sai khác = lỗi dây/chập; đây là cơ chế phát hiện lỗi truyền hữu ích nhất ngoài checksum.
- Log mẫu của tác giả: tôi đã kiểm bằng script (checksum, len, công thức) – 0 lỗi (xem [DATA_DECODING](DATA_DECODING.md)). Giới hạn: log là máy tắt, nên RPM = 0.
- Có lệnh xóa DTC; trong dự án của ta phải tắt mặc định.
- Rủi ro: hệ số giải mã gắn với Air Blade 2023, không tổng quát.

### SmartGauge (B)
- Có `sgKLineWakeup` (thử A rồi `2C 54 4E 23`), `sgProbeTables` (dò các bảng 0x17/0x67/0x10/0x11/0x13/0x60/0x61/0x63/0x20/0x70/0xD1), `SG_MAIN_LAYOUTS` (layout A/B), `sgDecode*`, bộ đếm lỗi liên tiếp → `sgScheduleReconnect()`, `Dtc.cpp`.
- Ý tưởng **dò bảng + chọn layout** là điều ta cần. Bất cập: layout lấy từ PDF không truy cập được; công thức TPS ×0.5 và vị trí ECT/EOT mâu thuẫn ab125 (xem DATA_DECODING). Không có xác nhận trên xe thật trong repo (mức B).
- Ghi chú an toàn của tác giả: không nối 12 V K-line vào chân ESP32 trực tiếp.

### andreibaw (A, GPL-3.0)
- Bảng 0x10 (CBR600RR) và 0xD1; ECU ngủ sau ~2–3 s; pull-up 510 Ω. GPL-3.0: sao chép mã sẽ buộc công khai toàn bộ firmware cùng giấy phép → **chỉ dùng đặc tả, tự viết lại**.

### sophienyaa (A, MIT)
- Bảng 0x11 (CRF250L), DLC pin, wake `FE 04 72 8C`. MIT cho phép dùng lại với ghi công, nhưng mã dùng phép toán số nguyên có thể mất độ chính xác (làm tròn khi chia) → nên viết lại.

### facepot404 (A)
- Có danh sách lệnh được phép gửi (whitelist) – mẫu tốt cho nguyên tắc **chỉ đọc**.

### Adeen117/HondaECU
- Hữu ích để đối chiếu khung và ECM ID; phần ghi flash (`0x7E…`) **không được dùng** theo ràng buộc đề bài.

### SmartFI-Diag-Universal (D)
- Honda fast-init 25/25 ms mâu thuẫn tất cả dự án A; nhãn `72 05 71 00` là "DTC" (thực tế là ECM ID); plugin Yamaha dùng khung mượn từ Honda. **Loại.**

### jhurff/yamaha-ecu-tool (D)
- Xe thuyền outboard; Local ID "guessed/inferred" theo chính tác giả. **Loại.**

### terrafirma2021/Yamaha-DataLogger
- Clone, codeload zip, api.github.com đều 403; blob/raw 404 → mã `yamaha/`, `ECU Log.txt`, `Yamaha Protocol Analysis.zip` **vẫn chưa mở**. Bù lại: zip bắt logic analyzer trên Arduino Forum đã được tôi mở và kiểm checksum (A✓, xem [DATA_DECODING](DATA_DECODING.md) R2.6).

## Khuyến nghị tái sử dụng
1. Viết lại từ **đặc tả** (khung, wake, bảng), không copy mã GPL/không giấy phép.
2. Lấy cấu trúc "dò bảng → chọn decoder theo ECM ID" của SmartGauge, nhưng thay công thức bằng thứ đã kiểm (ab125).
3. Kế thừa kỹ thuật so khớp echo của ab125 và whitelist của facepot404.

## Vòng 2 – repo mới đọc
| Repo | Nền tảng | Giấy phép | Mức | Ghi chú |
|---|---|---|---|---|
| hngvu245/honda-k-line | ESP32, họ H11 | không có | B | bảng 0x11; kim phun ÷256; kéo lên 510 Ω |
| atoid/DashBle, Dash, ECUemu | Honda | MIT | A | D1 và bảng; mạch cách ly quang |
| sophienyaa/Honda-Motorcycle-Dash | ESP32 | GPL-3.0 | B | màn hình đồng hồ |
| tn-nonthawat/thunder-gauge | ESP32, Wave 110i 2012 | – | A | bảng 17, 20, D1 |
| moomdate/redline-gauge | ESP32 | – | B | tác giả: chưa chạy trên xe |
| JackHat1/MT07_CAN_Project | ESP32 | MIT | B | ID CAN MT-07; mã không nhất quán |
| abyryn/AMQC-WRT-Diagnosis, remap-ecu-honda | – | không có | **D** | loại |
| Artid1994/Honda-K-Line-smart-guage-esp32-project-v1 | ESP32 | không có | B/D | bản sao hệ SmartGauge |
| Svobrien/HondaECU-1, roccofz1/HondaECU, ekomook/HondaECU | Python | – | A (tham chiếu) | fork HondaECU; phần flash loại |
| gbuzogany (gbuzogany.com/hack) | – | – | A | phân tích Honda |
| AutotronicCommunity/Honda_Keihin_KLine_Protocol | – | không có | A (README) | ví dụ README **không** qua checksum |

**Cảnh báo giấy phép**: GPL-3.0 buộc công khai mã nguồn dẫn xuất; CC BY-NC-ND và "không LICENSE" = **không sao chép**. Khuyến nghị cuối: viết lại từ đặc tả, dùng mã MIT chỉ khi ghi công.

**Issues đã đọc**: ab125, sophienyaa, thunder-gauge, SmartGauge, andreibaw (không có phát hiện mới ảnh hưởng giao thức ngoài các ca không đáp đã ghi). Issues terrafirma: 404.
