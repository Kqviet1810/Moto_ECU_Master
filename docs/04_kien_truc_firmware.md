# 04 – Kiến trúc firmware chính (MotoECU)

Trạng thái: **M0 + M1 xong, kiểm thử trên PC**. Chưa có driver K-line thật (M2) và chưa chạy trên xe/ECU thật.
Mục tiêu trước mắt: đọc + giải mã K-line Honda Vision K2C (2021→nay); thêm xe/ECU khác sau mà **không viết lại lõi**.

## 1. Phân lớp (phụ thuộc một chiều)

```
 UI (src/ui)  ──►  Core (src/core)  ──►  Discovery (src/discovery) ─► Protocol (src/protocol/honda) ─► Transport (src/transport) ─► HAL/phần cứng
                       │                        │                                 ▲
                       ▼                        ▼                                 │
                  SignalRegistry          Decode + Profiles  (dữ liệu, không có logic riêng từng xe)
```

| Thư mục | Vai trò | Biết gì về lớp khác |
|---|---|---|
| `src/ui/` | Giao diện LovyanGFX. Ranh giới duy nhất là `ui::Data` (`ecu_data.h`) | chỉ `ui::Data` |
| `src/core/` | `EcuManager` (kết nối → poll → nối lại), `SafetyPolicy`, `SignalRegistry`, `ui_adapter.h` (registry → `ui::Data`) | Discovery, Protocol |
| `src/discovery/` | Bộ dò thông minh: preflight → dò đánh thức → nhận diện → kiểm kê bảng → đoán bố cục; `byte_analyzer` (pha 5) | Protocol, Profiles, Decode |
| `src/decode/` | `decoder` (áp bố cục), `layout_scorer` (chấm điểm bố cục bằng luật vật lý) | Profiles |
| `src/profiles/` | **Dữ liệu**: profile họ ECU, bố cục byte→tín hiệu, bảng ECM ID, bộ timing đánh thức | – |
| `src/protocol/honda/` | Khung Honda (`honda_codec`), phiên (`honda_session`: echo, retry, timeout) | Transport (qua `ITransport`) |
| `src/transport/` | `ITransport` + hiện thực: `SimEcuTransport` (ECU mô phỏng trong chip), `KLineTransport` (M2) | HAL |
| `src/config/` | `board_pins.h` (chân theo sơ đồ 12/12), `build_flags.h` (cờ biên dịch) | – |
| `src/services/` | Dịch vụ phần cứng phụ: `power_monitor.h` (nguồn/pin) | HAL |

Quy tắc bắt buộc:
1. Lõi (`core`, `discovery`, `decode`, `profiles`, `protocol`) là **C++11 thuần, không `#include <Arduino.h>`** → biên dịch được trên PC (`-std=c++11 -Wall -Wextra -Werror`) và chạy được dưới bộ giả lập ECU độc lập.
2. Mọi hệ số/bố cục/ID ECU là **dữ liệu** (`profile_db.cpp`), không viết cứng trong logic. Sửa sau khi test xe thật = sửa bảng.
3. Giao diện không gọi giao thức; chỉ đọc `SignalRegistry` qua `fillUiData`.
4. Mọi byte ra dây đi qua `SafetyTransport` → `SafetyPolicy` (xem §3). Không có đường tắt.
5. Không có bộ đệm lớn trên stack (loop() ESP32 chỉ 8 KB): đo `-fstack-usage` – đường gọi sâu nhất ≈ 2 KB (connect → run → chooseLayout → readTable).

## 2. Luồng kết nối (bộ dò thông minh)

| Pha | Việc | Điều kiện dừng |
|---|---|---|
| 0 Preflight | đo mức K, nghe thụ động 1 s, **không phát** | K kẹt thấp → `LINE_STUCK_LOW`; có byte lạ → `BUS_BUSY` |
| 1 Dò đánh thức | ma trận [biến thể A/B/chỉ xung theo thứ tự profile theo năm đời] × [3 timing: 300/70/120, 300/25/25, 300/60/130], 2 lượt; nghỉ ≥ 1000 ms giữa 2 xung; trần 24 lần | init OK hoặc hết → `NO_RESPONSE` |
| 2 Nhận diện | đọc bảng 0x00 → ECM ID → tra profile | ID lạ → giữ profile theo năm |
| 3 Kiểm kê | chế độ thường: danh sách bảng của profile; chế độ kỹ thuật: 0x00–0xFF (retries=0; im lặng liên tiếp → nối lại ≤ 3; phản hồi lạ liên tiếp ≥ 12 → dừng). **Chỉ dịch vụ 0x71** | – |
| 4 Đoán bố cục | chụp N khung bảng chính, chấm điểm từng bố cục ứng viên bằng luật vật lý → `CONFIDENT` / `AMBIGUOUS` / `NONE` | – |
| 5 Hiệu chuẩn (chưa nối UI) | `byte_analyzer`: tương quan Pearson từng byte với chuỗi điều khiển (vặn ga, tăng tốc) | người dùng thực hiện |

`CONFIDENT` chỉ có nghĩa “các giá trị giải mã **hợp lý về vật lý** và khác biệt rõ với các bố cục còn lại”. **Không** phải xác nhận trên xe: mọi tín hiệu từ bố cục `CONF_CANDIDATE` vẫn được gắn `candidate` (UI sẽ dán nhãn) cho tới khi có log thật.

## 3. Chính sách an toàn (khóa ghi ở v1)

`SafetyPolicy::check` — danh sách trắng, chặn ngay tại lớp thấp nhất (`SafetyTransport::write`):

| Cho phép | Điều kiện |
|---|---|
| Khung đánh thức | đúng `FE 04 72 8C` hoặc `FE 04 FF FF` |
| Init | đúng `72 05 00 F0 99` |
| Đọc bảng | `72 05 71 <t> ck` (mọi t) |
| Đọc bộ nhớ | `72 07 72 … ck` (7 byte) |
| DTC | `72 05 73|74 <trang 1..11> ck` |
| Xóa DTC `0x60` | **chỉ khi** `FEATURE_ECU_WRITE=1` (mặc định 0) hoặc `setAllowWrite(true)` |

Mọi thứ khác (dịch vụ lạ, khung sai checksum/độ dài/header, con trỏ rỗng) bị chặn và tính vào `blockedCount()`. Tối thiểu 20 ms giữa hai khung; xung đánh thức làm mới bộ đếm.
Ngoài ra bộ dò tự giới hạn: ≤ 24 xung/lượt, nghỉ ≥ 1 s giữa xung, quét bảng cách ≥ 100 ms.

## 4. Thêm một dòng xe / họ ECU (checklist, không sửa lõi)

1. Thêm `FieldSpec[]` + `DecodeLayout` trong `profiles/profile_db.cpp` (ghi rõ nguồn, mức `CONF_CANDIDATE`; thêm `ConstByte` “chữ ký” chỉ khi có bằng chứng).
2. Thêm `EcmIdEntry` (ECM ID → profile) và/hoặc `EcuProfile` (thứ tự đánh thức, danh sách bảng, bố cục ứng viên).
3. Thêm mã hóa tương ứng **độc lập** trong `tools/ecu_sim/ecu_sim.py` (viết lại từ đặc tả, không sao chép từ firmware) + kịch bản ở `run_tests.py`.
4. `make -C tools/pc_tests test` phải xanh; nếu thêm bố cục làm tăng “CONFIDENT sai” ở nhóm hiệu chuẩn thì chỉnh luật chứ không nới ngưỡng.
5. Giao thức khác (Yamaha, CAN): thêm thư mục `src/protocol/<hãng>/` + `ITransport` tương ứng; `core` chỉ cần một `IProtocolSession` (tách khi có xe thứ hai – chưa làm vì YAGNI).

## 5. Lộ trình

| Mốc | Nội dung | Trạng thái |
|---|---|---|
| M0 | Bảng chân 12/12, khung thư mục, gộp UI vào `src/ui/` | xong |
| M1 | Lõi giao thức + bộ dò + giả lập ECU độc lập + bộ test PC | xong (chỉ trên PC) |
| M2 | `KLineTransport` (UART1 TX17/RX21, L9637D, đo mức K, xung đánh thức bit-bang) + log SD thô | chưa |
| M3 | Xe thật: bắt log K2C, đối chiếu bố cục, nâng `CONF_CANDIDATE` → `CONFIRMED` | chưa (cần xe) |
| M4 | Pha 5 (hiệu chuẩn có hướng dẫn) trong UI, override profile bằng JSON trên SD, nhãn `candidate` trên UI | chưa |

## 6. Kiểm thử (xem `tools/ecu_sim/README.md`)

Bộ giả lập ECU **độc lập** (Python, không chung dòng mã nào với firmware) điều khiển lõi firmware thật qua RPC với đồng hồ ảo. Trọng tài phía giả lập kiểm tra: không bao giờ có khung cấm trên dây, xung đánh thức tôn trọng idle ≥ 300 ms / giới hạn độ rộng / nghỉ ≥ 1 s, số xung ≤ trần, khung 0x71 cách ≥ 15 ms; giá trị CONFIDENT khớp ground-truth.
