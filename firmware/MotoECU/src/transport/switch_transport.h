// switch_transport.h - chọn nguồn ECU (0 = mô phỏng, 1 = K-line thật) mà không đổi phần còn lại của hệ thống.
// select() chỉ được gọi từ luồng ECU, TRƯỚC khi bắt đầu một phiên (EcuService làm việc này ngay trước connect).
#pragma once
#include "itransport.h"

namespace moto {

class SwitchTransport : public ITransport {
 public:
  SwitchTransport(ITransport& sim, ITransport& real) : sel_(0) { t_[0] = &sim; t_[1] = &real; }
  void select(uint8_t i) { sel_ = i ? 1 : 0; }
  uint8_t selected() const { return sel_; }

  uint32_t nowMs() { return t_[sel_]->nowMs(); }
  void delayMs(uint32_t ms) { t_[sel_]->delayMs(ms); }
  int lineLevel() { return t_[sel_]->lineLevel(); }
  void idleHigh(uint32_t ms) { t_[sel_]->idleHigh(ms); }
  void wakePulse(uint32_t lo, uint32_t hi) { t_[sel_]->wakePulse(lo, hi); }
  bool configure(uint32_t baud) { return t_[sel_]->configure(baud); }
  size_t write(const uint8_t* d, size_t n) { return t_[sel_]->write(d, n); }
  int readByte(uint32_t timeoutMs) { return t_[sel_]->readByte(timeoutMs); }
  void flushRx() { t_[sel_]->flushRx(); }
  bool takeDiag(LineDiag& d) { return t_[sel_]->takeDiag(d); }

 private:
  ITransport* t_[2];
  uint8_t sel_;
};

}  // namespace moto
