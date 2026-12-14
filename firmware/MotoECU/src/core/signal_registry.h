// signal_registry.h - kho giá trị tín hiệu hiện tại; giao diện và logger chỉ đọc ở đây, không gọi giao thức.
#pragma once
#include "../decode/decoder.h"

namespace moto {

struct SignalRegistry {
  SignalValue s[SGN_COUNT];
  uint32_t stampMs[SGN_COUNT];
  bool connected;
  bool layoutConfident;       // false → mọi giá trị chỉ là "ứng viên" (giao diện nên gắn nhãn)
  const char* layoutId;
  uint8_t dtcCount;           // số mã lỗi hiện hành đọc được (trang 1)
  uint32_t frames;            // số khung đã nhận
  SignalRegistry() : connected(false), layoutConfident(false), layoutId(""), dtcCount(0), frames(0) {
    for (int i = 0; i < SGN_COUNT; i++) stampMs[i] = 0;
  }
  void clearValues() {
    for (int i = 0; i < SGN_COUNT; i++) s[i] = SignalValue();
  }
};

}  // namespace moto
