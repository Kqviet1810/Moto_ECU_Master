# PROJECT_CATALOG

Mức bằng chứng: xem [README](README.md). "Ngày" = ngày tạo/đẩy gần nhất theo GitHub. Giấy phép chỉ ghi khi thấy trên trang.
Phần ghi flash/remap (HondaECU, TunerPro-HondaECU, josave-tuner, HDiag/YDiag, SmartFi…) **ngoài phạm vi** (yêu cầu của dự án: chỉ đọc), liệt kê ở mục cuối để biết.

## A. Honda – đọc dữ liệu (K-line, 10400 baud)

| # | Dự án / nguồn | Tác giả | Ngôn ngữ / MCU | Xe đã thử | Dữ liệu đọc được | Mức | Hạn chế | File quan trọng |
|---|---|---|---|---|---|---|---|---|
| H1 | [quangvd917/ab125-kline](https://github.com/quangvd917/ab125-kline) (2026-10) | quangvd917 | C++ PlatformIO / ESP32-C3 SuperMini + L9637D (bản v1: ESP32 + 2N2222) | Air Blade 125 2023 (VN) | RPM, tốc độ, ECT, IAT, TPS, ắc quy; DTC hiện tại + đã lưu; **xóa DTC (đã thử)** | **A✓** | 1 xe; byte 11–14, 16–18 chưa rõ; chưa thấy giấy phép | `docs/protocol.md`, `firmware/kline-reader/src/main.cpp`, `src/dashboard.h`, `docs/sample-logs/` |
| H2 | [andreibaw/Honda_K-Line_KWP2000](https://github.com/andreibaw/Honda_K-Line_KWP2000) (2025-12) | andreibaw | C++ PlatformIO / ESP32-S3-Zero + L9637D + OLED + web | CBR600RR 2005 | Bảng `0x10`: RPM, TPS, ECT, IAT, MAP, ắc quy, tốc độ; `0xD1`: số/kickstand/động cơ | A | Ảnh dao động ký có trong repo; GPL-3.0; 2 commit | `README.md`, `src/`, `images/Osc*.png` |
| H3 | [sophienyaa/Honda-Motorcycle-ECU-Tools](https://github.com/sophienyaa/Honda-Motorcycle-ECU-Tools) (2020) | sophienyaa | Arduino / ESP32 (Serial2) | CRF250L (VFR800 chưa thử) | Bảng `0x11` + `0xD1`; quét 256 bảng | A | Dùng phép chia nguyên (mất độ chính xác); công thức TPS% khác repo khác; MIT | `scan.ino`, `ecu_tft.ino`, `Tables-With-Data-CRF250L` |
| H4 | [tn-nonthawat/thunder-gauge](https://github.com/tn-nonthawat/thunder-gauge) (2026-11) | tn-nonthawat | Arduino / ESP32-C3 | Wave 110i 2012 (đã thử xe thật) | Bảng `0x17`, `0x20`, `0xD1`; tự dò bảng `17,67,10,11,13,60,61,63` | A | Mới (25 commit); tự ghi "không chạy với xe CAN"; chưa đọc mã | `firmware/thunder_gauge_lite/` |
| H5 | [facepot404/Honda-ECU-Logger](https://github.com/FACEPOT40/Honda-ECU-Logger) (2026-11) | FACEPOT40 | Python/PySide6 + Android, cáp FTDI K-line | Wave 125i 2021 (ECU 38770-K73-T61) | RPM, TPS, ECT, ắc quy, thời gian phun, góc đánh lửa, O2, tốc độ, STFT, số; DTC | A | Không phải ESP32; whitelist chỉ-đọc rất tốt (mẫu thiết kế) | `tools/m0_probe.py` |
| H6 | [oJudgeStore/SmartGauge_for_Honda](https://github.com/oJudgeStore/SmartGauge_for_Honda) (2026-10) | oJudgeStore | C++ Arduino / **ESP32-3248S035R (TFT 3,5" 320×480 cảm ứng)** + L9637D/MC33660/Si8621 | Wave 110i/125i; xác nhận trên **ECU để bàn** | Bảng `17,67,10,11,13,60,61,63,20,70,21,71,D1,00`; đọc/xóa DTC | B | README: "chưa kiểm chứng trên xe đang chạy"; trích dẫn "PGMFI HONDA.pdf" không có trong repo; có LICENSE + NOTICE | `src/Protocol.cpp`, `src/Dtc.cpp`, `src/Gui.cpp` |
| H7 | [seife/honda-ecu-minidash](https://github.com/seife/honda-ecu-minidash) (2026-05) | seife | MicroPython / Raspberry Pi Pico W | CTX700 | Bảng dữ liệu → tính lượng xăng tiêu thụ | A | Không phải ESP32; MIT | `ecu.py`, `tables.py` |
| H8 | [Gonzo CTX-OBD](https://gonzos.net/projects/ctx-obd) | Gonzo | Python / Raspberry Pi + FT232RL | CTX700 (chạy 2016–2019) | Bảng 00, 10, 11, 60, 61; hướng dẫn tự dò bảng; công thức | A | Trang gốc pgmfi.org đã sập; PDF "Honda Data Tables" không truy cập được | trang web |
| H9 | [AutotronicCommunity/Honda_Keihin_KLine_Protocol](https://github.com/AutotronicCommunity/Honda_Keihin_KLine_Protocol) (2021) | Autotronic (Indo) | tài liệu + mạch | ECU Honda K25 901 | ECM ID `00`, bảng `11`, `17`; **ECU ngủ sau ~2 s**; wake `FE 04 72 8C` → trả `0E 04 72 7C` | A | Có file REQUEST/RESPONSE thật; ít mô tả | `README.md`, `REQUEST - RESPONSE ECU HONDA K25 901.txt` |
| H10 | [1000rr.net "K-Line ECU logging"](https://www.1000rr.net/threads/k-line-ecu-logging.247922) (2018) | PuffTheMagic | Python / Raspberry Pi | CBR1000RR | Quét bảng 0–255, in giá trị RPM/TPS/ECT/IAT/MAP/ắc quy/tốc độ; wake `FE 04 FF FF` | A | Forum | bài #1, #7 |
| H11 | [gurumeditation.org CBR500R](https://gurumeditation.org/628/honda-motorcycle-obd-k-line-interface-gear-indicator) (2017) | blog | Arduino Pro Mini | CBR500R | Chỉ báo số | B | Mã trích dẫn nhưng không rõ kết quả; dùng `FE 00 FF 00` (checksum tính khi chạy) | bài blog |
| H12 | [f1n41/ESP32-Motorcycle-Dash](https://github.com/f1n41/ESP32-Motorcycle-Dash) (2025-01) | f1n41 | C++ PlatformIO / ESP32 + ILI9341 + L9637D | "Honda hiện đại" (HDS) | ECT, RPM, ắc quy, TPS, IAT, neutral, side-stand, tốc độ | B | Ghi rõ "Alpha"; mã `ecu.cpp` giống sophienyaa (cùng wake `FE 04 72 8C`) | `src/ecu.cpp` |
| H13 | [moomdate/redline-gauge](https://github.com/moomdate/redline-gauge) | moomdate | C++ / ESP32 CYD | Wave 100i/110i/125i | RPM, TPS, ECT, ắc quy, IAT, O2 ước AFR | B | Tác giả: "chưa chạy với xe thật" | `config.h` |
| H14 | [blaisejarrett/Honda-Gen-PGM-FI-Interface](https://github.com/blaisejarrett/Honda-Gen-PGM-FI-Interface) (2022) | blaisejarrett | C++ PlatformIO / ESP32 | **Máy phát Honda EU7000is** (không phải xe máy) | Điện áp, RPM, nhiệt, thời gian phun, TPS, O2… | A (cho máy phát) | Khác tín hiệu: `Serial1.begin(...,true)` (đảo cực), mức 5V | `src/pgmfi_dlc.cpp` |
| H15 | kerpz/ArduinoHondaOBD, ArduinoHondaUNI; softr8/p30obd; mr-sneezy fork | kerpz & các nhánh | Arduino / ESP32 | **Ô tô Honda trước 2002** (B16, P30), DLC 3 chân, **9600 baud** | Bảng 16 byte địa chỉ `0x00,0x10,0x20…` | B (ngoài phạm vi) | **Giao thức khác xe máy hiện đại** (checksum `FF-(sum-1)`); đừng trộn | `hobd_uni.ino`, `app.cpp` |

## B. Yamaha

| # | Dự án / nguồn | Tác giả | MCU | Xe | Giao thức | Dữ liệu | Mức | Hạn chế |
|---|---|---|---|---|---|---|---|---|
| Y1 | [terrafirma2021/Yamaha-DataLogger](https://github.com/terrafirma2021/Yamaha-DataLogger) (32★) | terrafirma2021 | ESP32-S3 + L9637D | XT660X 2005, Tmax 500 2006 (người dùng khác báo), mọi YDS-K-line có đồng hồ | Luồng 5 byte `01:RPM:VSS:ERR:TEMP:CKS`; lệnh đồng hồ gửi `FE` rồi `01` | RPM, tốc độ, lỗi, nhiệt độ nước, số (suy từ bánh/RPM) | A | **Thụ động/đệm giữa đồng hồ và ECU**; phải bắt kịp chuỗi immobilizer 54 byte `0x3E…`; không phải YDT chủ động; không clone được |
| Y2 | terrafirma2021/Yamaha-K-line-Tool, Yamaha-ECU-DASH-Emulator, `YDS_Emulator.ino` | cùng tác giả | ESP32-S3 / Arduino Mega | như trên | UART ~16040 baud (mã) vs 15625 bit/s (tài liệu immobilizer) | nhật ký + bộ giả lập | A (cho mô phỏng) | **Mâu thuẫn baud**; phần phân tích khóa immobilizer **không dùng** (ngoài phạm vi) |
| Y3 | [JackHat1/MT07_CAN_Project](https://github.com/JackHat1/MT07_CAN_Project) | Andreas Panagiotakis | ESP32 + MCP2515 | MT-07 2014 | CAN 500 kbps, thụ động | RPM, TPS, tốc độ, nhiệt, số | B | Đã đọc mã (vòng 2): ID `0x20A/0x216/0x236/0x23E`, nhưng mã không nhất quán (byte 2 dùng cho cả RPM và tốc độ); MIT |
| Y4 | Medium: "How I Hacked My Motorcycle…" (02/2026) | Ilian | Raspberry Pi | MT-07 2018–2020 | CAN 500 kbit/s, đoán ID bằng cách quay máy | RPM, tốc độ, số, ECT, IAT, xăng, odo, đèn | C | Không thấy repo |
| Y5 | AiM user guide MT-07/MT-09/R1/R7 | AiM | – | MT-07 2014–2020 (cổng Sumitomo 4 chân: CAN-H/CAN-L/+VB/GND), 2021+ (OBD đỏ Euro5) | CAN | Kênh: RPM, Gear, Speed, CoolantTemp, IAT, TPS, Error, MIL | C | Tài liệu hãng thứ ba, không công bố ID |
| Y6 | Arduino Forum "Bike interface OBD" trang 14 (11/2021) | TriB | – | YZF-R125 2008 | **KWP2000**: `FE FE FE 00` + `C1 33 F0 81 65` (StartCommunication) lặp | – | C | Mô tả từ máy chẩn đoán thương mại qua adapter |
| Y7 | [kaele.com diag_state.pdf](http://kaele.com/~kashima/car/smax/diag_state.pdf) | kashima | – | "Yamaha 5th FI ECU" (S-MAX) | **15,384 bps 8N1**, byte lệnh `CE`,`CA`,`FD`,`CC`,`CB` mỗi 15 ms, trả khung 5 byte | khung gồm 1 gói TAG + 7 gói DATA | C | Chỉ sơ đồ trạng thái |
| Y8 | Yamaha Motor Technical Review No.48 (2012) | Yamaha | – | YDT | Bộ chuyển YDT hỗ trợ **ISO 15765/11898 CAN, ISO 14230 K-line**, và giao tiếp FI Diagnostic Tool cũ | – | C (nguồn chính) | Không có khung lệnh |
| Y9 | [autotroniccommunity ECM Yamaha](https://autotroniccommunity.github.io/pinoutECMYamaha) | Autotronic | – | Exciter/MX King, NVX/Aerox/NMAX, Mio, Grande, Sirius… | Sơ đồ chân ECU: `12V B+`, `GND`, `KLINE`, `CAN-H`, `CAN-L`, `IMMO` | – | C | Tham chiếu chân, không phải giao thức |
| Y10 | [jhurff/yamaha-ecu-tool](https://github.com/jhurff/yamaha-ecu-tool) (2026-03) | Jimmy Hurff | Python / STN1110 / ESP32 | **Động cơ thuyền outboard** F150/F250 | "KWP2000 + YDS Local ID" ghi chú "guessed/inferred" | – | **D (loại)** | Không phải xe máy; Local ID tự đoán |
| Y11 | [josapratama/SmartFI-Diag-Universal](https://github.com/josapratama/SmartFI-Diag-Universal) | Josa | ESP32/S3 | Honda + Yamaha + Kawasaki/Suzuki | Yamaha: 9600 baud, slow-init 0x7A, khung `72 05 00 73 16` | – | **D (loại)** | Mượn khung Honda đặt tên Yamaha; Honda dùng fast-init 25/25 ms trái bằng chứng A |
| Y12 | [aster94/Keyword-Protocol-2000](https://github.com/aster94/Keyword-Protocol-2000) | aster94 | Arduino | Suzuki GSX-R600 2011, Versys 650 2012 | KWP2000 | PID Suzuki/Kawasaki | B (với Suzuki/Kawasaki) / D (với Honda-Yamaha) | README: "chưa thử Yamaha, Honda" |

## C. Công cụ thương mại (chỉ để biết tồn tại giao thức)
MotoScan (DTDAuto VN), BikeStudio HDiag Pro / YDiag Pro, AutoShop SmartFi/Motodiag: liệt kê "CAN BUS (OBD-II) **và** K-LINE" cho Honda PCX 150/160 (2021–2024), Air Blade (2022–2024), Lead, SH, Vision; Yamaha NMAX (2021–2022), NVX/Aerox (2021–2023), Grande (2020–2024). Mức C. Không nêu xe nào dùng cái nào.

## D. Ghi flash/remap (ngoài phạm vi, chỉ tham chiếu đọc)
- [Adeen117/HondaECU](https://github.com/Adeen117/HondaECU) (fork RyanHope/HondaECU, GPLv3): nguồn của lệnh DTC `0x73/0x74` và xóa `0x60`; chứa chức năng ghi flash (`0x7E`) – **không đưa vào thiết kế**.
- AlexDev-TH/TunerPro-HondaECU, Sirawit45/josave-tuner: đọc/ghi ROM, EEPROM – không đưa vào.
- Phân tích khóa immobilizer Yamaha trong `terrafirma2021/Yamaha-K-line-Tool` – không phân tích, không tái tạo.

## E. Vòng 2 – dự án bổ sung
| # | Dự án | Hãng | Nền tảng | Mức | Ghi chú |
|---|---|---|---|---|---|
| H16 | hngvu245/honda-k-line | Honda | ESP32 | B | bảng 0x11; kim phun ÷256; không LICENSE |
| H17 | atoid/DashBle, Dash, ECUemu | Honda | ESP32 | A (MIT) | bảng + D1; mạch cách ly quang |
| H18 | sophienyaa/Honda-Motorcycle-Dash | Honda | ESP32 | B (GPL-3.0) | đồng hồ hiển thị |
| H19 | abyryn/AMQC-WRT-Diagnosis, remap-ecu-honda | Honda | – | **D** | loại |
| H20 | Luận văn PNB Bali, STIES paper | Honda | ESP32 + Android | C | ghi nhận ý tưởng, không dùng làm bằng chứng giao thức |
| H21 | Arduino Forum CB650F; MCU Innovations (thương mại) | Honda | – | C | PCX 2015 đọc được theo MCU Innovations; mâu thuẫn báo cáo wake không đáp |
| H22 | gbuzogany.com/hack | Honda | – | A | phân tích |
| H23 | AutotronicCommunity/Honda_Keihin_KLine_Protocol | Honda | – | A (README) | ví dụ README không qua checksum |
| H24 | Svobrien/HondaECU-1, roccofz1/HondaECU, ekomook/HondaECU | Honda | Python | A (tham chiếu) | fork; phần flash loại |
| Y13 | terrafirma2021/Yamaha-K-line-sniffer, Yamaha-ECU-DASH-Emulator | Yamaha | – | A (README) | repo 403/404, chưa đọc mã |
| Y14 | iwasz.pl "Motorcycle black box" | Yamaha XJ6SA | Arduino Mega | C/B | K-line 16 064 baud |
| Y15 | AiM R3 2015–17, R1/R6 PDF | Yamaha | – | C | K-line qua giắc YDT |
| Y16 | pvtech-ecu-research.com | Yamaha | – | C | bài về K-line Yamaha |
| Y17 | Arduino Forum "Bike interface OBD" (panmich) | – | Arduino | C | trao đổi chung |
| Y18 | Arduino Forum zip bắt tín hiệu "ARD upload" | Yamaha | logic analyzer | **A✓** | khung `01 b1 b2 b3 b4 cks`, cks = Σ b1..b4, 16 040 baud |
