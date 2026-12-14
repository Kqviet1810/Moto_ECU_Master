// honda_session.h - một phiên K-line Honda: phát khung, xử lý ECHO, đọc khung phản hồi có timeout, thử lại.
// Không biết GPIO, không biết đơn vị vật lý (đó là việc của decode/).
#pragma once
#include "honda_codec.h"
#include "../../transport/itransport.h"

namespace moto {
namespace honda {

enum EchoMode : uint8_t {
  ECHO_AUTO = 0,    // tự học: thấy byte đầu trùng byte vừa phát → có echo
  ECHO_EXPECT = 1,  // bắt buộc phải có echo (L9637D thật luôn có)
  ECHO_NONE = 2     // bỏ qua echo
};

struct SessionConfig {
  uint32_t respTimeoutMs;   // chờ byte đầu của phản hồi
  uint32_t interByteMs;     // chờ giữa các byte trong 1 khung
  uint32_t echoTimeoutMs;   // chờ mỗi byte echo
  uint8_t retries;          // số lần thử lại khi timeout/checksum sai
  EchoMode echo;
  SessionConfig() : respTimeoutMs(150), interByteMs(25), echoTimeoutMs(40), retries(2), echo(ECHO_AUTO) {}
};

enum TableState : uint8_t { TBL_UNKNOWN = 0, TBL_DATA, TBL_EMPTY, TBL_SILENT, TBL_BAD };

struct TableReading {
  TableState state;
  uint8_t id;
  uint8_t len;
  uint8_t data[kMaxData];
  TableReading() : state(TBL_UNKNOWN), id(0), len(0) { memset(data, 0, sizeof(data)); }
};

class HondaSession {
 public:
  explicit HondaSession(ITransport& t) : t_(t), pending_(-1), echoSeen_(false), echoKnown_(false), txFrames_(0) {}
  SessionConfig cfg;

  // Gửi 1 khung rồi đọc 1 khung phản hồi hợp lệ (đã bỏ echo). Có thử lại theo cfg.retries.
  Status request(const uint8_t* req, size_t n, Frame& resp);
  // Gửi 1 khung, chỉ đọc echo (không chờ phản hồi).
  Status sendOnly(const uint8_t* req, size_t n);

  // idle → xung → khung wake → (đọc phản hồi wake nếu biến thể có) → chờ ổn định. Chưa gửi init.
  Status wake(const WakeVariant& v, uint32_t idleMs, uint32_t lowMs, uint32_t highMs, bool* gotReply);
  Status init();                                              // 72 05 00 F0 99 → 02 04 00 FA
  Status readTable(uint8_t id, TableReading& out);            // DATA hoặc EMPTY → ST_OK; im lặng → ST_TIMEOUT
  Status readDtc(uint8_t svc, uint8_t page, DtcPage& out);

  bool echoKnown() const { return echoKnown_; }
  bool echoSeen() const { return echoSeen_; }
  uint32_t txFrames() const { return txFrames_; }
  void resetEchoLearning() { echoKnown_ = false; echoSeen_ = false; }

 private:
  int rd(uint32_t timeoutMs);
  Status once(const uint8_t* req, size_t n, Frame* resp);
  Status readEcho(const uint8_t* req, size_t n);
  Status readFrame(Frame& out);

  ITransport& t_;
  int pending_;
  bool echoSeen_, echoKnown_;
  uint32_t txFrames_;
};

}  // namespace honda
}  // namespace moto
