#include "byte_analyzer.h"
#include <math.h>

namespace moto {

bool analyzeBytes(const FrameSet& fs, const float* control, ByteReport& out, float thr) {
  out = ByteReport();
  if (fs.count < 2) return false;
  uint8_t n = 255;
  for (uint8_t i = 0; i < fs.count; i++) if (fs.len[i] < n) n = fs.len[i];
  if (n == 255 || n == 0) return false;
  out.n = n;

  float cm = 0;
  if (control) {
    for (uint8_t i = 0; i < fs.count; i++) cm += control[i];
    cm /= fs.count;
  }
  for (uint8_t b = 0; b < n; b++) {
    ByteStat& s = out.st[b];
    s.minV = 255; s.maxV = 0;
    bool seen[256];
    memset(seen, 0, sizeof(seen));
    float mean = 0;
    for (uint8_t i = 0; i < fs.count; i++) {
      uint8_t v = fs.data[i][b];
      if (v < s.minV) s.minV = v;
      if (v > s.maxV) s.maxV = v;
      seen[v] = true;
      mean += v;
    }
    mean /= fs.count;
    int d = 0;
    for (int k = 0; k < 256; k++) if (seen[k]) d++;
    s.distinct = (uint8_t)(d > 255 ? 255 : d);
    if (s.minV == s.maxV) { s.cls = BC_CONSTANT; s.corr = 0; continue; }
    s.cls = BC_VARIES;
    if (control) {
      float sxy = 0, sxx = 0, syy = 0;
      for (uint8_t i = 0; i < fs.count; i++) {
        float dx = fs.data[i][b] - mean, dy = control[i] - cm;
        sxy += dx * dy; sxx += dx * dx; syy += dy * dy;
      }
      if (sxx > 0 && syy > 0) {
        s.corr = sxy / sqrtf(sxx * syy);
        if (s.corr >= thr) s.cls = BC_FOLLOWS;
        else if (s.corr <= -thr) s.cls = BC_ANTI;
      }
    }
  }
  return true;
}

}  // namespace moto
