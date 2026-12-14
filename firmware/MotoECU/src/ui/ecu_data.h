// Dữ liệu xe đưa cho giao diện + bộ mô phỏng (DEMO).
// Không phụ thuộc Arduino, để build thử được trên PC.
//
// Quy ước đơn vị bên trong: °C, km/h, kPa, V, ms, độ, rpm. Giao diện tự đổi sang °F / mph khi hiển thị.
#pragma once
#include <math.h>
#include <stdint.h>

namespace ui {

// THỨ TỰ PHẢI TRÙNG với bảng METRICS trong tools/ui_preview/gen_ui_assets.py
enum Metric : uint8_t {
  M_RPM, M_ECT, M_IAT, M_TPS, M_MAP, M_O2, M_BATT, M_SPEED, M_INJ, M_IGN, M_DTC,
  M_COUNT
};

struct Data {
  float v[M_COUNT];       // giá trị đã đổi sang đơn vị chuẩn ở trên
  bool  valid[M_COUNT];   // false → hiển thị "--"
  bool  candidate[M_COUNT]; // true → ánh xạ byte chưa được xác nhận trên xe này (UI sẽ gắn nhãn ở bản sau)
  float tpsRaw;           // điện áp thô của TPS (V) để hiệu chuẩn; NAN nếu không có
  bool  connected;        // đã nói chuyện được với ECU
  Data() { clear(); }
  void clear() {
    for (int i = 0; i < M_COUNT; i++) { v[i] = 0; valid[i] = false; candidate[i] = false; }
    tpsRaw = NAN;
    connected = false;
  }
};

// Dữ liệu mô phỏng: xe nổ máy không tải rồi vặn ga lên xuống. KHÔNG phải dữ liệu thật.
inline void demoFill(Data& d, float t) {
  float s  = 0.5f + 0.5f * sinf(t * 0.55f);                 // 0..1 chậm
  float s2 = 0.5f + 0.5f * sinf(t * 1.9f + 1.0f);           // 0..1 nhanh
  float thr = s * s * (0.75f + 0.25f * s2);                 // độ mở ga 0..1
  float rpm = 1650.0f + thr * 6600.0f + 40.0f * sinf(t * 17.0f);
  float warm = 1.0f - expf(-t / 60.0f);                     // nóng dần trong ~1 phút

  d.v[M_RPM]   = rpm;
  d.v[M_ECT]   = 38.0f + 52.0f * warm + 3.0f * thr;
  d.v[M_IAT]   = 31.0f + 6.0f * warm;
  d.v[M_TPS]   = thr * 100.0f;
  d.tpsRaw     = 0.50f + thr * 4.0f;                        // 0.5 V … 4.5 V (giả định)
  d.v[M_MAP]   = 34.0f + thr * 58.0f;
  d.v[M_O2]    = 0.45f + 0.40f * sinf(t * 3.1f);
  d.v[M_BATT]  = 13.7f + 0.25f * sinf(t * 0.7f) - 0.3f * thr;
  d.v[M_SPEED] = (rpm > 2200.0f) ? (rpm - 2200.0f) * 0.0105f : 0.0f;
  d.v[M_INJ]   = 1.4f + thr * 3.4f;
  d.v[M_IGN]   = 10.0f + (rpm / 8000.0f) * 24.0f;
  d.v[M_DTC]   = 0;
  for (int i = 0; i < M_COUNT; i++) d.valid[i] = true;
  d.connected = true;
}

}  // namespace ui
