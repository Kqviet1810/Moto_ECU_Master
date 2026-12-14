// byte_analyzer.h - pha 5 của bộ dò: so sánh từng byte của một chuỗi khung với một chuỗi "điều khiển" đã biết
// (ví dụ góc ga người dùng vặn 0→100 %) để đề xuất byte nào theo ga, byte nào hằng số, byte nào nhiễu.
// Không tự đổi nhãn độ tin cậy: kết quả chỉ là GỢI Ý cho người dùng xác nhận (xem docs/04_kien_truc_firmware.md).
#pragma once
#include "../decode/layout_scorer.h"

namespace moto {

enum ByteClass : uint8_t {
  BC_CONSTANT = 0,   // không đổi trong cả đợt chụp
  BC_FOLLOWS,        // tương quan dương mạnh với chuỗi điều khiển
  BC_ANTI,           // tương quan âm mạnh
  BC_VARIES          // đổi nhưng không theo điều khiển (nhiễu, tín hiệu khác)
};

struct ByteStat {
  uint8_t minV, maxV;
  uint8_t distinct;   // số giá trị khác nhau (tối đa 255)
  float corr;         // Pearson với control; 0 nếu không tính được
  ByteClass cls;
};

struct ByteReport {
  ByteStat st[kMaxData];
  uint8_t n;          // số byte payload (theo khung ngắn nhất)
  ByteReport() : n(0) { memset(st, 0, sizeof(st)); }
};

// control có frames.count phần tử (hoặc nullptr = chỉ phân tích hằng/đổi). corrThreshold mặc định 0,9.
bool analyzeBytes(const FrameSet& frames, const float* control, ByteReport& out, float corrThreshold = 0.9f);

}  // namespace moto
