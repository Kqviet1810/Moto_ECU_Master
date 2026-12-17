// recorder.h - tự động ghi mỗi phiên ECU vào Store: bắt đầu khi bắt đầu dò, lấy mẫu 1 Hz khi đã nối, kết thúc khi ngắt / lỗi.
// C++ thuần. Chia hai luồng:
//   * luồng ECU: chỉ gọi hook() (qua EcuService::setChatHook) để chụp "đoạn chat" hex vào bộ đệm;
//   * luồng loop() (cùng luồng màn hình, nên không tranh bus SPI với LCD): gọi tick() mỗi khung hình, toàn bộ việc ghi thẻ nằm ở đây.
#pragma once
#include "../services/ecu_service.h"
#include "../ui/ecu_data.h"
#include "store.h"

namespace moto {
namespace store {

class Recorder {
 public:
  enum Phase : uint8_t { PH_PROBE_END = 1, PH_SESSION_END = 2 };

  // headBuf / tailBuf do người gọi cấp (nên ở PSRAM): đầu = lúc dò, đuôi = cuối phiên.
  Recorder(Store& st, char* headBuf, size_t headCap, char* tailBuf, size_t tailCap);
  void setVersions(const char* fw, const char* decoder);
  void setRecordSim(bool on) { recordSim_ = on; }
  bool recordSim() const { return recordSim_; }
  void setContext(uint16_t hintYear, bool realKline) { hintYear_ = hintYear; realKline_ = realKline; }
  void setClock(uint32_t unix) { clockUnix_ = unix; }       // 0 = chưa biết giờ thật

  // Luồng ECU: gắn vào EcuService::setChatHook(&Recorder::hook, this).
  static void hook(void* self, uint8_t phase, EcuService& svc);

  // Luồng loop(): gọi mỗi khung hình. vbatMv = điện áp pin hiện tại (0 nếu không biết).
  void tick(uint32_t nowMs, const ui::LinkInfo& L, const ui::Data& D, uint16_t vbatMv);

  bool recording() const { return active_; }
  uint32_t savedCount() const { return saved_; }
  uint32_t lastSavedSeq() const { return lastSeq_; }
  bool lastSaveFailed() const { return lastFail_; }
  static const char* csvHeader();

 private:
  struct Buf {
    char* d;
    size_t cap;
    volatile size_t len;
    volatile uint8_t state;   // 0 trống, 1 đang ghi, 2 sẵn sàng đọc
    bool tail;                // đuôi: tràn thì bỏ phần cũ; đầu: tràn thì bỏ phần mới
    Buf() : d(0), cap(0), len(0), state(0), tail(false) {}
  };
  static void sinkLine(void* user, const char* line);
  void finish(uint32_t nowMs, const char* result);
  void fill(SessionSummary& s, uint32_t nowMs) const;

  Store& st_;
  Buf head_, tail_;
  char fw_[16], dec_[16];
  bool recordSim_;
  uint16_t hintYear_;
  bool realKline_;
  uint32_t clockUnix_;
  // phiên đang ghi
  bool active_;
  Session s_;
  uint32_t startMs_, firstDoneMs_, lastSampleMs_, lostSince_;
  bool everConnected_, sawSim_;
  ui::LinkInfo last_;
  uint16_t vbat0_;
  uint32_t saved_, lastSeq_;
  bool lastFail_;
};

}  // namespace store
}  // namespace moto
