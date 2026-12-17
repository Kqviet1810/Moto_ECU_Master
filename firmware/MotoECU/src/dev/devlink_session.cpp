#include "devlink_session.h"
#include <stdio.h>
#include <string.h>

namespace moto {
namespace dev {

static uint32_t rd32(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
// Số sau "rq": trong dòng JSON (chỉ để báo "bận" kèm đúng mã yêu cầu; không cần bộ đọc JSON đầy đủ, hwtest không có link/).
static long findRq(const char* s) {
  const char* p = strstr(s, "\"rq\":");
  if (!p) return 0;
  p += 5;
  long v = 0;
  while (*p >= '0' && *p <= '9' && v < 100000000L) v = v * 10 + (*p++ - '0');
  return v;
}
static void wr32(uint8_t* p, uint32_t v) {
  p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

void Session::reset() {
  hdrN_ = got_ = len_ = 0;
  authed_ = logOn_ = traceOn_ = flashing_ = false;
  cursor_ = size_ = off_ = acked_ = 0;
}

void Session::open(Io* io) {
  close();
  io_ = io;
  t_.random(nonce_, sizeof nonce_);
  uint8_t p[17];
  memcpy(p, nonce_, 16);
  p[16] = 1;   // phiên bản DevLink
  send(M_HELLO, p, sizeof p);
}

void Session::close() {
  if (flashing_) t_.flashAbort();
  if (traceOn_) t_.traceSet(false);   // không để vết chạy khi không còn ai đọc
  io_ = 0;
  reset();
}

bool Session::send(uint8_t type, const void* p, size_t n) {
  if (!io_) return false;
  uint8_t h[5];
  h[0] = type;
  wr32(h + 1, (uint32_t)n);
  return io_->write(h, 5) && (!n || io_->write((const uint8_t*)p, n));
}

bool Session::error(const char* msg) {
  send(M_ERR, msg, strlen(msg));
  return true;
}

void Session::mac(const char* label, const uint8_t* a, size_t an, const uint8_t* b, size_t bn, uint8_t out[32]) {
  Hmac256 h;
  h.init(t_.token(), strlen(t_.token()));
  h.update(label, strlen(label));
  h.update(a, an);
  h.update(b, bn);
  h.final(out);
}

bool Session::receive(const uint8_t* d, size_t n) {
  while (n && io_) {
    if (hdrN_ < 5) {
      hdr_[hdrN_++] = *d++;
      n--;
      if (hdrN_ < 5) continue;
      len_ = rd32(hdr_ + 1);
      got_ = 0;
      if (len_ > kMaxPayload || (!authed_ && len_ > 64)) return false;
    }
    size_t c = len_ - got_;
    if (c > n) c = n;
    memcpy(rx_ + got_, d, c);
    got_ += c;
    d += c;
    n -= c;
    if (got_ == len_) {
      hdrN_ = 0;
      if (!frame(hdr_[0], rx_, len_)) return false;
    }
  }
  return io_ != 0;
}

bool Session::frame(uint8_t type, const uint8_t* p, size_t n) {
  if (!authed_) {
    if (type != M_AUTH || n != 48 || !t_.token()[0]) return false;
    memcpy(cnonce_, p, 16);
    uint8_t m[32];
    mac("devlink-auth", nonce_, 16, cnonce_, 16, m);
    if (!constTimeEqual(m, p + 16, 32)) {
      error("Sai mã bí mật");
      return false;
    }
    authed_ = true;
    mac("devlink-ok", cnonce_, 16, nonce_, 16, m);
    return send(M_AUTH_OK, m, 32);
  }
  switch (type) {
    case M_INFO_REQ: {
      char j[640];
      j[0] = 0;
      t_.info(j, sizeof j);
      send(M_INFO, j, strlen(j));
      return true;
    }
    case M_INPUT:
      t_.input(p, n);
      return true;
    case M_LOG_SUB:
      logOn_ = true;
      cursor_ = t_.logOldest();   // gửi cả phần log còn giữ
      return true;
    case M_TRACE_SUB: {
      bool on = n >= 1 && p[0] != 0;
      if (on && !t_.traceSet(true)) return error("Bản firmware này không có luồng vết");
      if (!on) t_.traceSet(false);
      traceOn_ = on;
      return true;
    }
    case M_ST_REQ: {
      char line[256];
      if (n == 0 || n >= sizeof line) return error("Yêu cầu thẻ nhớ sai cỡ");
      memcpy(line, p, n);
      line[n] = 0;
      if (!t_.stAvailable()) return error("Thiết bị không có bộ nhớ lưu trữ");
      if (!t_.stSubmit(line)) {
        char e[96];
        int m = snprintf(e, sizeof e, "{\"t\":\"st\",\"rq\":%ld,\"ok\":false,\"err\":\"busy\"}", findRq(line));
        send(M_ST_RESP, e, (size_t)m);
      }
      return true;
    }
    case M_FLASH_BEGIN: {
      if (n != 68) return error("Gói bắt đầu nạp sai cỡ");
      if (flashing_) {
        t_.flashAbort();
        flashing_ = false;
      }
      uint8_t m[32], ctx[32];
      memcpy(ctx, nonce_, 16);
      memcpy(ctx + 16, cnonce_, 16);
      mac("devlink-fw", ctx, 32, p, 36, m);
      if (!constTimeEqual(m, p + 36, 32)) return error("Chữ ký ảnh firmware sai");
      size_ = rd32(p);
      memcpy(want_, p + 4, 32);
      if (!size_ || !t_.flashBegin(size_)) return error(t_.flashError());
      flashing_ = true;
      off_ = acked_ = 0;
      sha_.reset();
      uint8_t a[4] = {0, 0, 0, 0};
      send(M_ACK, a, 4);
      return true;
    }
    case M_FLASH_DATA: {
      if (!flashing_) return error("Chưa bắt đầu nạp");
      if (n > size_ - off_ || !t_.flashWrite(p, n)) {
        t_.flashAbort();
        flashing_ = false;
        return error(t_.flashError());
      }
      sha_.update(p, n);
      off_ += (uint32_t)n;
      if (off_ - acked_ >= kAckEvery || off_ == size_) {
        acked_ = off_;
        uint8_t a[4];
        wr32(a, off_);
        send(M_ACK, a, 4);
      }
      return true;
    }
    case M_FLASH_END: {
      if (!flashing_) return error("Chưa bắt đầu nạp");
      flashing_ = false;
      uint8_t got[32];
      sha_.final(got);
      if (off_ != size_ || !constTimeEqual(got, want_, 32)) {
        t_.flashAbort();
        return error("Ảnh nhận được không khớp (thiếu hoặc hỏng)");
      }
      if (!t_.flashCommit()) return error(t_.flashError());
      send(M_FLASH_OK, "", 0);
      return true;
    }
    case M_REBOOT:
      t_.reboot();
      return true;
    default:
      return true;   // loại lạ: bỏ qua
  }
}

}  // namespace dev
}  // namespace moto
