#include "byte_analyzer.h"
#include <math.h>

namespace moto {

void ByteAccumulator::reset() {
  memset(a_, 0, sizeof(a_));
  for (uint8_t i = 0; i < kAccBytes; i++) { a_[i].mn = 255; a_[i].mx = 0; }
  minLen_ = 255;
  n_ = 0;
  nc_ = 0;
  sy_ = syy_ = 0;
}

void ByteAccumulator::add(const uint8_t* d, size_t n, float control) {
  if (!d || n == 0 || n_ == 0xFFFF) return;
  if (n > kAccBytes) n = kAccBytes;
  if (n < minLen_) minLen_ = (uint8_t)n;
  bool hasC = !isnan(control);
  for (size_t b = 0; b < n; b++) {
    Acc& s = a_[b];
    uint8_t v = d[b];
    if (v < s.mn) s.mn = v;
    if (v > s.mx) s.mx = v;
    s.seen[v >> 5] |= (1u << (v & 31));
    if (hasC) {
      s.sx += v;
      s.sxx += (double)v * v;
      s.sxy += (double)v * control;
    }
  }
  if (hasC) {
    sy_ += control;
    syy_ += (double)control * control;
    nc_++;
  }
  n_++;
}

bool ByteAccumulator::report(ByteReport& out, float thr) const {
  out = ByteReport();
  if (n_ < 2 || minLen_ == 255 || minLen_ == 0) return false;
  out.n = minLen_;
  for (uint8_t b = 0; b < minLen_; b++) {
    const Acc& a = a_[b];
    ByteStat& s = out.st[b];
    s.minV = a.mn;
    s.maxV = a.mx;
    int d = 0;
    for (int k = 0; k < 8; k++) d += __builtin_popcount(a.seen[k]);
    s.distinct = (uint8_t)(d > 255 ? 255 : d);
    s.corr = 0;
    if (a.mn == a.mx) { s.cls = BC_CONSTANT; continue; }
    s.cls = BC_VARIES;
    // Pearson chỉ trên các khung có control. Các tổng sx/sxx/sxy cũng chỉ cộng ở các khung đó.
    if (nc_ >= 3) {
      double n = nc_;
      double cov = a.sxy - a.sx * sy_ / n;
      double vx = a.sxx - a.sx * a.sx / n;
      double vy = syy_ - sy_ * sy_ / n;
      if (vx > 1e-9 && vy > 1e-9) {
        s.corr = (float)(cov / sqrt(vx * vy));
        if (s.corr >= thr) s.cls = BC_FOLLOWS;
        else if (s.corr <= -thr) s.cls = BC_ANTI;
      }
    }
  }
  return true;
}

bool analyzeBytes(const FrameSet& fs, const float* control, ByteReport& out, float thr) {
  ByteAccumulator acc;
  for (uint8_t i = 0; i < fs.count; i++) acc.add(fs.data[i], fs.len[i], control ? control[i] : NAN);
  return acc.report(out, thr);
}

}  // namespace moto
