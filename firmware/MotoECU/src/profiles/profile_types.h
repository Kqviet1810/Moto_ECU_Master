// profile_types.h - mô tả DẠNG DỮ LIỆU của một họ ECU: cách đánh thức, bảng cần đọc, bố cục byte → tín hiệu.
// Quy ước offset: d[n] = byte dữ liệu thứ n NGAY SAU "02 len 71 <bảng>" (xem ECU_RESEARCH/DATA_DECODING.md).
// Mọi hệ số đều là DỮ LIỆU: sửa sau khi test thật mà không phải viết lại logic.
#pragma once
#include "../core/types.h"

namespace moto {

enum SignalId : uint8_t {
  SGN_RPM = 0,
  SGN_TPS_V,   // điện áp TPS (V) - nhất quán giữa mọi nguồn
  SGN_TPS,     // góc mở % (hệ số còn tranh cãi → hiệu chuẩn tại xe)
  SGN_ECT_V,
  SGN_ECT,     // nhiệt độ nước/động cơ °C
  SGN_EOT,     // nhiệt độ dầu °C (họ Wave)
  SGN_IAT_V,
  SGN_IAT,     // nhiệt độ khí nạp °C
  SGN_MAP_V,
  SGN_MAP,     // kPa
  SGN_VBAT,    // V
  SGN_SPEED,   // km/h
  SGN_INJ,     // ms
  SGN_IGN,     // độ BTDC
  SGN_O2,      // V
  SGN_COUNT
};
const char* signalName(SignalId s);
const char* signalUnit(SignalId s);

// Độ tin cậy của một ánh xạ byte → tín hiệu.
enum Confidence : uint8_t {
  CONF_RAW = 0,        // chưa có ánh xạ / chưa kiểm
  CONF_CANDIDATE = 1,  // lấy từ tài liệu/ họ ECU khác; chưa kiểm trên xe này
  CONF_CONFIRMED = 2   // đã đối chiếu với log/đồng hồ trên đúng xe
};

struct FieldSpec {
  SignalId sig;
  uint8_t off;       // d[off]
  uint8_t len;       // 1 hoặc 2 byte (2 = big-endian)
  float scale;       // giá trị = raw × scale + bias
  float bias;
  Confidence conf;
  bool naFF;         // raw = 0xFF (1 byte) / 0xFFFF (2 byte) nghĩa là "không có cảm biến"
};

// Byte "chữ ký": ECU luôn trả đúng giá trị này ở offset đó (ví dụ d4..d5 = FF FF của Air Blade 2023). Lệch → bố cục sai.
struct ConstByte { uint8_t off; uint8_t val; };

struct DecodeLayout {
  const char* id;     // "ab2023_t17"...
  const char* title;
  uint8_t table;      // số bảng mà bố cục này áp dụng
  uint8_t minLen;     // độ dài payload tối thiểu
  const FieldSpec* fields;
  uint8_t nFields;
  const ConstByte* consts;   // chữ ký (có thể null)
  uint8_t nConsts;
};

// Thử đánh thức: (biến thể wake, bộ timing).
struct WakeTiming { uint16_t idleMs, lowMs, highMs; };

struct EcuProfile {
  const char* id;
  const char* title;
  uint8_t wakeVariantOrder[3];   // thứ tự thử: 0=A 1=B 2=chỉ xung
  uint8_t tableProbe[16];        // các bảng kiểm kê (0 kết thúc bằng tableProbeLen)
  uint8_t tableProbeLen;
  const char* layoutIds[8];      // bố cục ứng viên theo thứ tự ưu tiên
  uint8_t layoutCount;
};

// Ánh xạ ECM ID (d[0..4] của bảng 0x00) → profile. Chưa có ID K2C nào được xác minh trên xe (cần log thật).
struct EcmIdEntry {
  uint8_t id[5];
  const char* profileId;
  const char* label;
  Confidence conf;
};

}  // namespace moto
