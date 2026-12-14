# 06 – Hợp đồng transport và checklist bring-up M2 (`KLineTransport`)

Mục đích: chốt hợp đồng `ITransport` mà `KLineTransport` (driver K-line thật) phải tuân theo, và checklist nghiệm thu nó. Bộ dò, phiên Honda,
chính sách chỉ-đọc, luồng ECU, nhật ký thô, trang **Kết nối ECU** đã có và đã được kiểm thử trên PC.

> Trạng thái (M2): **`KLineTransport` đã được viết và biên dịch cho ESP32-S3** (`src/transport/kline_transport.*`), có `SwitchTransport` để chọn
> nguồn ECU ngay trên màn hình (trang *Kết nối ECU → Tổng quan → Nguồn ECU*: *Mô phỏng* / *K-line thật*), và có **bài tự kiểm bàn**
> (`kline_bench.h`, lệnh Serial). **Chưa chạy trên board, chưa nối xe/ECU thật.** Các chỗ đánh dấu `[CẦN KIỂM T…]` trong mã là giả định phải
> được xác nhận ở checklist bên dưới. Các con số thời gian là **giả thuyết lấy từ tài liệu tham khảo** (xem `05_dac_ta_giao_thuc_honda_kline.md`),
> chưa đo trên xe Vision K2C.

## 1. Hợp đồng từng hàm của `ITransport` (`src/transport/itransport.h`)

| Hàm | Yêu cầu | Ghi chú hiện thực trên ESP32-S3 |
|---|---|---|
| `nowMs()` | Đơn điệu, ms từ lúc bật nguồn | `millis()` (hoặc `esp_timer_get_time()/1000`). Phải **không** nhảy lùi |
| `delayMs(ms)` | Chờ **thật** `ms` ms và **nhường CPU** | `vTaskDelay` (luồng ECU có `vTaskDelay` đủ để watchdog không kích). Sai số ±1 tick chấp nhận được |
| `lineLevel()` | 1 = K cao (rảnh), 0 = K thấp (kẹt?), −1 = không đo được | Đọc điện áp chân RX (IO21, sau L9637D). Chỉ gọi khi không phát. **Phải kiểm bằng đồng hồ** (xem §4, T4) |
| `idleHigh(ms)` | Giữ TX ở mức CAO (K nhả) ít nhất `ms` ms | Bộ dò gọi với ≥ 300 ms trước mỗi xung. Không được phát gì trong thời gian này |
| `wakePulse(lo, hi)` | K thấp `lo` ms rồi cao `hi` ms, **chính xác**; xong thì UART trở lại tốc độ đã `configure` | Gỡ chân TX khỏi UART (hoặc bit-bang bằng GPIO), đo thời gian bằng `esp_timer_get_time()` (µs), không dùng `delay()` thô. Sau xung: gắn lại UART, **xả RX** (byte rác/break do chính xung gây ra) |
| `configure(baud)` | Đặt UART 8N1; trả `false` nếu lỗi | UART1: TX=IO17, RX=IO21 (`board_pins.h`), `baud = KLINE_BAUD (10400)`, bộ đệm RX ≥ 256 B |
| `write(d, n)` | Phát `n` byte; trả số byte đã đưa vào FIFO (0 nếu lỗi) | Với L9637D, **mỗi byte phát đi sẽ quay về RX** (echo) – `HondaSession` đã đọc/đối chiếu echo, transport **không** lọc echo |
| `readByte(timeoutMs)` | Trả 0..255 hoặc −1 nếu hết giờ; `timeoutMs = 0` = không chờ | `uart_read_bytes(..., 1, ticks)`; **không** busy-wait |
| `flushRx()` | Xóa mọi byte đang chờ (FIFO + ring) | `uart_flush_input` |

Quyền sở hữu: **UART1 và IO17/IO21 chỉ thuộc `KLineTransport`**, và `KLineTransport` chỉ được gọi từ **luồng ECU** (`ecuTask`). UI không bao giờ
gọi transport. Không dùng `Serial1` cho việc khác. USB CDC (Serial) không liên quan.

Những gì transport **không** làm: kiểm tra lệnh cấm (đã có `SafetyTransport` đứng trên), ghi log (đã có `LoggingTransport` đứng giữa), nối lại (`EcuManager`).
Chuỗi tầng thực tế: `KLineTransport → LoggingTransport → SafetyTransport → HondaSession/Prober`.

## 2. Hằng số thời gian (`config/build_flags.h`, `profiles/profile_db.cpp`)

| Hằng | Giá trị | Nguồn / độ tin cậy |
|---|---|---|
| Baud | 10400 8N1 | tư liệu Honda K-line (nhiều nguồn); log Air Blade 2023 khớp |
| Idle trước xung | ≥ 300 ms | tư liệu tham khảo; prober **không bao giờ** phát nếu chưa đủ |
| Xung thấp / cao | 70 ms / 120 ms (+ vài bộ timing dự phòng trong `kWakeTimings`) | tư liệu tham khảo; **chưa đo trên Vision K2C** |
| Nghỉ giữa hai xung | ≥ 1000 ms (`PROBE_MIN_GAP_MS`) | chọn bảo thủ; sim độc lập kiểm tra |
| Số xung tối đa / lượt dò | 18 (2 lượt × 3 biến thể × 3 timing) | `EcuManager::connect` |
| Khoảng cách giữa hai lệnh đọc bảng | ≥ 15 ms (đọc) / ≥ 100 ms (quét) | sim độc lập kiểm tra |

Sai số cho phép của `wakePulse`: **≤ 1 ms** trên mỗi pha (mục tiêu hiện thực; dung sai thật của ECU Vision chưa biết nên đừng nới mà phải đo).

## 3. Vì sao phần còn lại không phải sửa lại khi vào M2

| Thành phần | Đã có | Bằng chứng (chạy trên PC) |
|---|---|---|
| Bộ dò 5 pha, hủy, tiến độ | `discovery/prober.*`, `EcuManager::connect/requestCancel` | bộ giả lập ECU độc lập (Python) + `unit_tests` |
| An toàn chỉ-đọc | `SafetyTransport` (danh sách trắng; 0x60 khóa) | trọng tài giả lập: không có khung cấm trên dây |
| Luồng ECU + mailbox lệnh + xuất bản dữ liệu | `services/ecu_service.*` (C++ thuần) | `unit_tests::t_service` (kết nối, hủy, ngắt, DTC, phân tích byte, log) |
| Nhật ký thô + phát lại | `transport/frame_log.*`, `tools/ecu_sim/replay_log.py` | nhóm `link` của `run_tests.py`: log khớp dây từng byte; phát lại cho cùng kết luận |
| Trang Kết nối ECU (5 tab), nhãn "ứng viên", chip DEMO cho nguồn mô phỏng | `ui/ui.h`, `ui/link_page_body.h` | `tools/ui_preview` (ảnh + kiểm tra tự động luồng chạm) |
| Biên dịch ESP32-S3 (Arduino) | `MotoECU.ino` + `FreeRTOS` bọc `EcuService` | `arduino-cli compile` |

Chưa chạy trên board: luồng FreeRTOS (`ecuTask`), ghi LittleFS, hiển thị trên TFT thật. Các phần này chỉ được **biên dịch**, chưa được **chạy** trên phần cứng.

## 4. Checklist nghiệm thu `KLineTransport` (làm theo thứ tự; dừng ở bước đầu tiên không đạt)

**A. Trên bàn, không cắm xe** (cấp 12 V bench vào J1.5/J1.4 chỉ khi cần cho L9637D VS; để hở J1.6, 8, 9, 10, 11, 12 – xem `03_…`)

*Tự kiểm bằng firmware (`FEATURE_KLINE_BENCH = 1`):* mở Serial Monitor 115200, gõ `b` (firmware in cảnh báo), rồi gõ `y` trong 15 giây. Bài chạy
ngay trên dây K *sau* L9637D: dùng ngắt cạnh trên chân RX (IO21) làm "máy đo" µs, chỉ phát byte trung tính (`55 AA 01 02 03`) và xung 70/120 ms,
không phát khung Honda. Từ chối chạy nếu đang có phiên ECU thật. Kết quả in `[ĐẠT]/[TRƯỢT]` cho: B1 mức nghỉ cao · B2 xung đánh thức (thấy cạnh, thấp 70 ±1,5 ms,
cả xung 190 ±2,5 ms, không bị từ chối) · B3 baud 10400 ±2 % · B4 echo 5 byte đúng thứ tự · B5 không rác sau xung.
Bài này **thay một phần** T1–T3 bằng phép đo tự động nhưng **không thay** logic analyzer (độ phân giải ngắt/ISR ≈ vài µs; không thấy dạng sóng, nhiễu, độ dốc), và **không** kiểm T4 (chập K–GND).
Bài tự kiểm **chưa từng chạy** trên board thật.

| # | Việc | Đạt khi |
|---|---|---|
| T1 | `wakePulse(70,120)` đo bằng logic analyzer/oscilloscope trên K | thấp 70 ms ±1, cao 120 ms ±1, lặp 20 lần |
| T2 | Phát `0x55` ở 10400 baud, đo bề rộng bit | 96 µs ±2 % |
| T3 | Echo: phát `72 05 00 F0 99` khi K chỉ có R34 kéo lên | `readByte` nhận lại đúng 5 byte đó (echo), không thêm byte |
| T4 | `lineLevel()` khi nhả K / khi chập K–GND bằng dây (L9637D giới hạn ≈ 60 mA) | 1 khi nhả, 0 khi chập; trả về bình thường sau khi bỏ dây |
| T5 | Chạy `Prober` với K để hở không ECU | kết thúc `PR_NO_RESPONSE` sau tối đa 18 xung, mỗi xung cách ≥ 1 s, UI hiện "Không dò được ECU" |
| T6 | Nối K với "ECU bàn" (tùy chọn): mạch/ESP32 thứ hai chạy lại kịch bản AB2023 trong `tools/ecu_sim` | kết nối, `ab2023_t17`, số liệu đúng ground-truth. *(Cầu nối Python sim → cổng nối tiếp chưa làm; làm nếu muốn kiểm tra vòng kín trước khi ra xe.)* |

**B. Có xe** (chỉ khi A đạt hết; vẫn chỉ-đọc)

| # | Việc | Đạt khi |
|---|---|---|
| X1 | Cắm K + GND + 12 V; **không** nối các chân ECU khác | Preflight báo đường K rảnh (không `STUCK_LOW`, không `BUS_BUSY`) |
| X2 | Bật, bấm **Kết nối** | Đo lại độ rộng xung trên xe bằng logic analyzer ít nhất một lần |
| X3 | Nếu dò thành công | Lưu log (trang *Phân tích → Lưu log* hoặc *Xuất Serial*) và mang về PC: `python3 tools/ecu_sim/replay_log.py log.txt` phải cho **cùng** ECM ID/bố cục |
| X4 | Đối chiếu số liệu | So RPM/ECT/điện áp với đồng hồ xe hoặc công cụ chẩn đoán khác **trước khi** nâng bất kỳ trường nào từ `CONF_CANDIDATE` lên `CONFIRMED` |
| X5 | Nếu bố cục `NONE`/`AMBIGUOUS` | Dùng *Phân tích* (vặn ga 20–30 s) và log để xác định byte; **không** đoán bằng cách nới ngưỡng `ScorerTuning` |

Khi không đạt: ghi lại log + ảnh logic analyzer; không "sửa cho qua" bằng cách tăng số lần thử hoặc bỏ giới hạn nghỉ.

## 5. Nhật ký thô: cách lấy log ra

* **Lưu log**: ghi `/rawlog.txt` trong LittleFS (giữ thêm `/rawlog_prev.txt`); dung lượng log tối đa 48 KB (vòng; bản ghi cũ bị đè, số bản ghi bị đè được ghi nhận).
* **Xuất Serial**: in giữa hai dòng `----- BEGIN MOTOECU RAWLOG -----` / `----- END MOTOECU RAWLOG -----` ở 115200 baud qua USB-C; copy vào `log.txt` (bỏ hai dòng đánh dấu).
* Dòng đầu `# source=sim` hoặc `# source=kline` cho biết log từ ECU mô phỏng hay từ dây thật. **Log từ `sim` không dùng làm bằng chứng về xe.**
* Thẻ SD **chưa dùng** để ghi log: SD dùng chung SPI2 với TFT/cảm ứng (CS=IO9), ghi dài làm khựng màn hình; làm sau, khi đã có xe để đo ảnh hưởng.

## 6. Giới hạn đã biết (không giấu)

* Bố cục K2C (`k2c_t17`, `k2c_t11`) là **giả thuyết** theo báo cáo, chưa đối chiếu xe thật. "CONFIDENT" của bộ chấm điểm chỉ nghĩa là *hợp lý về vật lý*, không phải *đã xác minh*: UI luôn gắn nhãn **ứng viên** (chấm vàng, chip "ECU · ứng viên") cho mọi giá trị chưa `CONFIRMED`.
* Bố cục đã đối chiếu log thật chỉ có **Air Blade 2023** (một log). Các dòng khác = ứng viên.
* Nguồn dữ liệu khi tắt DEMO mặc định vẫn là **ECU mô phỏng trong chip** (UI hiện chip "DEMO" và dòng "ECU MÔ PHỎNG – không phải xe thật"). Chỉ khi chọn *Nguồn ECU → K-line thật* mới dùng `KLineTransport`; lựa chọn này lưu trong cấu hình (`realKline`) và là thứ duy nhất làm firmware phát xung lên dây K.
* `lineLevel()` đọc mức chân RX bằng `gpio_get_level` khi chân đang gắn UART: cần xác nhận ở T4 (giả định, chưa kiểm).
* Đảo cực TX bằng `uart_set_line_inverse` để giữ K thấp: cần xác nhận bằng bài bench B2 + logic analyzer (T1).
* Không có lệnh ghi/xóa nào được phép (`FEATURE_ECU_WRITE = 0`); xóa DTC (0x60) bị khóa và có test chứng minh.
