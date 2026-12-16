// power_button.h - máy trạng thái nút nguồn SW1: giữ đủ lâu → yêu cầu tắt (mặc định phải NHẢ; chế độ shutdownOnHold thì tắt ngay).
// Không phụ thuộc Arduino (build thử được trên PC, xem tools/pc_tests).
//
// Vì sao phải đợi nhả nút: SW1 cũng giữ mạch nguồn qua diode (docs/08). Thả G37 khi nút còn bị giữ thì 3,3 V vẫn còn.
// Lần nhấn đã bật máy lên (nút còn đang giữ lúc khởi động) bị bỏ qua cho tới khi nhả.
#pragma once
#include <stdint.h>

class PowerButton {
 public:
  enum Event : uint8_t {
    NONE,
    LONG_PRESS,  // vừa giữ đủ lâu (báo một lần); nhả nút để tắt
    SHUTDOWN,    // đã nhả sau khi giữ đủ lâu → tắt nguồn
    SHORT_PRESS  // nhấn rồi nhả ngắn (hiện mã QR ghép nối)
  };

  // shutdownOnHold = true: giữ đủ holdMs là báo SHUTDOWN ngay (không cần nhả). Phần cứng vẫn chỉ mất nguồn khi nhả nút
  // (SW1 giữ mạch qua diode), nên nơi gọi phải thả G37 rồi đợi nút nhả.
  explicit PowerButton(uint32_t holdMs = 1500, uint32_t debounceMs = 40, bool shutdownOnHold = false)
      : holdMs_(holdMs), debounceMs_(debounceMs), auto_(shutdownOnHold), st_(S_BOOT), t0_(0), lastDown_(0) {}

  // Gọi thường xuyên (mỗi vòng loop). pressed = SW1 đang nhấn (G47 mức thấp).
  Event update(bool pressed, uint32_t nowMs) {
    if (pressed) lastDown_ = nowMs;
    bool released = !pressed && (uint32_t)(nowMs - lastDown_) >= debounceMs_;
    switch (st_) {
      case S_BOOT:   // nút bật máy có thể còn đang giữ
        if (released || (!pressed && lastDown_ == 0)) st_ = S_IDLE;
        break;
      case S_IDLE:
        if (pressed) { st_ = S_DOWN; t0_ = nowMs; }
        break;
      case S_DOWN:
        if (released) { st_ = S_IDLE; return SHORT_PRESS; }           // nhấn ngắn: không bao giờ tắt máy
        else if (pressed && (uint32_t)(nowMs - t0_) >= holdMs_) {
          if (auto_) { st_ = S_WAIT; return SHUTDOWN; }                // tắt ngay khi giữ đủ lâu
          st_ = S_LONG; return LONG_PRESS;
        }
        break;
      case S_LONG:
        if (released) { st_ = S_IDLE; return SHUTDOWN; }
        break;
      case S_WAIT:   // đã báo tắt: chờ nhả để không tính lần giữ này thêm lần nữa
        if (released) st_ = S_IDLE;
        break;
    }
    return NONE;
  }

  bool armed() const { return st_ == S_LONG; }   // đã giữ đủ lâu, đang đợi nhả
  void reset() { st_ = S_BOOT; lastDown_ = 0; }  // dùng khi tắt không thành công

 private:
  enum State : uint8_t { S_BOOT, S_IDLE, S_DOWN, S_LONG, S_WAIT };
  uint32_t holdMs_, debounceMs_;
  bool auto_;
  State st_;
  uint32_t t0_, lastDown_;
};
