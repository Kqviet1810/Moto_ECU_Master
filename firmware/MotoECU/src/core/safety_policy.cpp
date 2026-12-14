#include "safety_policy.h"
#include "../protocol/honda/honda_codec.h"

namespace moto {

bool SafetyPolicy::isWakeFrame(const uint8_t* f, size_t n) {
  if (!f || n != 4) return false;
  return memcmp(f, honda::WAKE_A.frame, 4) == 0 || memcmp(f, honda::WAKE_B.frame, 4) == 0;
}

bool SafetyPolicy::check(const uint8_t* f, size_t n) {
  bool ok = false;
  if (!f || n == 0) {   // con trỏ rỗng / khung rỗng: không bao giờ được phát
    blocked_++;
    return false;
  }
  uint8_t svc = (n >= 3) ? f[2] : 0;
  if (isWakeFrame(f, n)) {
    ok = true;
  } else if (n >= 5 && f[0] == honda::HDR_REQ && honda::frameValid(f, n)) {
    switch (svc) {
      case honda::SVC_INIT:  // đúng "72 05 00 F0 99"
        ok = (n == 5 && f[3] == 0xF0);
        break;
      case honda::SVC_READ_TABLE:
        ok = (n == 5);
        break;
      case honda::SVC_READ_MEM:
        ok = (n == 7);
        break;
      case honda::SVC_DTC_STORED:
      case honda::SVC_DTC_CURRENT:
        ok = (n == 5 && f[3] >= 1 && f[3] <= 11);
        break;
      case honda::SVC_CLEAR_DTC:
        ok = allowWrite_ && n == 5;
        break;
      default:
        ok = false;
    }
  }
  if (ok) {
    allowed_++;
  } else {
    blocked_++;
    lastBlockedSvc_ = svc;
  }
  return ok;
}

size_t SafetyTransport::write(const uint8_t* d, size_t n) {
  if (!pol_.check(d, n)) return 0;
  if (haveTx_) {
    uint32_t dt = in_.nowMs() - lastTx_;
    if (dt < minGap_) in_.delayMs(minGap_ - dt);
  }
  size_t w = in_.write(d, n);
  lastTx_ = in_.nowMs();
  haveTx_ = true;
  return w;
}

}  // namespace moto
