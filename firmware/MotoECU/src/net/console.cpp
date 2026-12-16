#include "console.h"

namespace moto {

static const size_t kRingPsram = 16 * 1024;
static const size_t kRingInternal = 2 * 1024;

Console& console() {
  static Console c;
  return c;
}

void Console::begin(unsigned long baud) {
  Serial.begin(baud);
  use(&Serial);
}

void Console::use(Stream* port) {
  port_ = port;
  if (mtx_) return;
  mtx_ = xSemaphoreCreateMutex();
  uint8_t* b = (uint8_t*)ps_malloc(kRingPsram);
  size_t n = kRingPsram;
  if (!b) { b = (uint8_t*)malloc(kRingInternal); n = kRingInternal; }
  ring_.begin(b, n);
}

size_t Console::write(const uint8_t* d, size_t n) {
  lock();
  ring_.write(d, n);
  unlock();
  if (port_) port_->write(d, n);
  return n;
}

void Console::inject(const uint8_t* d, size_t n) {
  lock();
  for (size_t i = 0; i < n; i++) {
    uint16_t next = (uint16_t)((inHead_ + 1) % sizeof in_);
    if (next == inTail_) break;   // đầy: bỏ phần thừa
    in_[inHead_] = d[i];
    inHead_ = next;
  }
  unlock();
}

int Console::available() {
  int injected = (int)((inHead_ + sizeof in_ - inTail_) % sizeof in_);
  return injected + (port_ ? port_->available() : 0);
}

int Console::read() {
  if (inHead_ != inTail_) {
    lock();
    uint8_t c = in_[inTail_];
    inTail_ = (uint16_t)((inTail_ + 1) % sizeof in_);
    unlock();
    return c;
  }
  return port_ ? port_->read() : -1;
}

int Console::peek() {
  if (inHead_ != inTail_) return in_[inTail_];
  return port_ ? port_->peek() : -1;
}

uint32_t Console::logOldest() {
  lock();
  uint32_t v = ring_.oldest();
  unlock();
  return v;
}

size_t Console::logRead(uint32_t& cursor, uint8_t* out, size_t max) {
  lock();
  size_t n = ring_.read(cursor, out, max);
  unlock();
  return n;
}

}  // namespace moto
