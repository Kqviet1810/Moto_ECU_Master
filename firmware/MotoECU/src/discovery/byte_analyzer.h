// byte_analyzer.h - PHA 5: so sánh từng byte của chuỗi khung với một chuỗi "điều khiển" đã biết (ví dụ RPM khi người dùng vặn ga)
// để GỢI Ý byte nào theo ga, byte nào hằng số, byte nào nhiễu. Không tự đổi nhãn độ tin cậy: chỉ là gợi ý cho người dùng xác nhận.
// Thống kê dạng dòng chảy (streaming): không giữ khung, thêm khung vô hạn, dùng ~2.4 KB tĩnh.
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

static const uint8_t kAccBytes = 40;   // số byte payload tối đa được phân tích (bảng 0x17 chỉ 19, 0xD0 là 30)

struct ByteReport {
  ByteStat st[kAccBytes];
  uint8_t n;          // số byte payload (theo khung ngắn nhất)
  ByteReport() : n(0) { memset(st, 0, sizeof(st)); }
};

class ByteAccumulator {
 public:
  ByteAccumulator() { reset(); }
  void reset();
  // control: giá trị điều khiển tại thời điểm khung (ví dụ RPM). NAN = không có.
  void add(const uint8_t* d, size_t n, float control);
  uint16_t count() const { return n_; }
  // false nếu chưa đủ khung (<2). thr = ngưỡng |Pearson| để coi là FOLLOWS/ANTI.
  bool report(ByteReport& out, float thr = 0.9f) const;

 private:
  struct Acc {
    uint8_t mn, mx;
    uint32_t seen[8];     // bitset 256 giá trị
    double sx, sxx, sxy;
  };
  Acc a_[kAccBytes];
  uint8_t minLen_;
  uint16_t n_, nc_;       // nc_ = số khung có control hợp lệ
  double sy_, syy_;
};

// Tiện ích cho dữ liệu đã có sẵn trong FrameSet (dùng trong test).
bool analyzeBytes(const FrameSet& frames, const float* control, ByteReport& out, float corrThreshold = 0.9f);

}  // namespace moto
