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

// ---- Thời gian K-line (ms), theo báo cáo/tham chiếu; chỉnh được trong profile ----------------
#define KLINE_BAUD               10400
#define KLINE_IDLE_BEFORE_MS     300   // K ở mức cao tối thiểu trước khi phát xung
#define KLINE_WAKE_LOW_MS        70
#define KLINE_WAKE_HIGH_MS       120

// ---- Giới hạn an toàn khi dò ------------------------------------------------------------------
#define PROBE_MAX_WAKE_ATTEMPTS  24    // tối đa số lần phát xung đánh thức cho cả một lượt dò
#define PROBE_MIN_GAP_MS         1000  // khoảng nghỉ tối thiểu giữa hai lần phát xung
#define SWEEP_MIN_GAP_MS         100   // khoảng cách tối thiểu giữa hai lệnh đọc bảng khi quét
#define SWEEP_ABORT_BAD_STREAK   12    // dừng quét nếu gặp chừng này phản hồi lỗi/lạ liên tiếp
