// log_ring.h - vòng đệm console: giữ các byte gần nhất để máy nối sau vẫn xem được log trước đó.
// Không khóa: bên dùng tự bảo vệ nếu ghi từ nhiều luồng.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace moto {
namespace dev {

class LogRing {
 public:
  LogRing() : b_(0), cap_(0), head_(0) {}
  void begin(uint8_t* buf, size_t cap) { b_ = buf; cap_ = buf ? cap : 0; head_ = 0; }
  void write(const uint8_t* d, size_t n) {
    if (!cap_) return;
    for (size_t i = 0; i < n; i++) b_[(head_ + i) % cap_] = d[i];
    head_ += (uint32_t)n;
  }
  uint32_t head() const { return head_; }
  uint32_t oldest() const { return head_ > cap_ ? head_ - (uint32_t)cap_ : 0; }
  // Đọc từ vị trí cursor (tuyệt đối); cursor quá cũ thì nhảy tới byte cũ nhất còn giữ. Trả số byte và tiến cursor.
  size_t read(uint32_t& cursor, uint8_t* out, size_t max) const {
    if (cursor < oldest() || cursor > head_) cursor = oldest();
    size_t n = head_ - cursor;
    if (n > max) n = max;
    for (size_t i = 0; i < n; i++) out[i] = b_[(cursor + i) % cap_];
    cursor += (uint32_t)n;
    return n;
  }

 private:
  uint8_t* b_;
  size_t cap_;
  uint32_t head_;
};

}  // namespace dev
}  // namespace moto
