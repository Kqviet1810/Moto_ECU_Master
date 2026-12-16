#include "bin_frame.h"
#include <math.h>

namespace moto {
namespace link {

const uint16_t kMetricScale[ui::M_COUNT] = {1, 10, 10, 10, 10, 1000, 100, 10, 100, 10, 1};
const char* const kMetricId[ui::M_COUNT] = {"rpm", "ect", "iat", "tps", "map", "o2", "batt", "speed", "inj", "ign", "dtc"};

uint16_t crc16(const uint8_t* p, size_t n) {
  uint16_t c = 0xFFFF;
  while (n--) {
    c ^= (uint16_t)(*p++ << 8);
    for (int i = 0; i < 8; i++) c = (uint16_t)((c & 0x8000) ? (c << 1) ^ 0x1021 : c << 1);
  }
  return c;
}

static void le16(uint8_t* p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void le32(uint8_t* p, uint32_t v) { le16(p, (uint16_t)v); le16(p + 2, (uint16_t)(v >> 16)); }

size_t encodeLive(uint8_t* out, size_t cap, uint32_t ts, uint16_t seq, uint16_t queueMs, const ui::Data& d) {
  if (cap < kBinLiveMax) return 0;
  uint32_t ok = 0, cand = 0;
  uint8_t* v = out + 3 + 16;
  for (int i = 0; i < ui::M_COUNT; i++) {
    if (!d.valid[i] || !isfinite(d.v[i])) continue;
    ok |= 1u << i;
    if (d.candidate[i]) cand |= 1u << i;
    float s = d.v[i] * kMetricScale[i];
    s = s > 32767.0f ? 32767.0f : (s < -32768.0f ? -32768.0f : s);
    le16(v, (uint16_t)(int16_t)lroundf(s));
    v += 2;
  }
  size_t len = (size_t)(v - (out + 3));
  out[0] = kBinMagic;
  out[1] = kBinLive;
  out[2] = (uint8_t)len;
  le32(out + 3, ts);
  le16(out + 7, seq);
  le16(out + 9, queueMs);
  le32(out + 11, ok);
  le32(out + 15, cand);
  le16(v, crc16(out + 1, len + 2));
  return len + 5;
}

}  // namespace link
}  // namespace moto
