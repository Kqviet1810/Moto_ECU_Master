// frame_log.h - nhật ký thô trên dây K (TX / RX / xung đánh thức) dạng vòng, và bộ bọc ITransport để ghi.
// Mục đích: mang log từ xe thật về PC, phát lại bằng tools/ecu_sim/replay_log.py để chỉnh bố cục mà không cần xe.
// Đặt DƯỚI SafetyTransport (ghi đúng những gì thật sự ra/vào dây; lệnh bị chặn không bao giờ xuất hiện).
//
// Định dạng văn bản (một dòng/sự kiện):   <t_ms> TX|RX <hex...>   |   <t_ms> PULSE <low_ms> <high_ms>   |   <t_ms> MARK
#pragma once
#include "itransport.h"

namespace moto {

class FrameLog {
 public:
  enum Kind : uint8_t { K_TX = 1, K_RX = 2, K_PULSE = 3, K_MARK = 4, K_DIAG = 5 };
  static const size_t kMaxPayload = 60;

  FrameLog(uint8_t* buf, size_t cap) : b_(buf), cap_(cap), tail_(0), head_(0), used_(0), records_(0), dropped_(0), tap_(0), tapUser_(0) {}
  // Móc theo dõi: được gọi NGAY khi có bản ghi, với toàn bộ nội dung (không cắt ở kMaxPayload), cùng luồng với add().
  // Dùng cho luồng vết DevLink (dev/trace.h). Không ảnh hưởng vòng nhật ký.
  typedef void (*TapFn)(void* user, Kind kind, uint32_t tMs, const uint8_t* p, size_t n);
  void setTap(TapFn fn, void* user) { tap_ = fn; tapUser_ = user; }
  void clear() { tail_ = head_ = used_ = 0; records_ = 0; dropped_ = 0; }
  void add(Kind kind, uint32_t tMs, const uint8_t* p, size_t n);
  size_t records() const { return records_; }
  size_t bytesUsed() const { return used_; }
  uint32_t dropped() const { return dropped_; }   // số bản ghi cũ đã bị đè

  typedef void (*LineFn)(void* user, const char* line);
  // Gọi fn cho từng dòng (cũ → mới), kể cả dòng tiêu đề.
  void exportText(LineFn fn, void* user) const;

 private:
  uint8_t at(size_t i) const { return b_[(tail_ + i) % cap_]; }
  void put(uint8_t v) { b_[head_] = v; head_ = (head_ + 1) % cap_; }
  uint8_t* b_;
  size_t cap_, tail_, head_, used_, records_;
  uint32_t dropped_;
  TapFn tap_;
  void* tapUser_;
};

class LoggingTransport : public ITransport {
 public:
  LoggingTransport(ITransport& inner, FrameLog* log) : in_(inner), log_(log), rxN_(0), rxLast_(0), rxFirst_(0) {}
  void setLog(FrameLog* l) { flushRx(); log_ = l; }
  void mark() { flushRxLog(); if (log_) log_->add(FrameLog::K_MARK, in_.nowMs(), 0, 0); }

  uint32_t nowMs() { return in_.nowMs(); }
  void delayMs(uint32_t ms) { in_.delayMs(ms); }
  int lineLevel() { return in_.lineLevel(); }
  void idleHigh(uint32_t ms) { in_.idleHigh(ms); }
  void wakePulse(uint32_t lo, uint32_t hi) {
    flushRxLog();
    if (log_) {
      uint8_t p[4] = {(uint8_t)(lo & 0xFF), (uint8_t)(lo >> 8), (uint8_t)(hi & 0xFF), (uint8_t)(hi >> 8)};
      log_->add(FrameLog::K_PULSE, in_.nowMs(), p, 4);
    }
    in_.wakePulse(lo, hi);
    LineDiag d;
    if (log_ && in_.takeDiag(d)) log_->add(FrameLog::K_DIAG, in_.nowMs(), (const uint8_t*)&d, sizeof d);
  }
  bool takeDiag(LineDiag& d) { return in_.takeDiag(d); }
  bool configure(uint32_t baud) { return in_.configure(baud); }
  size_t write(const uint8_t* d, size_t n) {
    flushRxLog();
    if (log_ && n) log_->add(FrameLog::K_TX, in_.nowMs(), d, n);
    return in_.write(d, n);
  }
  int readByte(uint32_t timeoutMs) {
    int b = in_.readByte(timeoutMs);
    if (!log_) return b;
    uint32_t t = in_.nowMs();
    if (b < 0) { flushRxLog(); return b; }
    if (rxN_ > 0 && t - rxLast_ > kGapMs) flushRxLog();
    if (rxN_ == 0) rxFirst_ = t;
    if (rxN_ < FrameLog::kMaxPayload) rxBuf_[rxN_++] = (uint8_t)b;
    rxLast_ = t;
    if (rxN_ >= FrameLog::kMaxPayload) flushRxLog();
    return b;
  }
  void flushRx() { flushRxLog(); in_.flushRx(); }
  // Ghi nốt các byte RX còn đệm (gọi trước khi xuất log).
  void flushRxLog() {
    if (log_ && rxN_) log_->add(FrameLog::K_RX, rxFirst_, rxBuf_, rxN_);
    rxN_ = 0;
  }

 private:
  static const uint32_t kGapMs = 6;   // byte cách nhau >6 ms → khung mới (ở 10400 baud 1 byte ≈ 1 ms)
  ITransport& in_;
  FrameLog* log_;
  uint8_t rxBuf_[FrameLog::kMaxPayload];
  size_t rxN_;
  uint32_t rxLast_, rxFirst_;
};

}  // namespace moto
