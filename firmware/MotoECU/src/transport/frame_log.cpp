#include "frame_log.h"
#include <stdio.h>

namespace moto {

void FrameLog::add(Kind kind, uint32_t tMs, const uint8_t* p, size_t n) {
  if (tap_) tap_(tapUser_, kind, tMs, p, n);
  if (!b_ || cap_ < 16) return;
  if (n > kMaxPayload) n = kMaxPayload;
  size_t rec = 6 + n;
  if (rec > cap_) return;
  while (cap_ - used_ < rec && records_ > 0) {   // đè bản ghi cũ nhất
    size_t len = at(0);
    size_t drop = 6 + len;
    tail_ = (tail_ + drop) % cap_;
    used_ -= drop;
    records_--;
    dropped_++;
  }
  put((uint8_t)n);
  put((uint8_t)kind);
  put((uint8_t)(tMs & 0xFF));
  put((uint8_t)((tMs >> 8) & 0xFF));
  put((uint8_t)((tMs >> 16) & 0xFF));
  put((uint8_t)((tMs >> 24) & 0xFF));
  for (size_t i = 0; i < n; i++) put(p[i]);
  used_ += rec;
  records_++;
}

void FrameLog::exportText(LineFn fn, void* user) const {
  if (!fn) return;
  char line[16 + 3 * kMaxPayload];
  fn(user, "# MotoECU rawlog v1");
  if (dropped_) {
    snprintf(line, sizeof(line), "# %u ban ghi cu da bi de", (unsigned)dropped_);
    fn(user, line);
  }
  size_t i = 0;
  while (i < used_) {
    size_t n = at(i);
    uint8_t kind = at(i + 1);
    uint32_t t = (uint32_t)at(i + 2) | ((uint32_t)at(i + 3) << 8) | ((uint32_t)at(i + 4) << 16) | ((uint32_t)at(i + 5) << 24);
    size_t pos = 0;
    if (kind == K_DIAG) { i += 6 + n; continue; }   // chẩn đoán chỉ đi theo luồng vết, không vào rawlog
    if (kind == K_PULSE && n >= 4) {
      unsigned lo = at(i + 6) | (at(i + 7) << 8), hi = at(i + 8) | (at(i + 9) << 8);
      snprintf(line, sizeof(line), "%u PULSE %u %u", (unsigned)t, lo, hi);
    } else if (kind == K_MARK) {
      snprintf(line, sizeof(line), "%u MARK", (unsigned)t);
    } else {
      pos = (size_t)snprintf(line, sizeof(line), "%u %s", (unsigned)t, kind == K_TX ? "TX" : "RX");
      for (size_t k = 0; k < n && pos + 4 < sizeof(line); k++)
        pos += (size_t)snprintf(line + pos, sizeof(line) - pos, " %02X", at(i + 6 + k));
    }
    fn(user, line);
    i += 6 + n;
  }
}

}  // namespace moto
