// build_flags.h - cờ bật/tắt tính năng. Mặc định = bản NGHIÊN CỨU CHỈ ĐỌC.
// Đổi cờ ở đây (không rải #define trong code). Mọi cờ "nguy hiểm" mặc định 0.
#pragma once

// ---- Giao thức -------------------------------------------------------------------------------
// 1 = cho phép lệnh GHI/XÓA (ví dụ xóa DTC 0x60). Bản hiện tại: KHÔNG hỗ trợ; chặn ở SafetyPolicy.
#define FEATURE_ECU_WRITE        0
// 1 = cho phép quét đầy đủ bảng 0x00..0xFF (chế độ "Kỹ thuật", cần xác nhận người dùng).
#define FEATURE_FULL_TABLE_SWEEP 1
// 1 = bật CAN/TWAI (chưa có giao thức nào dùng). Dành cho dòng xe sau này.
#define FEATURE_CAN              0

// 1 = bật lệnh Serial 'b' → 'y' chạy tự kiểm bàn K-line (kline_bench.h). Chỉ phát byte trung tính + xung 70/120 ms; vẫn phải để K KHÔNG nối xe.
#define FEATURE_KLINE_BENCH      1

// ---- Liên lạc với web (đặt -DFEATURE_xxx=0 khi build để bỏ) -----------------------------------
#ifndef FEATURE_BLE
#define FEATURE_BLE              1   // Bluetooth LE (cần thư viện NimBLE-Arduino)
#endif
#ifndef FEATURE_WIFI
#define FEATURE_WIFI             1   // WiFi + trang web trên thiết bị (mặc định TẮT sóng, bật trong cài đặt)
#endif
#ifndef FEATURE_USB_NET
#define FEATURE_USB_NET          1   // USB-C giả làm card mạng (chế độ chọn trong cài đặt)
#endif
#ifndef FEATURE_USB_MIDI
#define FEATURE_USB_MIDI         1
#endif
// Kênh phát triển không dây (nạp code, đọc Serial). 0 = bỏ hẳn khỏi firmware phát hành.
#ifndef FEATURE_DEVLINK
#define FEATURE_DEVLINK          1
#endif

// ---- Thời gian K-line (ms), theo báo cáo/tham chiếu; chỉnh được trong profile ----------------
#define KLINE_BAUD               10400
#define KLINE_IDLE_BEFORE_MS     300   // K ở mức cao tối thiểu trước khi phát xung
#define KLINE_WAKE_LOW_MS        70
#define KLINE_WAKE_HIGH_MS       120

// ---- Giới hạn an toàn khi dò ------------------------------------------------------------------
#define PROBE_MAX_WAKE_ATTEMPTS  72    // tối đa số lần phát xung đánh thức cho cả một lượt dò
#define PROBE_MIN_GAP_MS         1000  // khoảng nghỉ tối thiểu giữa hai lần phát xung
#define SWEEP_MIN_GAP_MS         100   // khoảng cách tối thiểu giữa hai lệnh đọc bảng khi quét
#define SWEEP_ABORT_BAD_STREAK   12    // dừng quét nếu gặp chừng này phản hồi lỗi/lạ liên tiếp

// ---- Lưu trữ -----------------------------------------------------------------------------------
// 1 = ghi phiên đo vào thẻ SD (khi có thẻ; không có thẻ thì không lưu). CHƯA thử trên board thật: nếu SD làm hỏng màn hình / cảm ứng
// (chung bus SPI) thì build với -DFEATURE_SD_STORE=0 để tắt hẳn việc lưu phiên.
#ifndef FEATURE_SD_STORE
#define FEATURE_SD_STORE         1
#endif
