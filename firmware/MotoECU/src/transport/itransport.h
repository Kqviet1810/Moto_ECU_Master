// itransport.h - giao diện đường K-line mà mọi lớp trên dùng. Có 3 hiện thực:
//   * KLineTransport  (M2, ESP32 + L9637D)           - phần cứng thật
//   * StdioTransport  (tools/pc_tests/dut_runner)    - nối tới bộ giả lập ECU độc lập bằng Python
//   * SimEcuTransport (src/transport/sim_ecu_transport.h) - ECU mô phỏng gọn để chạy giao diện không cần xe
// Thời gian là của transport (millis thật hoặc đồng hồ ảo) nên mô phỏng chạy nhanh và lặp lại được.
#pragma once
#include "../core/types.h"

namespace moto {

class ITransport {
 public:
  virtual ~ITransport() {}
  virtual uint32_t nowMs() = 0;
  virtual void delayMs(uint32_t ms) = 0;

  // Mức logic hiện tại của đường K qua chân RX: 1 = cao (rảnh), 0 = thấp (kẹt?), -1 = không đo được.
  virtual int lineLevel() = 0;
  // Giữ K ở mức cao (rảnh) trong ms (T_idle trước khi phát xung đánh thức).
  virtual void idleHigh(uint32_t ms) = 0;
  // Xung đánh thức vật lý: K thấp lowMs, rồi cao highMs; sau đó UART trở lại tốc độ đã cấu hình.
  virtual void wakePulse(uint32_t lowMs, uint32_t highMs) = 0;
  virtual bool configure(uint32_t baud) = 0;

  // Phát byte. Trả về số byte đã phát (0 nếu bị chặn/lỗi).
  virtual size_t write(const uint8_t* d, size_t n) = 0;
  // Đọc 1 byte, chờ tối đa timeoutMs. -1 nếu hết giờ.
  virtual int readByte(uint32_t timeoutMs) = 0;
  virtual void flushRx() = 0;
};

}  // namespace moto
