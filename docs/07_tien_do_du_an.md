# 07 – Báo cáo tiến độ dự án và đánh giá phần dò tìm ECU

Ngày lập: 2026-12-14. Phạm vi: firmware ESP32-S3 (Arduino IDE) cho máy đọc/chẩn đoán ECU xe máy, xe trọng tâm Honda Vision K2C.
Nguyên tắc: **chỉ đọc, không ghi/xóa ECU** (`FEATURE_ECU_WRITE = 0`, có test chứng minh lệnh xóa DTC 0x60 bị chặn); không áp dụng OBD-II ô tô cho xe máy;
không khẳng định dòng xe nào được hỗ trợ khi chưa có bằng chứng.

## 1. Trả lời ngắn cho hai câu hỏi

**Dự án hoàn thiện tới đâu?** Phần mềm lõi (dò, giải mã, an toàn, giao diện, luồng ECU, nhật ký) đã xong ở mức *chạy được trên PC và trong chip với ECU giả*;
driver K-line thật đã **viết và biên dịch** nhưng **chưa có dòng nào chạy trên board thật, chưa có byte nào đi qua dây K thật, chưa nối xe**.
Nói cách khác: *phần mềm sẵn sàng để lên bàn thử*, **chưa** phải *sản phẩm đã dùng được trên xe*.

**Phần dò tìm có thực sự hoạt động được chưa?** Hai mức, tách bạch:

| Mức | Trả lời | Bằng chứng |
|---|---|---|
| Thuật toán dò (logic) | **Có**, hoạt động đúng với mọi ECU giả độc lập đã thử | Mô phỏng ECU viết riêng bằng Python (không dùng mã của bộ dò), 375 kiểm tra đạt gồm fuzz 150 ca, hiệu chuẩn 600 ca "ECU lạ" không có ca nào bị kết luận chắc chắn sai; phát lại **1 log thật** (Air Blade 125) → nhận đúng `ab2023_t17` |
| Dò trên xe thật (dây K, ECU Honda thật, Vision K2C) | **Chưa biết** — chưa từng thử | Không có bằng chứng nào, kể cả gián tiếp, cho K2C. Bố cục K2C là giả thuyết từ báo cáo tham khảo |

Không được đọc "375/375 đạt" thành "dò được xe thật": mô phỏng do chính dự án viết ra, nên nó chỉ chứng minh mã làm đúng *theo hiểu biết của dự án*,
không chứng minh hiểu biết đó đúng với ECU thật.

## 2. Bảng hiện trạng từng khối

Thang: **A** = đã kiểm chứng bằng dữ liệu/phần cứng thật · **B** = kiểm chứng bằng mô phỏng/PC độc lập · **C** = đã viết + biên dịch, chưa chạy · **D** = chưa làm.

| Khối | Mức | Ghi chú |
|---|---|---|
| Sơ đồ nguyên lý, bảo vệ 12 V/K-line (docs 01–03) | B (đối chiếu datasheet) | Chưa có PCB chế tạo/đo. Không có mức A |
| Codec khung Honda (checksum, đóng/mở khung), `HondaSession` | B + A một phần | Khung khớp log Air Blade 125 thật; giao thức K2C chưa có log |
| Chính sách an toàn `SafetyTransport` (whitelist, chặn 0x60) | B | Có test và mutation; mọi byte phát ra đều qua đây |
| Bộ dò 5 pha + phân tích byte, 18 lần đánh thức tối đa | B | Xem §3 |
| Giải mã/bố cục tín hiệu | **A cho Air Blade 2023 (1 log)**; K2C = giả thuyết | Mọi giá trị chưa `CONFIRMED` bị gắn nhãn "ứng viên" (chấm vàng) |
| Nhật ký thô + công cụ phát lại | B | Phát lại đưa log thật về PC để đối chiếu — **đây là đường duy nhất biến dữ liệu thật thành bằng chứng** |
| Giao diện 480×320 (+ trang Kết nối ECU 5 tab) | B (ảnh chụp mô phỏng + 21 kiểm tra chạm tự động) | Chưa chạy trên TFT/cảm ứng thật |
| Luồng ECU FreeRTOS, LittleFS, mutex | C | Chỉ biên dịch (810 773 B flash = 61 %, RAM 80 752 B = 24 %) |
| `KLineTransport` (UART1 TX17/RX21, xung đánh thức bằng đảo cực TX) | C | Giả định còn mở: `lineLevel()` đọc chân RX đang gắn UART, đảo cực TX giữ K thấp đủ chính xác 70 ms |
| `SwitchTransport` + chọn nguồn ECU trên UI | B (unit test) + C | Mặc định Mô phỏng; chỉ "K-line thật" mới phát lên dây |
| Bài tự kiểm bàn `kline_bench.h` (B1–B5) | C | Chưa chạy |
| Chạy trên xe thật (X1–X5), đối chiếu số liệu | **D** | Cần bàn thử xong trước |
| CAN/TWAI, ghi log SD, JSON profile trên SD, Yamaha | D | Ngoài phạm vi hiện tại |

## 3. Bằng chứng kiểm thử (số liệu đo được lần chạy gần nhất)

* Unit test C++ (PC): **736 đạt, 0 trượt**; chạy lại với `-fsanitize=address,undefined`: 736 đạt, không lỗi bộ nhớ/hành vi không xác định.
* Bộ giả lập ECU độc lập `tools/ecu_sim/run_tests.py --fuzz 150`: **375/375 đạt**. Trong đó: hiệu chuẩn ECU lạ 0/600 kết luận "chắc chắn" sai; fuzz 150 ca không có "chắc chắn sai", 54/54 ca đáng lẽ kết nối đều kết nối.
* Kiểm tra đột biến (`mutation_check.sh`, lần chạy trước khi thêm `SwitchTransport`): 17 lỗi cài cố ý, **15 bị test bắt**, 2 sống sót đều đã phân tích là *tương đương* (không đổi hành vi quan sát được). Lần chạy này chưa lặp lại sau thay đổi M2.
* Phát lại log thật Air Blade 125 → `ab2023_t17`, CONFIDENT.
* UI: `PREVIEW CHECK OK (0 loi)`, 21 kiểm tra chạm.
* Biên dịch ESP32-S3 (Arduino core 2.0.17): thành công, không cảnh báo.

Giới hạn của các bằng chứng trên (không giấu):
1. Mô phỏng do cùng một tác giả viết → có thể cùng một sai lầm hiểu biết ở cả hai phía (đã giảm bằng cách viết sim độc lập mã + replay log thật, không loại bỏ).
2. Chỉ **một** log thật, một dòng xe (Air Blade 125/2023). Không có log K2C.
3. "CONFIDENT" của bộ chấm điểm = *hợp lý về vật lý* (RPM, nhiệt độ, điện áp trong dải, ràng buộc giữa các byte), **không** = *đã xác minh với đồng hồ xe*.
4. Thời gian (xung 70/120 ms, nghỉ 300 ms, echo…) lấy từ tài liệu tham khảo, chưa đo trên K2C; ECU phản hồi chậm hơn dự kiến sẽ làm dò thất bại (an toàn: chỉ báo "không dò được").

## 4. Những gì CHƯA biết và chỉ xác định được bằng phần cứng/xe thật

1. Vision K2C có đánh thức bằng xung 70/120 ms (biến thể wake A/B/pulse-only) hay cần cách khác? Bộ dò thử cả 3 biến thể × 3 mức thời gian, nhưng nếu K2C dùng giao thức khác (ví dụ khóa vào theo cách khác, hoặc CAN) thì kết quả đúng sẽ là "không dò được".
2. Bảng dữ liệu nào K2C trả (0x11? 0x17?), độ dài, vị trí byte RPM/ECT/TPS/MAP/điện áp: hiện là giả thuyết.
3. `KLineTransport` có tạo đúng xung và đọc đúng echo qua L9637D hay không (bench B1–B5 + logic analyzer).
4. Khả năng chịu nhiễu/điện áp trên xe (xem docs/03 về bảo vệ 12 V; chưa đo trên PCB).

## 5. Lộ trình để đi từ "phần mềm sẵn sàng" đến "dò được xe thật" (theo thứ tự, dừng ở bước đầu tiên không đạt)

1. **Bàn, ESP32-S3 + L9637D, chưa nối xe**: nạp firmware, mở Serial 115200, gõ `b` → `y` (bench B1–B5). Rồi logic analyzer cho T1–T4, T5 (K để hở: phải kết thúc "không dò được ECU" sau ≤ 18 xung, mỗi xung cách ≥ 1 s).
2. **Xe thật, chỉ đọc**: X1–X5 (docs/06 §4B). Chọn *Nguồn ECU → K-line thật*; nếu dò được, *Lưu log* / *Xuất Serial*, mang về PC: `python3 tools/ecu_sim/replay_log.py log.txt` phải cho cùng ECM ID/bố cục. Log thật đầu tiên từ K2C là bằng chứng quan trọng nhất của toàn dự án.
3. Đối chiếu RPM/ECT/điện áp với đồng hồ xe rồi mới nâng từng trường từ `ứng viên` lên `CONFIRMED`.
4. Nếu bố cục `NONE`/`AMBIGUOUS`: trang *Phân tích* (nổ máy, vặn ga 20–30 s) + log để xác định byte; không nới ngưỡng chấm điểm để "cho qua".

## 6. Ước lượng mức hoàn thiện (nhận định của tôi, không phải số đo)

* Phần mềm lõi + giao diện (cho tới điểm "có thể lên bàn thử"): **~85–90 %**. Phần còn lại là những gì chỉ lộ ra khi chạy trên board (thời gian FreeRTOS, TFT/cảm ứng, LittleFS thật).
* Toàn dự án tính đến "đọc được số liệu đúng trên Vision K2C": **thấp hơn nhiều** — toàn bộ phần xác minh trên phần cứng/xe (kể cả PCB) chưa bắt đầu, và rủi ro lớn nhất (K2C nói giao thức gì) chưa có bằng chứng. Không nên báo con số phần trăm cho phần này.

## 7. Bảo đảm an toàn đang có

* Chỉ lệnh đọc đi ra dây K; `SafetyTransport` chặn mọi thứ ngoài whitelist, có test chứng minh không byte `0x60` nào lên dây trong mọi kịch bản.
* Giới hạn cứng số xung đánh thức (18 thực tế, trần 24), khoảng nghỉ ≥ 1 s giữa hai xung, mỗi xung K thấp ≤ 250 ms, cao ≤ 500 ms (`KLineTransport` từ chối ngoài khoảng).
* Mặc định nguồn = Mô phỏng: máy không phát gì lên dây K cho tới khi người dùng chọn rõ *K-line thật*.
* Bench bàn từ chối chạy khi đang có phiên ECU thật và đòi xác nhận hai bước, vì nó phát xung/byte trung tính lên dây K.
