// inflate.h - giải nén DEFLATE thô (RFC 1951) cho nhãn chữ nén trong assets.h. Chỉ dùng cho giao diện: một luồng, không cấp phát,
// không phụ thuộc thư viện. Dữ liệu vào do tools/ui_preview/gen_ui_assets.py sinh ra (zlib mức 9) nên được kiểm lại từng nhãn
// bằng tools/ui_preview/inflate_test.cpp (so với bản chưa nén).
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace ui {
namespace inf {

struct Tree {
  uint16_t counts[16];
  uint16_t symbols[288];
};

struct State {
  const uint8_t* s;
  const uint8_t* end;
  uint8_t tag;
  uint8_t nb;
  bool err;
};

inline int getBit(State& st) {
  if (st.nb == 0) {
    if (st.s >= st.end) { st.err = true; return 0; }
    st.tag = *st.s++;
    st.nb = 8;
  }
  int b = st.tag & 1;
  st.tag >>= 1;
  st.nb--;
  return b;
}
inline uint32_t getBits(State& st, int n) {
  uint32_t v = 0;
  for (int i = 0; i < n; i++) v |= (uint32_t)getBit(st) << i;
  return v;
}

inline void build(Tree& t, const uint8_t* len, int num) {
  uint16_t offs[16];
  for (int i = 0; i < 16; i++) t.counts[i] = 0;
  for (int i = 0; i < num; i++) t.counts[len[i]]++;
  t.counts[0] = 0;
  uint16_t sum = 0;
  for (int i = 0; i < 16; i++) { offs[i] = sum; sum += t.counts[i]; }
  for (int i = 0; i < num; i++)
    if (len[i]) t.symbols[offs[len[i]]++] = (uint16_t)i;
}

inline int decode(State& st, const Tree& t) {
  int sum = 0, cur = 0, len = 0;
  do {
    cur = 2 * cur + getBit(st);
    if (++len > 15) { st.err = true; return 0; }
    sum += t.counts[len];
    cur -= t.counts[len];
  } while (cur >= 0);
  return t.symbols[sum + cur];
}

// Giải nén vào dst (dung lượng cap). Trả về số byte thu được, hoặc -1 nếu dữ liệu hỏng / không đủ chỗ.
inline int inflateRaw(const uint8_t* src, size_t srcLen, uint8_t* dst, size_t cap) {
  static const uint16_t LB[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
  static const uint8_t LX[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
  static const uint16_t DB[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
  static const uint8_t DX[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
  static const uint8_t CL[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
  static Tree lt, dt;        // tĩnh để không tốn ngăn xếp (chỉ một luồng giao diện gọi)
  static uint8_t lens[320];
  State st = {src, src + srcLen, 0, 0, false};
  size_t n = 0;
  int last;
  do {
    last = getBit(st);
    uint32_t type = getBits(st, 2);
    if (st.err) return -1;
    if (type == 0) {
      st.nb = 0;   // bỏ phần bit còn lại của byte
      if (st.end - st.s < 4) return -1;
      uint32_t len = st.s[0] | (st.s[1] << 8);
      uint32_t nlen = st.s[2] | (st.s[3] << 8);
      if ((len ^ 0xFFFF) != nlen) return -1;
      st.s += 4;
      if ((size_t)(st.end - st.s) < len || cap - n < len) return -1;
      for (uint32_t i = 0; i < len; i++) dst[n++] = *st.s++;
      continue;
    }
    if (type == 3) return -1;
    if (type == 1) {
      int i = 0;
      for (; i < 144; i++) lens[i] = 8;
      for (; i < 256; i++) lens[i] = 9;
      for (; i < 280; i++) lens[i] = 7;
      for (; i < 288; i++) lens[i] = 8;
      build(lt, lens, 288);
      for (i = 0; i < 30; i++) lens[i] = 5;
      build(dt, lens, 30);
    } else {
      int hlit = (int)getBits(st, 5) + 257, hdist = (int)getBits(st, 5) + 1, hclen = (int)getBits(st, 4) + 4;
      if (hlit > 286 || hdist > 30) return -1;
      for (int i = 0; i < 19; i++) lens[i] = 0;
      for (int i = 0; i < hclen; i++) lens[CL[i]] = (uint8_t)getBits(st, 3);
      build(lt, lens, 19);
      int num = 0;
      uint8_t all[320];
      while (num < hlit + hdist) {
        int sym = decode(st, lt);
        if (st.err) return -1;
        int rep, val = 0;
        if (sym < 16) { all[num++] = (uint8_t)sym; continue; }
        if (sym == 16) { if (num == 0) return -1; val = all[num - 1]; rep = 3 + (int)getBits(st, 2); }
        else if (sym == 17) rep = 3 + (int)getBits(st, 3);
        else rep = 11 + (int)getBits(st, 7);
        if (num + rep > hlit + hdist) return -1;
        while (rep--) all[num++] = (uint8_t)val;
      }
      build(lt, all, hlit);
      build(dt, all + hlit, hdist);
    }
    for (;;) {
      int sym = decode(st, lt);
      if (st.err) return -1;
      if (sym < 256) {
        if (n >= cap) return -1;
        dst[n++] = (uint8_t)sym;
        continue;
      }
      if (sym == 256) break;
      sym -= 257;
      if (sym >= 29) return -1;
      int len = LB[sym] + (int)getBits(st, LX[sym]);
      int ds = decode(st, dt);
      if (st.err || ds >= 30) return -1;
      size_t dist = DB[ds] + getBits(st, DX[ds]);
      if (st.err || dist > n || cap - n < (size_t)len) return -1;
      for (int i = 0; i < len; i++, n++) dst[n] = dst[n - dist];
    }
  } while (!last);
  return (int)n;
}

}  // namespace inf
}  // namespace ui
