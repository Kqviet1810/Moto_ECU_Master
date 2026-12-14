# ecu_sim – ECU giả lập ĐỘC LẬP + bộ kiểm thử trên PC

Mục đích: kiểm “máy đọc” (lõi firmware thật, biên dịch trên PC) mà **không cần board và không cần ECU thật**, theo cách
không tự chấm bài của mình.

## Vì sao “độc lập”
* `ecu_sim.py` **không import, không dịch, không đọc** mã firmware. Checksum, khung, mã hóa tín hiệu của các họ ECU được viết lại
  từ đặc tả (`ECU_RESEARCH/DATA_DECODING.md`, log AB125 thật). Lỗi ở firmware không bị lặp lại ở bên giả lập.
* Giả lập là **trọng tài**: nó ghi lại mọi khung/xung máy đọc phát ra và tự kiểm tra, không dựa vào lời khai của firmware.
* Giá trị “đúng” (ground-truth: RPM, ECT, IAT, VBAT, tốc độ, MAP) do giả lập sinh ra theo thời gian ảo và so với giá trị máy đọc giải mã.
* Hạn chế cần nói thẳng: người viết cả hai là cùng một tác giả/cùng một tài liệu nguồn → sai sót **trong tài liệu nguồn** (ví dụ bố cục K2C
  “giả thuyết”) không thể lộ ra ở đây; chỉ log/xe thật mới lộ được.

## Chạy
```bash
cd tools/pc_tests
make test            # build dut_runner + unit_tests (-std=c++11 -Wall -Wextra -Werror), chạy unit test, rồi chạy giả lập
make test ARGS="--fuzz 500 --seed 7 -v"
./mutation_check.sh  # cài lỗi cố ý vào bản sao firmware, xem bộ test có bắt được không
```
Cần `g++` và `python3` (không cần thư viện ngoài).

## Cấu trúc
| Tệp | Việc |
|---|---|
| `tools/pc_tests/dut_runner.cpp` | Máy đọc = lõi firmware + `StdioTransport` (RPC văn bản, đồng hồ ảo) → in `RESULT {json}` |
| `tools/ecu_sim/ecu_sim.py` | Dây K + ECU: tính cách (wake A/B, cửa sổ timing, echo, trễ, rớt phiên, nhiễu, mất gói, kẹt thấp, bus bận, ECU chết, ID, bảng, DTC, 6 bố cục) |
| `tools/ecu_sim/run_tests.py` | Kịch bản, trọng tài, hiệu chuẩn, fuzz |
| `tools/pc_tests/unit_tests.cpp` | Test đơn vị (codec, SafetyPolicy, decoder, scorer, analyzer, accumulator, FrameLog, EcuManager, LinkInfo, EcuService, profile) |
| `tools/ecu_sim/replay_log.py` | Phát lại log thô (`<t_ms> TX|RX <hex>`, từ nút *Lưu log*/*Xuất Serial*) vào máy đọc: suy ra tính cách ECU từ log rồi chạy bộ dò |
| `tools/ui_preview/` | Dựng giao diện trên PC (SDL) → ảnh PNG + kiểm tra tự động luồng chạm của trang Kết nối ECU |
| `tools/pc_tests/fixtures/ab125_real_log.txt` | Log thật Air Blade 125 (nguồn: github.com/quangvd917/ab125-kline) |
| `tools/pc_tests/mutation_check.sh` | Kiểm tra độ nhạy của bộ test |

## Giao thức RPC (dòng văn bản)
`NOW→T ms` · `DELAY ms` · `LINE→L 0|1` · `IDLE ms` · `WAKE lo hi` · `BAUD n` · `TX hex` · `RX timeout→B n | TO` · `FLUSH`.

## Trọng tài (bất biến kiểm trong mọi lần chạy)
Không khung cấm/lạ/sai checksum trên dây · mọi xung sau K idle ≥ 300 ms · độ rộng xung ≤ 100/200 ms · 2 xung cách ≥ 1000 ms · ≤ 27 xung ·
khung `0x71` cách nhau ≥ 15 ms · chạy ảo ≤ 600 s · `SafetyPolicy` không bao giờ chặn lệnh của chính máy đọc (trừ bài tấn công) ·
`CONFIDENT` ⇒ đúng bố cục và giá trị trong dung sai (RPM/ECT/IAT/tốc độ/MAP ±1, VBAT ±0,11 V).

## Nhóm kịch bản
1 đánh thức/timing/echo/trễ/kẹt thấp/bus bận/ECU chết/trần thử · 2 ECM ID/profile · 3 đoán bố cục (6 bố cục × xe chạy/tắt × 3 seed × 3 gợi ý năm) ·
4 kiểm kê/quét 0x00–0xFF (tập bảng có dữ liệu = đúng tập ECU phục vụ), bảng im lặng/hỏng, rớt phiên · 5 DTC · 6 tấn công `SafetyPolicy` (≥ 20 lệnh cấm + khung hỏng, không byte nào ra dây) ·
7 phát lại khung thật AB125 · 8 nhiễu bit/mất gói · 9 hiệu chuẩn (600 ECU bố cục lạ) · 10 `link`: snapshot nhất quán, đếm tiến độ, hủy giữa chừng (ECU chết/quét), bố cục lạ ⇒ không số liệu, DTC, nhật ký thô khớp dây từng byte (3 tính cách), vòng đệm nhỏ ghi đè an toàn, phát lại log ⇒ cùng kết luận (AB2023/Wave/H11/K2C), phân tích byte (`corr_test` ×3 seed, xe tắt máy không kết luận bừa) · fuzz ngẫu nhiên có seed.

`mutation_check.sh` cài lỗi cố ý vào bản sao (cây thư mục giữ nguyên để lỗi trong file `.h` cũng vào được bộ test) và đòi bộ test phải trượt; 2 mutant "tương đương" (bỏ chờ idle, trần 24→200) được ghi rõ vì hành vi quan sát được không đổi.
