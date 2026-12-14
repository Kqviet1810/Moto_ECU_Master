// ecu_manager.h - điều phối phiên: dò/kết nối → poll bảng chính → giải mã → SignalRegistry; tự nối lại khi rớt.
// Mọi lệnh đi qua SafetyTransport (danh sách lệnh chỉ đọc).
#pragma once
#include "signal_registry.h"
#include "safety_policy.h"
#include "../protocol/honda/honda_session.h"
#include "../discovery/prober.h"

namespace moto {

enum EcuState : uint8_t { ES_IDLE = 0, ES_PROBING, ES_CONNECTED, ES_LOST };

class EcuManager {
 public:
  explicit EcuManager(ITransport& raw)
      : safe_(raw), sess_(safe_), prober_(safe_, sess_), state_(ES_IDLE), failStreak_(0), lastReconnectMs_(0),
        haveReconnect_(false) {}

  // Chạy bộ dò đầy đủ (chặn cho đến khi xong). Trả true nếu đã kết nối ECU.
  bool connect(const ProbeConfig& cfg);
  // Đọc một khung bảng chính + giải mã. Gọi mỗi 100-200 ms. Trả ST_OK nếu có dữ liệu mới.
  Status poll();
  // Đọc lại DTC trang 1 (hiện hành).
  Status refreshDtc();

  EcuState state() const { return state_; }
  const ProbeReport& report() const { return rep_; }
  const SignalRegistry& signals() const { return reg_; }
  SafetyPolicy& policy() { return safe_.policy(); }
  honda::HondaSession& session() { return sess_; }

 private:
  SafetyTransport safe_;
  honda::HondaSession sess_;
  Prober prober_;
  ProbeReport rep_;
  SignalRegistry reg_;
  EcuState state_;
  uint8_t failStreak_;
  uint32_t lastReconnectMs_;
  bool haveReconnect_;
};

}  // namespace moto
