# SEARCH_LOG

Công cụ: web_search/web_fetch (Parallel), `gh api search/repositories`, `git clone --depth 1` các repo công khai vào thư mục tạm (không nằm trong repo này), script kiểm chứng log.

## Các vòng đã làm

| Vòng | Nội dung | Từ khóa / nguồn chính | Kết quả |
|---|---|---|---|
| 1 | Repo GitHub trực tiếp | "Honda motorcycle ECU K-line github", "Honda PGM-FI diagnostic protocol arduino", "honda ecu reader esp32", "Yamaha motorcycle ECU K-line github", "Yamaha FI diagnostic tool arduino esp32"; `gh search`: `honda ecu k-line motorcycle`, `yamaha ecu k-line esp32`, `pgm-fi esp32 honda`, `motorcycle kwp2000 esp32`, `honda hds k-line arduino`, `yamaha ydt protocol` | 20+ repo Honda, 8 repo Yamaha/đa hãng; xem PROJECT_CATALOG |
| 2 | Theo giao thức | "KWP2000", "K-line 10400", "ISO 9141 L9637D", MC33660/MC33290 datasheet | Datasheet L9637D, MC33660, MC33290; thư viện aster94 KWP2000 |
| 3 | Theo hãng | Honda DLC/HDS/PGM-FI; Yamaha YDT/YDS/YEC/CAN | Gonzo CTX-OBD; HondaECU; AiM Yamaha docs; Yamaha Technical Review 48 |
| 4 | Theo dòng xe | Air Blade, Vario, Click, PCX, Wave 110i/125i, CBR, CRF, CTX; NMAX, Aerox, Exciter, MT-07, R15, Grande | ab125, thunder-gauge, facepot404; Yamaha SEA chỉ thấy công cụ thương mại |
| 5 | Diễn đàn | Arduino Forum "Bike interface OBD" (trang 7, 12, 14, 18), 1000rr.net "K-Line ECU logging", Facebook XT660 (chỉ thấy link), gurumeditation.org CBR500R, Medium MT-07 | Có log và đoạn mã thật |
| 6 | Phân tích ngược giao thức | kaele.com (Yamaha 5th-gen FI diag), terrafirma2021 "reverse engineering study" | Sơ đồ trạng thái 15,384 bps; 5 byte stream |
| 7 | Truy link trong bài | Từ Arduino Forum → terrafirma2021, mige69/ESP32_ELM327; từ thunder-gauge → 3 repo nguồn; từ ab125 → HondaECU | Đã theo |
| 8 | Issues/Forks | Commit/`git log` của jhurff và SmartFI; vòng 2 đã đọc Issues ab125, sophienyaa, thunder-gauge, SmartGauge, andreibaw | Xong (terrafirma: 404) |
| 9 | Ngôn ngữ khác | Nhật (Yamaha YDT, Technical Review 48), Thái (thunder-gauge, SmartGauge README.th, josave, AlexDev), Indonesia (henduino DLC Honda, autotroniccommunity, BikeStudio, luận văn PNB Bali), Việt (ab125, DTDAuto, AutoShop VN) | Không thấy diễn đàn DIY tiếng Nhật; Thái/Indo/Việt chủ yếu là công cụ remap thương mại |
| 10 | Đối chiếu | Kiểm checksum 7 lệnh, 9 khung bảng, 438 dòng decode của log AB125 bằng script | 0 lỗi; xem DATA_DECODING |

| 11 | Datasheet TH8056 | melexis.com | **Tìm thấy**: SWCAN (GMW3089), không phải K-line → loại |
| 12 | terrafirma2021 | git clone, codeload zip, api.github.com, blob/raw | Đều 403/404; issues 404. Bù bằng zip trên Arduino Forum (mở được, A✓) |
| 13 | Diễn đàn | 1000rr.net, Arduino Forum (4 thread), Hackaday, MHH | Có nội dung dùng được; Reddit/EEVblog/Electro-Tech/ECU Connections: không có nội dung liên quan |
| 14 | Honda đời mới | PCX160, ADV160, Vario160, Air Blade 160, Winner X | Chỉ tuyên bố thương mại; không có nguồn mở |
| 15 | Thêm dự án đọc/giải mã | hngvu245, atoid x3, sophienyaa Dash, JackHat1 (đọc mã), Autotronic, abyryn, iwasz, PVTech, AiM, luận văn PNB/STIES, Gonzo `Honda-data-tables.pdf` (một phần) | Xem PROJECT_CATALOG, REPOSITORY_ANALYSIS |
| 16 | Kiểm script | Khung CRF250L, log ab125, README Autotronic/andreibaw, zip Yamaha | CRF250L và Yamaha đúng; README Autotronic/andreibaw không qua checksum |

Ghi chú công cụ vòng 2: Parallel Search bị giới hạn tốc độ → chuyển sang WebSearch.

## Vòng chưa hoàn thành (thành thật)
- Mã `yamaha/`, `ECU Log.txt`, `Yamaha Protocol Analysis.zip` trong **repo** terrafirma2021 chưa mở (GitHub 403/404). Bản zip trên Arduino Forum đã mở (A✓).
- Reddit, EEVblog, Electro-Tech-Online, ECU Connections: chưa có nội dung liên quan.
- PCX160/ADV160/Vario160/Air Blade 160/Winner X: chưa có nguồn mở.
- Yamaha SEA: chưa có giao thức mở; hệ số luồng 5 byte chưa công bố.
- "PGMFI HONDA.pdf" (pgmfi.org đã sập) vẫn không truy cập được; `Honda-data-tables.pdf` của Gonzo chỉ lấy được văn bản một phần.
- Honda DLC pinout từng đời xe: nguồn mâu thuẫn; đo bằng đồng hồ trên xe.

## Hướng tiếp theo
1. Chụp log trên chính xe của bạn (Honda + Yamaha) bằng L9637D + ESP32 ở chế độ nghe.
2. Nếu bạn chạy được `git clone` terrafirma2021 ở máy mình, gửi `ECU Log.txt` để tôi phân tích hệ số.
3. Tìm thêm Wayback của pgmfi.org.
