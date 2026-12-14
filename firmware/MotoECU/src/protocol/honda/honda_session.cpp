#include "honda_session.h"

namespace moto {
namespace honda {

int HondaSession::rd(uint32_t timeoutMs) {
  if (pending_ >= 0) {
    int b = pending_;
    pending_ = -1;
    return b;
  }
  return t_.readByte(timeoutMs);
}

// Đọc echo của đúng những byte vừa phát. Chế độ AUTO: byte đầu khác byte phát → coi là không có echo
// và giữ lại byte đó (nó là byte đầu của phản hồi).
Status HondaSession::readEcho(const uint8_t* req, size_t n) {
  if (cfg.echo == ECHO_NONE) return ST_OK;
  for (size_t i = 0; i < n; i++) {
    int b = t_.readByte(cfg.echoTimeoutMs);
    if (b < 0) {
      if (i == 0 && cfg.echo == ECHO_AUTO) {
        echoSeen_ = false; echoKnown_ = true;
        return ST_OK;
      }
      return i == 0 ? ST_NO_ECHO : ST_ECHO_MISMATCH;
    }
    if ((uint8_t)b != req[i]) {
      if (i == 0 && cfg.echo == ECHO_AUTO) {
        pending_ = b;
        echoSeen_ = false; echoKnown_ = true;
        return ST_OK;
      }
      return ST_ECHO_MISMATCH;
    }
  }
  echoSeen_ = true; echoKnown_ = true;
  return ST_OK;
}

Status HondaSession::readFrame(Frame& out) {
  out.n = 0;
  int b0 = rd(cfg.respTimeoutMs);
  if (b0 < 0) return ST_TIMEOUT;
  int b1 = rd(cfg.interByteMs);
  if (b1 < 0) return ST_TIMEOUT;
  if (b1 < 4 || (size_t)b1 > kMaxFrame) {
    // byte độ dài vô lý: xả phần còn lại rồi báo lỗi
    t_.flushRx();
    return ST_BAD_LENGTH;
  }
  out.b[0] = (uint8_t)b0;
  out.b[1] = (uint8_t)b1;
  for (int i = 2; i < b1; i++) {
    int b = rd(cfg.interByteMs);
    if (b < 0) return ST_TIMEOUT;
    out.b[i] = (uint8_t)b;
  }
  out.n = (uint8_t)b1;
  if (checksum(out.b, out.n - 1) != out.b[out.n - 1]) return ST_BAD_CHECKSUM;
  return ST_OK;
}

Status HondaSession::once(const uint8_t* req, size_t n, Frame* resp) {
  pending_ = -1;
  t_.flushRx();
  size_t w = t_.write(req, n);
  if (w != n) return ST_BLOCKED;
  txFrames_++;
  Status s = readEcho(req, n);
  if (s != ST_OK) return s;
  if (!resp) return ST_OK;
  return readFrame(*resp);
}

Status HondaSession::sendOnly(const uint8_t* req, size_t n) { return once(req, n, 0); }

Status HondaSession::request(const uint8_t* req, size_t n, Frame& resp) {
  Status s = ST_TIMEOUT;
  for (int attempt = 0; attempt <= cfg.retries; attempt++) {
    s = once(req, n, &resp);
    if (s == ST_OK || s == ST_BLOCKED) return s;
    // Echo sai: nghi dây/đường K; thử lại một lần rồi dừng, không đập liên tục.
    if (s == ST_ECHO_MISMATCH || s == ST_NO_ECHO) {
      if (attempt >= 1) return s;
    }
    t_.delayMs(30);  // nghỉ chút cho ECU xong khung (và để tránh phát dồn)
  }
  return s;
}

Status HondaSession::wake(const WakeVariant& v, uint32_t idleMs, uint32_t lowMs, uint32_t highMs, bool* gotReply) {
  if (gotReply) *gotReply = false;
  pending_ = -1;
  t_.idleHigh(idleMs);
  t_.wakePulse(lowMs, highMs);
  t_.flushRx();
  if (v.frameLen == 0) {
    t_.delayMs(50);
    return ST_OK;
  }
  Status s = sendOnly(v.frame, v.frameLen);
  if (s != ST_OK) return s;
  if (v.replyLen > 0) {
    Frame f;
    Status r = readFrame(f);
    if (r == ST_OK && f.n == v.replyLen && memcmp(f.b, v.reply, v.replyLen) == 0) {
      if (gotReply) *gotReply = true;
    }
    // Không có phản hồi wake vẫn thử init (một số ECU chỉ cần khung wake đúng): kết luận do init quyết định.
    t_.delayMs(50);
  } else {
    t_.delayMs(200);  // biến thể B: im lặng 200 ms
  }
  return ST_OK;
}

Status HondaSession::init() {
  uint8_t req[8];
  size_t n = buildInit(req, sizeof(req));
  Frame f;
  Status s = request(req, n, f);
  if (s != ST_OK) return s;
  RespView v;
  if (!classify(f.b, f.n, v)) return ST_BAD_FORMAT;
  return v.kind == RK_INIT_OK ? ST_OK : ST_BAD_FORMAT;
}

Status HondaSession::readTable(uint8_t id, TableReading& out) {
  out = TableReading();
  out.id = id;
  uint8_t req[8];
  size_t n = buildReadTable(req, sizeof(req), id);
  Frame f;
  Status s = request(req, n, f);
  if (s == ST_TIMEOUT) { out.state = TBL_SILENT; return s; }
  if (s != ST_OK) { out.state = TBL_BAD; return s; }
  RespView v;
  if (!classify(f.b, f.n, v) || v.svc != SVC_READ_TABLE || v.table != id) {
    out.state = TBL_BAD;
    return ST_BAD_FORMAT;
  }
  if (v.kind == RK_TABLE_EMPTY) { out.state = TBL_EMPTY; return ST_OK; }
  if (v.kind == RK_TABLE_DATA && v.dataLen <= kMaxData) {
    out.state = TBL_DATA;
    out.len = (uint8_t)v.dataLen;
    memcpy(out.data, v.data, v.dataLen);
    return ST_OK;
  }
  out.state = TBL_BAD;
  return ST_BAD_FORMAT;
}

Status HondaSession::readDtc(uint8_t svc, uint8_t page, DtcPage& out) {
  uint8_t req[8];
  size_t n = buildReadDtc(req, sizeof(req), svc, page);
  if (!n) return ST_BAD_FORMAT;
  Frame f;
  Status s = request(req, n, f);
  if (s != ST_OK) return s;
  RespView v;
  if (!classify(f.b, f.n, v) || v.kind != RK_DTC || v.svc != svc) return ST_BAD_FORMAT;
  return parseDtcPage(v, out) ? ST_OK : ST_BAD_FORMAT;
}

}  // namespace honda
}  // namespace moto
