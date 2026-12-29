# 22. Dàn ý giao diện app OCDDOS (đọc ECU + bản đồ) — CHỜ DUYỆT

Ngày 2026-12-29. **Chưa viết giao diện.** Duyệt dàn ý này rồi mới dựng từng màn, mỗi màn xem trước (emulator/ảnh chụp) trước khi commit.

## 1. Nguyên tắc
- **Một app, một ngôn ngữ thiết kế**: cùng bảng màu, chữ, ô số, nút cho cả phần ECU và phần bản đồ. Tông sáng, tối giản, không neon (theo trang chủ sáng đã chốt, docs/20). Màu nhấn teal của thương hiệu; chỉ dùng màu cảnh báo (cam/đỏ) cho trạng thái thật.
- **Hai ngữ cảnh dùng**: (a) **đang lái** → chữ rất lớn, ít thao tác, chạm ≥ 56 px, ít chữ; (b) **đỗ xe** → danh sách, chi tiết, cài đặt.
- **Số từ ECU luôn nói thật**: dữ liệu giả hiện banner "MÔ PHỎNG"; chỉ số chưa đối chiếu xe thật gắn dấu `?`; không có ô nào ghi/xóa ECU.
- Đọc ECU và dẫn đường **cùng một kết nối BLE** và **cùng một thanh trạng thái** (thiết bị, ECU, GPS).

## 2. Khung điều hướng
Thanh dưới 4 mục + một thanh trạng thái cố định trên cùng.

```
┌──────────────────────────────┐
│ ● Thiết bị OK  ● ECU  ● GPS  │  ← thanh trạng thái (chạm = chi tiết)
├──────────────────────────────┤
│                              │
│        (nội dung màn)        │
│                              │
├──────────────────────────────┤
│  Xe     Bản đồ   Lỗi   Thêm  │
└──────────────────────────────┘
```
| Mục | Nội dung |
|---|---|
| **Xe** | số liệu trực tiếp ECU (mặc định khi mở) |
| **Bản đồ** | chọn điểm đến, dẫn đường |
| **Lỗi** | mã lỗi (DTC), lịch sử, báo cáo |
| **Thêm** | thiết bị, cài đặt, cập nhật phần mềm, giới thiệu |

## 3. Các màn (khung dây)
### 3.1 Kết nối (lần đầu / khi mất)
Danh sách thiết bị gần đây (tên, tín hiệu), nút **Quét**; nhớ thiết bị cuối và tự nối lại; nút **Chạy thử giả lập** (thiết bị giả, có banner). Xin quyền Bluetooth kèm giải thích một dòng.

### 3.2 Xe (đọc ECU)
```
┌──────────────────────────────┐
│          2 140               │  vòng tua: số rất lớn + cung tròn
│          vòng/phút           │
│   ─────────────────────      │
│  42 km/h      Nhiệt  88 °C   │
│  Ắc quy 13,7 V   Hít 31 °C   │
│  ┌──────┐ ┌──────┐ ┌──────┐  │  lưới ô số: TPS, MAP, O2,
│  │ TPS 3│ │ MAP  │ │ Phun │  │  phun, góc đánh lửa…
│  └──────┘ └──────┘ └──────┘  │
│  [Biểu đồ]  [Ghi]  [Cảnh báo]│
└──────────────────────────────┘
```
- Chế độ **Lái** (toàn màn: tốc độ + vòng tua + nhiệt độ, màn luôn sáng) và chế độ **Chi tiết** (lưới, biểu đồ).
- Biểu đồ theo thời gian (chạm một ô → biểu đồ ô đó); nút **Ghi** lưu vết cục bộ, xuất file.
- Cảnh báo (quá nhiệt, ắc quy thấp) có ngưỡng chỉnh được.
- Mức tin cậy giải mã hiện rõ (đã xác nhận / ứng viên `?`), theo dữ liệu `cand` của thiết bị.

### 3.3 Bản đồ
```
┌──────────────────────────────┐
│ [ Tìm địa điểm…          ]   │
│                              │
│        (bản đồ nền)          │
│            ▲ xe              │
│                              │
│ [Đích: Nhà…] [Bắt đầu]       │
└──────────────────────────────┘
```
- Chọn điểm đến (tìm kiếm / giữ trên bản đồ / điểm đã lưu) → xem tuyến → **Đẩy sang thiết bị** (BLE) → thiết bị tự dẫn đường; app có thể tắt.
- **Chế độ dẫn đường trong app** khi đang mở: mũi tên lớn, khoảng cách tới ngã rẽ, tên đường, tốc độ (lấy từ ECU), giờ đến.
- Dữ liệu OSM mặc định; Google là tùy chọn với **khóa API người dùng tự nhập** (mục Thêm, lưu trong máy, không đưa vào repo).
- Lệch tuyến: app (nếu mở) tính lại và đẩy tuyến mới.

### 3.4 Lỗi (DTC)
Danh sách mã lỗi hiện tại / đã lưu, mô tả tiếng Việt (dùng lại thư viện `web/knowledge`), nút **Đọc lại** (chỉ đọc), lịch sử, xuất báo cáo. Không có nút xóa mã lỗi.

### 3.5 Thêm
Thiết bị (tên, phần mềm, trạng thái WiFi/BLE, cập nhật phần mềm), cài đặt (đơn vị °C/°F, ngưỡng cảnh báo, giữ sáng, giọng nói), khóa API bản đồ, giới thiệu/điều khoản.

## 4. Thiết kế dùng chung
| Thành phần | Quy ước |
|---|---|
| Màu | nền sáng ngà, chữ gần đen, nhấn teal; cảnh báo cam/đỏ; chế độ Lái có bản tối cho ban đêm |
| Chữ | một họ chữ, số đo dùng chữ số cố định chiều rộng để không nhảy |
| Ô số | một widget duy nhất (nhãn nhỏ, số lớn, đơn vị, dấu `?`) dùng ở mọi nơi |
| Trạng thái | một widget "dấu chấm + nhãn" dùng cho thiết bị/ECU/GPS |
| Ngôn ngữ | tiếng Việt, chuỗi tách file để dịch sau |

## 5. Thứ tự dựng (mỗi bước xem trước rồi mới commit)
1. Khung điều hướng + chủ đề + widget dùng chung (ô số, chấm trạng thái).
2. Kết nối + **Xe** chạy bằng thiết bị giả (xem được trong emulator).
3. **Lỗi** + Thêm.
4. Nối thiết bị thật qua BLE (cần điện thoại thật).
5. **Bản đồ** (khung, chưa có tuyến) → tìm kiếm, chọn đích → đẩy tuyến (cần firmware, docs/21).

## 6. Điều cần bạn duyệt
1. 4 mục dưới (Xe / Bản đồ / Lỗi / Thêm) và thanh trạng thái trên cùng: đồng ý?
2. Mở app vào **Xe** hay vào **Bản đồ**?
3. Tông **sáng** (theo trang chủ) có bản tối chỉ cho chế độ Lái: đồng ý?
4. Có ảnh thiết kế nào bạn muốn app bám theo (như đã làm với màn hình thiết bị)? Nếu có, đưa tôi trước khi dựng.
5. Thứ tự dựng ở mục 5 có đúng ưu tiên của bạn?
