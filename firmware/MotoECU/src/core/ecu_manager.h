// ecu_manager.h - điều phối phiên: dò/kết nối → poll bảng chính → giải mã → SignalRegistry; tự nối lại khi rớt.
// Mọi lệnh đi qua SafetyTransport (danh sách lệnh chỉ đọc).
//
// Luồng: các hàm connect/poll/refreshDtc/calibration/snapshot chỉ được gọi từ MỘT luồng (tác vụ ECU). Chỉ requestCancel()
// được phép gọi từ luồng khác. Giao diện đọc EcuSnapshot do tác vụ ECU chụp và chuyển qua (xem services/ecu_task.h).
#pragma once
#include "signal_registry.h"
#include "ecu_snapshot.h"
#include "safety_policy.h"
#include "../protocol/honda/honda_session.h"
#include "../discovery/prober.h"

namespace moto {

enum EcuState : uint8_t { ES_IDLE = 0, ES_PROBING, ES_CONNECTED, ES_LOST, ES_FAILED };

class EcuManager {
 public:
  typedef void (*ChangeFn)(void*);

  explicit EcuManager(ITransport& raw)
      : safe_(raw), sess_(safe_), prober_(safe_, sess_), state_(ES_IDLE), failStreak_(0), nAux_(0), auxNext_(0), lastReconnectMs_(0),
        haveReconnect_(false), cancel_(false), listener_(0), listenerUser_(0), attemptMax_(0), seq_(0),
        calState_(0), calStartMs_(0), calEndMs_(0) {}

  // Gọi mỗi khi tiến độ dò đổi / trạng thái đổi (chạy trong luồng ECU). Dùng để chụp snapshot.
  void setListener(ChangeFn fn, void* user) { listener_ = fn; listenerUser_ = user; }
  // An toàn gọi từ luồng khác: hủy lượt dò đang chạy (bộ dò dừng ở điểm kiểm tra kế tiếp).
  void requestCancel() { cancel_ = true; }

  // Chạy bộ dò đầy đủ (chặn cho đến khi xong). Trả true nếu đã kết nối ECU.
  bool connect(const ProbeConfig& cfg);
  void disconnect();   // về ES_IDLE, xóa số liệu
  // Đọc một khung bảng chính + giải mã. Gọi mỗi 100-200 ms. Trả ST_OK nếu có dữ liệu mới.
  Status poll();
  // Đọc lại mã lỗi (hiện hành 0x74 + đã lưu 0x73): lần lượt các trang 1..kDtcPages, dừng ở trang đầu tiên không có mã.
  Status refreshDtc();

  // ---- pha 5: phân tích byte có hướng dẫn (người dùng vặn ga trong lúc chụp) ----
  bool startCalibration();            // cần đang ES_CONNECTED
  void stopCalibration();
  bool calibrating() const { return calState_ == 1; }
  bool calibrationReport(ByteReport& out) const { return cal_.report(out); }
  uint16_t calibrationFrames() const { return cal_.count(); }

  EcuState state() const { return state_; }
  const ProbeReport& report() const { return rep_; }
  const SignalRegistry& signals() const { return reg_; }
  SafetyPolicy& policy() { return safe_.policy(); }
  honda::HondaSession& session() { return sess_; }
  void snapshot(EcuSnapshot& out);

 private:
  static bool cancelThunk(void* self) { return static_cast<EcuManager*>(self)->cancel_; }
  static void progressThunk(void* self) { static_cast<EcuManager*>(self)->notify(); }
  void notify() { if (listener_) listener_(listenerUser_); }
  void applyFrame(const honda::TableReading& tr, uint32_t now);
  void buildAuxList();   // bảng có dữ liệu ở pha kiểm kê (trừ 0x00 và bảng chính) → hỏi xen kẽ mỗi vòng một bảng
  void pollAux();
  Status readDtcAll(uint8_t svc, DtcList& out, honda::DtcPage& first);

  SafetyTransport safe_;
  honda::HondaSession sess_;
  Prober prober_;
  ProbeReport rep_;
  SignalRegistry reg_;
  EcuState state_;
  uint8_t failStreak_;
  uint8_t nAux_, auxNext_;
  uint8_t auxId_[kRegAux], auxFail_[kRegAux];
  uint32_t lastReconnectMs_;
  bool haveReconnect_;
  volatile bool cancel_;
  ChangeFn listener_;
  void* listenerUser_;
  uint8_t attemptMax_;
  uint32_t seq_;
  ByteAccumulator cal_;
  uint8_t calState_;
  uint32_t calStartMs_, calEndMs_;
};

}  // namespace moto
