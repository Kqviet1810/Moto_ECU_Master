// kline_transport.h - ITransport thật cho ESP32-S3: UART1 (TX=IO17, RX=IO21) ↔ L9637D ↔ dây K của xe (M2).
//
// TRẠNG THÁI: đã biên dịch; CHƯA chạy trên board, CHƯA nối xe. Mọi chi tiết đánh dấu [CẦN KIỂM] phải được xác nhận ở bring-up
// (lúc bring-up) bằng kline_bench.h và logic analyzer.
//
// Chỉ được dùng từ MỘT luồng (luồng ECU). Chỉ biên dịch trong môi trường Arduino (#ifdef ARDUINO), nên bản build PC bỏ qua file này.
#pragma once
#include "itransport.h"

#ifdef ARDUINO
#include <Arduino.h>
#include "driver/uart.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "../config/board_pins.h"
#include "../config/build_flags.h"

namespace moto {

class KLineTransport : public ITransport {
 public:
  KLineTransport() : installed_(false), baud_(0), pulses_(0), rejected_(0), haveDiag_(false) { memset(&d_, 0, sizeof d_); }
  ~KLineTransport() { release(); }

  uint32_t nowMs() { return millis(); }
  void delayMs(uint32_t ms);
  int lineLevel();
  void idleHigh(uint32_t ms);
  void wakePulse(uint32_t lowMs, uint32_t highMs);
  bool configure(uint32_t baud);
  size_t write(const uint8_t* d, size_t n);
  int readByte(uint32_t timeoutMs);
  void flushRx();
  bool takeDiag(LineDiag& d) { if (!haveDiag_) return false; d = d_; haveDiag_ = false; return true; }

  void release();                       // gỡ driver UART (trả chân về GPIO)
  uint32_t pulses() const { return pulses_; }       // số xung đã phát
  uint32_t rejected() const { return rejected_; }   // số xung bị từ chối vì ngoài giới hạn an toàn
  // Giới hạn cứng của một xung: chặn lỗi lập trình giữ K thấp quá lâu. (Xung Honda thường dùng ≈ 70/120 ms.)
  static const uint32_t kMaxLowMs = 250, kMaxHighMs = 500;

 private:
  static void waitUntilUs(int64_t deadlineUs);   // chờ tới mốc µs: ngủ phần thô, chờ bận ≈ 3 ms cuối để chính xác
  bool installed_;
  uint32_t baud_, pulses_, rejected_;
  LineDiag d_;
  bool haveDiag_;
};

}  // namespace moto
#endif  // ARDUINO
