# SOURCES

Mức: A✓ tôi tự kiểm · A · B · C · D (xem [README](README.md)). Chỉ liệt kê URL lấy từ kết quả công cụ (vòng 2 đã bổ sung URL thật). Mục nào không có URL thì ghi rõ – tôi **không bịa URL**.

## Repo GitHub (đã clone, đọc mã)
| Nguồn | URL | Mức |
|---|---|---|
| ab125-kline | https://github.com/quangvd917/ab125-kline | A✓ |
| SmartGauge_for_Honda | https://github.com/oJudgeStore/SmartGauge_for_Honda | B |
| Honda_K-Line_KWP2000 | https://github.com/andreibaw/Honda_K-Line_KWP2000 | A |
| Honda-Motorcycle-ECU-Tools | https://github.com/sophienyaa/Honda-Motorcycle-ECU-Tools | A |
| Honda-ECU-Logger | https://github.com/facepot404/Honda-ECU-Logger | A |
| honda-ecu-minidash | https://github.com/seife/honda-ecu-minidash | A |
| HondaECU | https://github.com/Adeen117/HondaECU | A (phần flash loại) |
| Honda-Gen-PGM-FI-Interface | https://github.com/blaisejarrett/Honda-Gen-PGM-FI-Interface | B |
| ESP32-Motorcycle-Dash | https://github.com/f1n41/ESP32-Motorcycle-Dash | B |
| ArduinoHondaOBD / ArduinoHondaUNI | https://github.com/kerpz/ArduinoHondaOBD · https://github.com/kerpz/ArduinoHondaUNI | B (ô tô) |
| Keyword-Protocol-2000 | https://github.com/aster94/Keyword-Protocol-2000 | B/D |
| yamaha-ecu-tool | https://github.com/jhurff/yamaha-ecu-tool | D |
| SmartFI-Diag-Universal | https://github.com/josapratama/SmartFI-Diag-Universal | D |
| MotoLink | https://github.com/fpoussin/MotoLink | ngoài phạm vi |
| TunerPro-HondaECU | https://github.com/AlexDev-TH/TunerPro-HondaECU | ngoài phạm vi |
| josave-tuner | https://github.com/Sirawit45/josave-tuner | ngoài phạm vi |

## Chỉ đọc README qua web (không clone được)
- terrafirma2021 – https://github.com/terrafirma2021/Yamaha-DataLogger · Yamaha-K-line-Tool · Yamaha-K-line-sniffer · Yamaha-ECU-DASH-Emulator (clone/zip/API đều 403, blob/raw 404; đọc qua README và qua zip bắt tín hiệu trên Arduino Forum).

## Nguồn web khác (URL thật khi có; mục còn lại chỉ có tên)
| Nguồn | Nội dung | Mức |
|---|---|---|
| Arduino Forum (thread YZF-R125, `C1 33 F0 81 65`; thread CBR500R/Gurumeditation) | wake/KWP | C |
| gonzos.net | Gonzo: lệnh `72 07 72…`, đọc bộ nhớ | A |
| 1000rr.net | quét bảng CBR1000RR | A |
| kaele.com – http://kaele.com/~kashima/car/smax/diag_state.pdf (PDF "5th FI ECU") | Yamaha 15 384 bps, khung CE/CA/FD/CC/CB | C |
| Yamaha Technical Review no. 48 (PDF) | YDT: CAN/K-line/FI diag tool | C |
| AiM (PDF Yamaha MT/R1) | kênh CAN | C |
| Medium (MT-07 CAN), Ilian (Pi) | CAN 500 kbps | B/C |
| henduino.github.io | vị trí DLC Honda (Indonesia) | C |
| autotroniccommunity | pinout ECU Yamaha SEA, K25-901 | C/A |
| netcult.ch – HUD ECU Hacker (Honda manual) | xe CAN, ECU không nhất quán | C |
| Thunder Gauge (Wave 110i 2012) | bảng 17, 20, D1 | A |
| DTDAuto / BikeStudio / AutoShop VN / MotoScan | công cụ thương mại: danh sách xe | C |
| Luận văn PNB Bali (2026) | ESP32 + Android chẩn đoán xe máy | C |

## Datasheet
| Linh kiện | Tài liệu | Mức |
|---|---|---|
| L9637D | ST, Doc ID 1765 Rev 8 | A✓ (đã đọc) |
| MC33660 | NXP (End of Life) | B |
| MC33290 | NXP (lưu trữ) | B |
| TH8056 | Melexis – là bộ thu phát CAN dây đơn (SWCAN), **không phải K-line** → loại | A |
| SN65HVD230 | TI | theo đánh giá sơ đồ Rev 1.0 của dự án |

## Mâu thuẫn đã ghi
TPS % (thô / ×0.5 / ÷16 / ÷1,56) · ECT (d9 vs d5 – phần lớn do hai họ ECU khác bố cục) · wake `FE 04 FF FF` vs `FE 04 72 8C` (cả hai A-level) · baud Yamaha 15 384 / 15 625 / 16 040 / 16 064 · kim phun ÷256 vs ÷200 · pinout DLC (4 nguồn). Chi tiết tại [DATA_DECODING](DATA_DECODING.md), [PROTOCOL_ANALYSIS](PROTOCOL_ANALYSIS.md), [HONDA_RESEARCH](HONDA_RESEARCH.md), [YAMAHA_RESEARCH](YAMAHA_RESEARCH.md).

## Vòng 2 – URL đã xác minh (từ kết quả công cụ)
**Honda**
- https://gonzos.net/projects/ctx-obd
- https://gonzos.net/projects/wp-content/uploads/2015/09/Honda-data-tables.pdf
- https://www.1000rr.net/threads/k-line-ecu-logging.247922
- https://github.com/AutotronicCommunity/Honda_Keihin_KLine_Protocol · https://autotroniccommunity.github.io/pinoutECMYamaha
- https://gbuzogany.com/hack
- https://global.honda/en/technical-review/PDF/020-2/20-2_88e.pdf (Honda R&D 2008, điện áp DLC)
- https://netcult.ch/elmue/HUD%20ECU%20Hacker/Honda%20Manual.pdf
- Repo: hngvu245/honda-k-line · atoid/{DashBle,Dash,ECUemu} · sophienyaa/Honda-Motorcycle-Dash · tn-nonthawat/thunder-gauge · moomdate/redline-gauge · abyryn/{AMQC-WRT-Diagnosis,remap-ecu-honda} · Artid1994/Honda-K-Line-smart-guage-esp32-project-v1 · Svobrien/HondaECU-1 · roccofz1/HondaECU · ekomook/HondaECU
- Thương mại: https://dtdauto.com/news · https://www.sooko.io/web.php/blog/hdiag-pro-remap-ecm-honda (mức C/D)

**Yamaha**
- https://forum.arduino.cc/uploads/short-url/vCEFbrThZgLIZ1N9UHXSsrnSs7i.zip (zip bắt tín hiệu; tôi mở được, A✓)
- https://iwasz.pl/electronics/motorcycle-black-box-part-1-data-acquisition-with-arduino-mega/ (XJ6SA, 16 064 baud)
- https://hackaday.com/2013/06/02/a-black-box-for-a-motorcycle
- https://www.pvtech-ecu-research.com/yamaha-kline-ecu-protocol/
- https://www.yamaha-motor.co.jp/mc/ass/ydt
- AiM: http://www.aim-sportline.com/download/ecu/stock/yamaha/Yamaha_FZ_MT_07_R7_ecu_eng.pdf · https://support.aimshop.com/downloads/stockEcu/bike/yamaha/Yamaha_FZ_MT_09_all_models_ecu_eng_100.pdf · http://www.aim-sportline.com/download/ecu/stock/yamaha/YamahaYZFR1-2004-2014+YZFR6-2004-2016_eng.pdf · http://aim-sportline.com/download/ecu/stock/yamaha/Yamaha_YZF-R3_2015-2017_eng.pdf · https://www.aimsportsystems.com.au/download/ecu/stock/honda/HondaCBR-RR_600_2003-2005+CBR-RR1000_2004-2015_102_eng.pdf
- Repo: JackHat1/MT07_CAN_Project

**Diễn đàn Arduino**
- https://forum.arduino.cc/t/initialisation-et-dialogue-avec-un-ecu-moto-honda-nano/875218
- https://forum.arduino.cc/t/reading-data-from-honda-ecu-diagnostic-port-2005-motorcycle/498525
- https://forum.arduino.cc/t/bike-interface-obd/229761?page=18
- https://forum.arduino.cc/t/serial-comunication-k-line/1371488

**Datasheet / học thuật**
- https://www.melexis.com/-/media/files/documents/datasheets/th8056-datasheet-melexis.pdf · https://www.melexis.com/en/product/TH8056/TH8056
- https://repository.pnb.ac.id/id/eprint/80926/2/RAMA_36304_2215344002_0009066503_0002057006_part.pdf
- https://journal.stiestekom.ac.id/index.php/TEKNIK/article/download/973/672/3072

**Vẫn chưa có URL / chưa mở**: Yamaha Technical Review no. 48, henduino.github.io, Reddit/EEVblog/Electro-Tech/ECU Connections (không tìm thấy nội dung liên quan hoặc không truy cập được).
