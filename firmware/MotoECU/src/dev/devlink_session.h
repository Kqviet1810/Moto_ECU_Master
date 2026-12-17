// devlink_session.h - DevLink: kênh PHÁT TRIỂN không dây (TCP) để nạp firmware, đọc và gõ console.
// Công cụ phía máy tính: tools/dev/devlink.mjs. Đặc tả: docs/13_devlink.md. Ẩn hoàn toàn bằng FEATURE_DEVLINK=0.
// C++ thuần, chạy được trên PC (tools/pc_tests/device_native.cpp).
//
// Khung: loại u8 | len u32 LE | payload[len], len ≤ 4096.
// Xác thực hai chiều bằng HMAC-SHA256 với mã bí mật của thiết bị; mã không bao giờ đi qua mạng.
// Ảnh firmware được xác thực (HMAC trên cỡ + SHA-256) và kiểm SHA-256 trước khi chuyển phân vùng khởi động.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "../link/sha256.h"

namespace moto {
namespace dev {

static const size_t kMaxPayload = 4096;
static const uint32_t kAckEvery = 65536;

enum Msg : uint8_t {
  M_HELLO = 0x01, M_AUTH = 0x02, M_AUTH_OK = 0x03, M_ERR = 0x04,
  M_INFO_REQ = 0x10, M_INFO = 0x11,
  M_INPUT = 0x20, M_LOG_SUB = 0x21, M_LOG = 0x22,
  M_TRACE_SUB = 0x23, M_TRACE = 0x24,   // luồng vết ECU (dev/trace.h): SUB 1 byte 1 = bật / 0 = tắt; TRACE = các dòng JSON
  M_ST_REQ = 0x50, M_ST_RESP = 0x51,    // truy cập thẻ nhớ (storage/storage_api.h): mỗi khung một dòng JSON {"t":"st","op":..}
  M_FLASH_BEGIN = 0x30, M_FLASH_DATA = 0x31, M_FLASH_END = 0x32, M_ACK = 0x33, M_FLASH_OK = 0x34,
  M_REBOOT = 0x40
};

class Io {
 public:
  virtual ~Io() {}
  virtual bool write(const uint8_t* d, size_t n) = 0;   // chặn tới khi ghi hết; false = đứt
};

class Target {
 public:
  virtual ~Target() {}
  virtual void random(uint8_t* out, size_t n) = 0;
  virtual const char* token() = 0;                                   // rỗng = chưa cấp → từ chối mọi kết nối
  virtual void info(char* out, size_t cap) = 0;                      // một đối tượng JSON
  virtual void input(const uint8_t* d, size_t n) = 0;                // đưa vào console như gõ trên Serial
  virtual uint32_t logOldest() = 0;
  virtual bool flashBegin(uint32_t size) = 0;
  virtual bool flashWrite(const uint8_t* d, size_t n) = 0;
  virtual bool flashCommit() = 0;
  virtual void flashAbort() = 0;
  virtual const char* flashError() = 0;
  virtual void reboot() = 0;
  // --- vết ECU và thẻ nhớ: bản không có thì giữ mặc định (từ chối) ---
  virtual bool traceSet(bool on) { (void)on; return false; }          // false = bản này không có luồng vết
  virtual size_t traceRead(uint8_t* out, size_t cap) { (void)out; (void)cap; return 0; }
  virtual bool stSubmit(const char* line) { (void)line; return false; }   // false = không có thẻ nhớ / hàng đợi đầy
  virtual int stPoll(char* out, size_t cap) { (void)out; (void)cap; return 0; }
  virtual bool stAvailable() { return false; }
};

class Session {
 public:
  // rx: bộ đệm kMaxPayload byte do bên gọi cấp (PSRAM được).
  Session(Target& t, uint8_t* rx) : t_(t), rx_(rx), io_(0) { reset(); }
  void open(Io* io);                               // gửi HELLO
  void close();                                    // hủy lượt nạp dở
  bool receive(const uint8_t* d, size_t n);        // false = phải đóng kết nối
  bool sendLog(const uint8_t* d, size_t n) { return send(M_LOG, d, n); }
  bool isOpen() const { return io_ != 0; }
  bool authed() const { return authed_; }
  bool sendTrace(const uint8_t* d, size_t n) { return send(M_TRACE, d, n); }
  bool sendSt(const char* line, size_t n) { return send(M_ST_RESP, line, n); }
  bool wantsLog() const { return authed_ && logOn_; }
  bool wantsTrace() const { return authed_ && traceOn_; }
  bool flashing() const { return flashing_; }
  uint32_t& logCursor() { return cursor_; }

 private:
  void reset();
  bool frame(uint8_t type, const uint8_t* p, size_t n);
  bool send(uint8_t type, const void* p, size_t n);
  bool error(const char* msg);
  void mac(const char* label, const uint8_t* a, size_t an, const uint8_t* b, size_t bn, uint8_t out[32]);

  Target& t_;
  uint8_t* rx_;
  Io* io_;
  uint8_t hdr_[5], nonce_[16], cnonce_[16], want_[32];
  size_t hdrN_, got_, len_;
  bool authed_, logOn_, traceOn_, flashing_;
  uint32_t cursor_, size_, off_, acked_;
  Sha256 sha_;
};

}  // namespace dev
}  // namespace moto
