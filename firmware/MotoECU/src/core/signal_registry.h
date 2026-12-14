// signal_registry.h - kho giá trị tín hiệu hiện tại; giao diện và logger chỉ đọc ở đây, không gọi giao thức.
#pragma once
#include "../decode/decoder.h"
#include "../protocol/honda/honda_codec.h"

namespace moto {

struct SignalRegistry {
  SignalValue s[SGN_COUNT];
  uint32_t stampMs[SGN_COUNT];
  bool connected;
  bool layoutUsable;          // false (verdict NONE) → KHÔNG giải mã: không hiện số nào (tránh số rác trông như thật)
  bool layoutConfident;       // false → mọi giá trị chỉ là "ứng viên" (giao diện gắn nhãn)
  const char* layoutId;
  uint8_t dtcCount;           // số mã lỗi hiện hành đọc được (trang 1)
  honda::DtcPage dtcCur, dtcSto;
  uint32_t frames;            // số khung đã nhận
  uint8_t lastRaw[kMaxData];  // payload khung bảng chính gần nhất (cho phân tích byte / hiển thị kỹ thuật)
  uint8_t lastRawLen;
  SignalRegistry() : connected(false), layoutUsable(false), layoutConfident(false), layoutId(""), dtcCount(0), frames(0),
                     lastRawLen(0) {
    for (int i = 0; i < SGN_COUNT; i++) stampMs[i] = 0;
    memset(lastRaw, 0, sizeof(lastRaw));
  }
  void clearValues() {
    for (int i = 0; i < SGN_COUNT; i++) s[i] = SignalValue();
  }
};

}  // namespace moto
