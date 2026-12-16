// console.h - console chung: chữ in ra cổng USB đồng thời được giữ trong vòng đệm để DevLink đọc qua WiFi,
// và lệnh gõ từ DevLink đi vào như gõ trên Serial. Dữ liệu giao thức web KHÔNG đi qua đây.
#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "../dev/log_ring.h"

namespace moto {

class Console : public Stream {
 public:
  void begin(unsigned long baud = 115200);   // dùng Serial mặc định (USB Serial/JTAG)
  void use(Stream* port);                    // đổi cổng (USB CDC của TinyUSB khi ở chế độ mạng/MIDI)
  Stream* port() { return port_; }

  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t* d, size_t n) override;
  int available() override;
  int read() override;
  int peek() override;
  void flush() override { if (port_) port_->flush(); }

  void inject(const uint8_t* d, size_t n);   // từ DevLink
  uint32_t logOldest();
  size_t logRead(uint32_t& cursor, uint8_t* out, size_t max);

 private:
  Stream* port_ = nullptr;
  SemaphoreHandle_t mtx_ = nullptr;
  dev::LogRing ring_;
  uint8_t in_[256];
  volatile uint16_t inHead_ = 0, inTail_ = 0;
  void lock() { if (mtx_) xSemaphoreTake(mtx_, portMAX_DELAY); }
  void unlock() { if (mtx_) xSemaphoreGive(mtx_); }
};

Console& console();

}  // namespace moto
