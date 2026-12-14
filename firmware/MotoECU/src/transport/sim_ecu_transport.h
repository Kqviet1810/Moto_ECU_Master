// sim_ecu_transport.h - ECU Honda mô phỏng GỌN, cho giao diện chạy trên board chưa có xe và cho test nhanh.
// KHÔNG dùng để kiểm chứng giao thức: nó dùng chung codec với bộ đọc nên lỗi codec sẽ bị "che".
// Việc kiểm chứng độc lập nằm ở tools/ecu_sim (Python, không dùng chung dòng code nào với firmware).
// Bố cục trả về: Air Blade 2023 bảng 0x17 (số liệu động giống demoFill). Đồng hồ ảo: không ngủ thật.
#pragma once
#include <math.h>
#include "itransport.h"
#include "../protocol/honda/honda_codec.h"

namespace moto {

class SimEcuTransport : public ITransport {
 public:
  SimEcuTransport() : now_(0), qh_(0), qt_(0), awaiting_(false), session_(false), lastTx_(0), echo_(true), line_(1) {}
  void setEcho(bool e) { echo_ = e; }

  uint32_t nowMs() { return now_; }
  void delayMs(uint32_t ms) { now_ += ms; }
  int lineLevel() { return line_; }
  void idleHigh(uint32_t ms) { now_ += ms; }
  void wakePulse(uint32_t lo, uint32_t hi) {
    now_ += lo + hi;
    awaiting_ = (lo >= 50 && lo <= 90 && hi >= 100);
    session_ = false;
  }
  bool configure(uint32_t) { return true; }
  size_t write(const uint8_t* d, size_t n);
  int readByte(uint32_t timeoutMs);
  void flushRx() { qh_ = qt_ = 0; }

 private:
  void push(uint8_t b) { q_[qt_++ & 255] = b; }
  void pushFrame(const uint8_t* f, size_t n) { for (size_t i = 0; i < n; i++) push(f[i]); }
  void respond(const uint8_t* f, size_t n);
  void tableFrame(uint8_t table);

  uint32_t now_;
  uint8_t q_[256];
  uint32_t qh_, qt_;
  bool awaiting_, session_;
  uint32_t lastTx_;
  bool echo_;
  int line_;
};

inline size_t SimEcuTransport::write(const uint8_t* d, size_t n) {
  now_ += n;  // ~1 ms/byte
  if (echo_) for (size_t i = 0; i < n; i++) push(d[i]);
  respond(d, n);
  return n;
}

inline int SimEcuTransport::readByte(uint32_t timeoutMs) {
  if (qh_ == qt_) { now_ += timeoutMs; return -1; }
  now_ += 1;
  return q_[qh_++ & 255];
}

inline void SimEcuTransport::tableFrame(uint8_t table) {
  uint8_t f[40];
  if (table == 0x17) {
    float t = now_ / 1000.0f;
    float thr = 0.5f + 0.5f * sinf(t * 0.55f);
    uint16_t rpm = (uint16_t)(1650.0f + thr * thr * 6600.0f);
    uint8_t d[19] = {0};
    d[0] = rpm >> 8; d[1] = rpm & 0xFF;
    d[2] = (uint8_t)(0.5f / (5.0f / 256) + thr * 4.0f / (5.0f / 256));
    d[3] = (uint8_t)(thr * 200);
    d[4] = 0xFF; d[5] = 0xFF;
    d[6] = 0x89;
    d[7] = 30 + 40;                                  // IAT 30 °C
    d[8] = 0x34;
    d[9] = (uint8_t)(40 + 60 + 20 * (1 - expf(-t / 60.0f)));   // ECT 60..80 °C
    d[10] = (uint8_t)((13.7f - 0.3f * thr) * 10);
    d[15] = (rpm > 2200) ? (uint8_t)((rpm - 2200) * 0.0105f) : 0;
    f[0] = 0x02; f[1] = 24; f[2] = 0x71; f[3] = 0x17;
    memcpy(f + 4, d, 19);
    f[23] = honda::checksum(f, 23);
    pushFrame(f, 24);
  } else if (table == 0x00) {
    static const uint8_t id[10] = {0x01, 0x03, 0xFD, 0x11, 0x01, 0, 0, 0, 0, 0};
    f[0] = 0x02; f[1] = 15; f[2] = 0x71; f[3] = 0x00;
    memcpy(f + 4, id, 10);
    f[14] = honda::checksum(f, 14);
    pushFrame(f, 15);
  } else {
    f[0] = 0x02; f[1] = 5; f[2] = 0x71; f[3] = table;
    f[4] = honda::checksum(f, 4);
    pushFrame(f, 5);
  }
}

inline void SimEcuTransport::respond(const uint8_t* f, size_t n) {
  // Khung đánh thức (chỉ nhận sau xung hợp lệ)
  if (n == 4 && f[0] == 0xFE) {
    if (awaiting_ && f[2] == 0x72 && f[3] == 0x8C) { static const uint8_t r[4] = {0x0E, 0x04, 0x72, 0x7C}; pushFrame(r, 4); }
    return;
  }
  if (n < 5 || f[0] != honda::HDR_REQ || !honda::frameValid(f, n)) return;
  if (f[2] == honda::SVC_INIT && awaiting_) {
    static const uint8_t ok[4] = {0x02, 0x04, 0x00, 0xFA};
    session_ = true;
    awaiting_ = false;
    pushFrame(ok, 4);
    return;
  }
  if (!session_) return;
  if (f[2] == honda::SVC_READ_TABLE) {
    tableFrame(f[3]);
  } else if (f[2] == honda::SVC_DTC_CURRENT || f[2] == honda::SVC_DTC_STORED) {
    uint8_t r[12] = {0x02, 0x0C, f[2], f[3], 0, 0, 0, 0, 0, 0, 0, 0};
    r[11] = honda::checksum(r, 11);
    pushFrame(r, 12);
  }
}

}  // namespace moto
