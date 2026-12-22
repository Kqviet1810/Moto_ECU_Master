// signal_registry.h - kho giá trị tín hiệu hiện tại; giao diện và logger chỉ đọc ở đây, không gọi giao thức.
#pragma once
#include "../decode/decoder.h"
#include "../protocol/honda/honda_codec.h"

namespace moto {

static const uint8_t kRegDtc = 8;   // phải khớp kSnapDtc
static const uint8_t kRegAux = 8;   // phải khớp kSnapAux
static const uint8_t kRegAuxBytes = 32;

struct DtcList {
  uint8_t n;
  uint8_t c[kRegDtc][2];
  DtcList() : n(0) { memset(c, 0, sizeof(c)); }
  void add(uint8_t m, uint8_t s) { if (n < kRegDtc) { c[n][0] = m; c[n][1] = s; n++; } }
};
struct AuxTable {
  uint8_t id, len;
  uint8_t d[kRegAuxBytes];
};

struct SignalRegistry {
  SignalValue s[SGN_COUNT];
  uint32_t stampMs[SGN_COUNT];
  bool connected;
  bool layoutUsable;          // false (verdict NONE) → KHÔNG giải mã: không hiện số nào (tránh số rác trông như thật)
  bool layoutConfident;       // false → mọi giá trị chỉ là "ứng viên" (giao diện gắn nhãn)
  const char* layoutId;
  uint8_t dtcCount;           // số mã lỗi hiện hành đọc được (trang 1)
  honda::DtcPage dtcCur, dtcSto;
  DtcList dtcCurL, dtcStoL;   // mọi trang mã lỗi đã đọc
  uint8_t nAux;               // bảng phụ hỏi xen kẽ
  AuxTable aux[kRegAux];
  uint32_t frames;            // số khung đã nhận
  uint8_t lastRaw[kMaxData];  // payload khung bảng chính gần nhất (cho phân tích byte / hiển thị kỹ thuật)
  uint8_t lastRawLen;
  SignalRegistry() : connected(false), layoutUsable(false), layoutConfident(false), layoutId(""), dtcCount(0), nAux(0), frames(0),
                     lastRawLen(0) {
    memset(aux, 0, sizeof(aux));
    for (int i = 0; i < SGN_COUNT; i++) stampMs[i] = 0;
    memset(lastRaw, 0, sizeof(lastRaw));
  }
  void clearValues() {
    for (int i = 0; i < SGN_COUNT; i++) s[i] = SignalValue();
  }
};

}  // namespace moto
