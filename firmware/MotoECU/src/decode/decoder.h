// decoder.h - giải mã payload bảng theo DecodeLayout (dữ liệu), không có công thức nào viết cứng trong code.
#pragma once
#include "../profiles/profile_types.h"

namespace moto {

struct SignalValue {
  float v;
  bool valid;          // có giá trị hợp lệ (byte có mặt, không phải "FF = không có cảm biến")
  Confidence conf;
  SignalValue() : v(0), valid(false), conf(CONF_RAW) {}
};

struct DecodedSet {
  SignalValue s[SGN_COUNT];
  const DecodeLayout* layout;
  DecodedSet() : layout(0) {}
};

// Áp từng FieldSpec lên payload. Trả false nếu payload ngắn hơn layout->minLen.
bool decodeTable(const DecodeLayout& layout, const uint8_t* data, size_t len, DecodedSet& out);

}  // namespace moto
