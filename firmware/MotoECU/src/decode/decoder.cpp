#include "decoder.h"

namespace moto {

bool decodeTable(const DecodeLayout& L, const uint8_t* d, size_t n, DecodedSet& out) {
  out = DecodedSet();
  out.layout = &L;
  if (n < L.minLen) return false;
  for (uint8_t i = 0; i < L.nFields; i++) {
    const FieldSpec& f = L.fields[i];
    if ((size_t)f.off + f.len > n) continue;
    uint32_t raw = 0;
    for (uint8_t k = 0; k < f.len; k++) raw = (raw << 8) | d[f.off + k];
    SignalValue& sv = out.s[f.sig];
    uint32_t na = (f.len == 2) ? 0xFFFFu : 0xFFu;
    if (f.naFF && raw == na) {
      sv.valid = false;
      sv.conf = f.conf;
      continue;
    }
    sv.v = (float)raw * f.scale + f.bias;
    sv.valid = true;
    sv.conf = f.conf;
  }
  return true;
}

}  // namespace moto
