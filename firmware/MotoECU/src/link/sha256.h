// sha256.h - SHA-256 và HMAC-SHA256 gọn, không phụ thuộc nền tảng (dùng cho DevLink, chạy được trên PC lẫn ESP32).
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace moto {

struct Sha256 {
  uint32_t h[8];
  uint64_t bits;
  uint8_t block[64];
  size_t used;
  Sha256() { reset(); }
  void reset();
  void update(const void* data, size_t n);
  void final(uint8_t out[32]);

 private:
  void compress(const uint8_t* p);
};

// HMAC-SHA256 nhiều mảnh: init(key) → update(...) → final(mac).
struct Hmac256 {
  Sha256 in;
  uint8_t opad[64];
  void init(const void* key, size_t n);
  void update(const void* data, size_t n) { in.update(data, n); }
  void final(uint8_t out[32]);
};

// So sánh không lộ thời gian (tránh dò từng byte mã xác thực).
bool constTimeEqual(const uint8_t* a, const uint8_t* b, size_t n);

}  // namespace moto
