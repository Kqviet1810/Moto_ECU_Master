// types.h - kiểu dùng chung cho lõi (C++11 thuần, KHÔNG phụ thuộc Arduino để chạy được trên PC).
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace moto {

enum Status : uint8_t {
  ST_OK = 0,
  ST_TIMEOUT,        // không có byte trong thời gian chờ
  ST_NO_ECHO,        // chế độ "phải có echo" nhưng không thấy echo
  ST_ECHO_MISMATCH,  // echo sai/thiếu giữa chừng  → nghi sai dây / đường K bị kéo
  ST_BAD_LENGTH,     // byte độ dài vô lý
  ST_BAD_CHECKSUM,
  ST_BAD_FORMAT,     // khung đúng checksum nhưng không phải dạng mong đợi
  ST_BLOCKED,        // SafetyPolicy chặn lệnh phát
  ST_LINE_FAULT,     // đường K kẹt thấp / không đọc được mức
  ST_ABORTED,        // người dùng hủy / vượt giới hạn an toàn
  ST_NOT_CONNECTED
};
const char* statusName(Status s);

static const size_t kMaxFrame = 128;  // độ dài khung tối đa chấp nhận (byte)
static const size_t kMaxData = 120;   // payload tối đa của bảng

struct Frame {
  uint8_t b[kMaxFrame];
  uint8_t n;
  Frame() : n(0) { memset(b, 0, sizeof(b)); }
};

}  // namespace moto
