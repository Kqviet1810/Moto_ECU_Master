// Số đo hiệu năng hiển thị (chỉ để phát triển; hiện trong DevLink `info` → "perf"). Không tốn gì đáng kể: vài phép cộng mỗi khung.
// Cửa sổ đo = từ lần đọc `info` trước đó đến lần này.
#pragma once
#include <stdint.h>

namespace dev {
struct Perf {
  uint32_t frames = 0;       // số khung có vẽ (dirtyCount > 0)
  uint32_t renderUs = 0, renderMax = 0;
  uint32_t pushUs = 0, pushMax = 0;
  uint32_t bytes = 0;        // byte điểm ảnh đã đẩy ra panel
  uint32_t full = 0;         // số khung đẩy ≥ 25% màn hình
  uint32_t loopGapMax = 0;   // khoảng cách lớn nhất giữa hai vòng loop() (ms) — vòng chậm = cảm ứng đọc thưa
  uint32_t touchGapMax = 0;  // khoảng cách lớn nhất giữa hai lần đọc cảm ứng (ms)
};
inline Perf& perf() { static Perf p; return p; }
inline Perf perfTake() { Perf c = perf(); perf() = Perf(); return c; }
}  // namespace dev
