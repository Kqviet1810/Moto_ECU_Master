// safety_policy.h - DANH SÁCH LỆNH ĐƯỢC PHÉP PHÁT (read-only), duy nhất một chỗ.
// Ràng buộc nghiên cứu: chỉ đọc/chẩn đoán không xâm lấn; không ghi, không đổi cấu hình ECU.
//   Cho phép : khung đánh thức A/B; init (00 F0); đọc bảng (71); đọc bộ nhớ dạng đọc (72); đọc DTC (73/74, trang 1..11).
//   Chặn     : mọi thứ khác, kể cả xóa DTC (0x60) trừ khi bật FEATURE_ECU_WRITE (bản hiện tại: tắt).
// SafetyTransport chặn ở lớp thấp nhất, nên lỗi ở lớp trên cũng không phát được lệnh cấm ra dây.
#pragma once
#include "types.h"
#include "../config/build_flags.h"
#include "../transport/itransport.h"

namespace moto {

class SafetyPolicy {
 public:
  SafetyPolicy() : allowWrite_(FEATURE_ECU_WRITE != 0), allowed_(0), blocked_(0), lastBlockedSvc_(0) {}
  void setAllowWrite(bool v) { allowWrite_ = v; }
  bool check(const uint8_t* f, size_t n);   // true = được phát
  uint32_t allowedCount() const { return allowed_; }
  uint32_t blockedCount() const { return blocked_; }
  uint8_t lastBlockedService() const { return lastBlockedSvc_; }
  static bool isWakeFrame(const uint8_t* f, size_t n);

 private:
  bool allowWrite_;
  uint32_t allowed_, blocked_;
  uint8_t lastBlockedSvc_;
};

// Bọc transport: mọi write() đi qua SafetyPolicy; giữ khoảng cách tối thiểu giữa hai khung (mặc định 20 ms).
class SafetyTransport : public ITransport {
 public:
  explicit SafetyTransport(ITransport& inner, uint32_t minGapMs = 20)
      : in_(inner), minGap_(minGapMs), lastTx_(0), haveTx_(false) {}
  SafetyPolicy& policy() { return pol_; }

  uint32_t nowMs() { return in_.nowMs(); }
  void delayMs(uint32_t ms) { in_.delayMs(ms); }
  int lineLevel() { return in_.lineLevel(); }
  void idleHigh(uint32_t ms) { in_.idleHigh(ms); }
  void wakePulse(uint32_t lo, uint32_t hi) { in_.wakePulse(lo, hi); haveTx_ = false; }
  bool configure(uint32_t baud) { return in_.configure(baud); }
  size_t write(const uint8_t* d, size_t n);
  int readByte(uint32_t timeoutMs) { return in_.readByte(timeoutMs); }
  void flushRx() { in_.flushRx(); }
  bool takeDiag(LineDiag& d) { return in_.takeDiag(d); }

 private:
  ITransport& in_;
  SafetyPolicy pol_;
  uint32_t minGap_, lastTx_;
  bool haveTx_;
};

}  // namespace moto
