// diff_push.h - chỉ đẩy ra panel những vùng điểm ảnh THẬT SỰ đổi (V1.1.2). Thuần C++ (không phụ thuộc LovyanGFX) để kiểm trên PC.
// Giao diện vẽ lại cả trang mỗi lần đổi (đổi công tắc, kéo thanh độ sáng, bấm ô...), trong khi thường chỉ vài chục điểm ảnh khác đi.
// Đẩy cả màn 480x320 qua SPI 40 MHz mất ~60 ms (≈16 khung/s); chỉ đẩy phần đổi thì thường dưới 10 ms.
// Cách làm: giữ "bóng" (shadow) = đúng nội dung đang hiện trên panel. Sau khi vẽ xong khung mới (cur), so từng ô 16x8 điểm ảnh với bóng,
// gom các ô khác nhau thành vài hình chữ nhật rồi mới đẩy, và cập nhật bóng chỉ ở các vùng đó.
#pragma once
#include <stdint.h>
#include <string.h>

namespace ui {

struct DPRect { int16_t x, y, w, h; };

static constexpr int DP_TILE_W = 16, DP_TILE_H = 8;

// So vùng region (nằm trong khung rộng stride điểm ảnh) giữa cur và shadow. Trả về số hình chữ nhật (0 = không đổi), tối đa maxOut.
// Không sửa shadow: sau khi đẩy từng hình chữ nhật, gọi dpCommit.
inline int dpDiff(const uint16_t* cur, const uint16_t* shadow, int stride, DPRect region, DPRect* out, int maxOut) {
  int n = 0;
  const int x0 = region.x, y0 = region.y, x1 = region.x + region.w, y1 = region.y + region.h;
  const int ntx = (region.w + DP_TILE_W - 1) / DP_TILE_W;
  for (int by = y0; by < y1; by += DP_TILE_H) {
    const int bh = (by + DP_TILE_H <= y1) ? DP_TILE_H : (y1 - by);
    int first = -1, last = -1;
    for (int t = 0; t < ntx; t++) {
      const int tx = x0 + t * DP_TILE_W;
      const int tw = (tx + DP_TILE_W <= x1) ? DP_TILE_W : (x1 - tx);
      bool diff = false;
      for (int r = 0; r < bh && !diff; r++) {
        const size_t off = (size_t)(by + r) * stride + tx;
        diff = memcmp(cur + off, shadow + off, (size_t)tw * 2) != 0;
      }
      if (diff) { if (first < 0) first = t; last = t; }
    }
    if (first < 0) continue;
    DPRect b = {(int16_t)(x0 + first * DP_TILE_W), (int16_t)by, 0, (int16_t)bh};
    int bx1 = x0 + (last + 1) * DP_TILE_W;
    if (bx1 > x1) bx1 = x1;
    b.w = (int16_t)(bx1 - b.x);
    // gộp với hình chữ nhật liền trên nếu phần dư thừa nhỏ (ít lần ghi cửa sổ cho panel hơn)
    if (n > 0) {
      DPRect& p = out[n - 1];
      if (p.y + p.h == b.y) {
        const int ux0 = p.x < b.x ? p.x : b.x, ux1 = (p.x + p.w > b.x + b.w) ? p.x + p.w : b.x + b.w;
        const long uarea = (long)(ux1 - ux0) * (p.h + b.h), sum = (long)p.w * p.h + (long)b.w * b.h;
        if (uarea * 4 <= sum * 5) { p.x = (int16_t)ux0; p.w = (int16_t)(ux1 - ux0); p.h = (int16_t)(p.h + b.h); continue; }
      }
    }
    if (n < maxOut) { out[n++] = b; continue; }
    // hết chỗ: nhập vào hình chữ nhật cuối (đẩy dư còn hơn thiếu)
    DPRect& p = out[n - 1];
    const int ux0 = p.x < b.x ? p.x : b.x, uy0 = p.y < b.y ? p.y : b.y;
    const int ux1 = (p.x + p.w > b.x + b.w) ? p.x + p.w : b.x + b.w, uy1 = (p.y + p.h > b.y + b.h) ? p.y + p.h : b.y + b.h;
    p = {(int16_t)ux0, (int16_t)uy0, (int16_t)(ux1 - ux0), (int16_t)(uy1 - uy0)};
  }
  return n;
}

// Ước lượng nhanh % ô khác nhau trong region (chỉ so hàng đầu của mỗi ô → rẻ gấp ~8 lần dpDiff). Dùng để quyết định có nên so/chép bóng không:
// khi gần như cả vùng đổi (chuyển trang) thì so + chép bóng (~40 ms trên PSRAM) tốn hơn phần SPI tiết kiệm được.
inline int dpChangedPercent(const uint16_t* cur, const uint16_t* shadow, int stride, DPRect region) {
  int total = 0, changed = 0;
  const int x1 = region.x + region.w, y1 = region.y + region.h;
  for (int by = region.y; by < y1; by += DP_TILE_H) {
    for (int tx = region.x; tx < x1; tx += DP_TILE_W) {
      const int tw = (tx + DP_TILE_W <= x1) ? DP_TILE_W : (x1 - tx);
      const size_t off = (size_t)by * stride + tx;
      total++;
      if (memcmp(cur + off, shadow + off, (size_t)tw * 2) != 0) changed++;
    }
  }
  return total ? changed * 100 / total : 0;
}

// Chép vùng r từ cur sang shadow (sau khi đã đẩy vùng đó ra panel).
inline void dpCommit(const uint16_t* cur, uint16_t* shadow, int stride, DPRect r) {
  for (int y = r.y; y < r.y + r.h; y++) memcpy(shadow + (size_t)y * stride + r.x, cur + (size_t)y * stride + r.x, (size_t)r.w * 2);
}

}  // namespace ui
