#include "ecu_manager.h"

namespace moto {

bool EcuManager::connect(const ProbeConfig& cfg) {
  state_ = ES_PROBING;
  reg_ = SignalRegistry();
  prober_.run(cfg, rep_);
  if (rep_.result != PR_OK || !rep_.connected) {
    state_ = ES_LOST;
    return false;
  }
  reg_.connected = true;
  reg_.layoutConfident = (rep_.score.verdict == VERDICT_CONFIDENT);
  reg_.layoutId = rep_.score.best ? rep_.score.best->id : "";
  reg_.dtcCount = rep_.dtcCurrent.count;
  state_ = ES_CONNECTED;
  failStreak_ = 0;
  // Đưa khung cuối của lượt dò vào registry để giao diện có số liệu ngay.
  if (rep_.score.best && rep_.decoded.layout) {
    for (int i = 0; i < SGN_COUNT; i++) {
      reg_.s[i] = rep_.decoded.s[i];
      if (!reg_.layoutConfident && reg_.s[i].conf > CONF_CANDIDATE) reg_.s[i].conf = CONF_CANDIDATE;
      reg_.stampMs[i] = rep_.endMs;
    }
  }
  return true;
}

Status EcuManager::poll() {
  if (state_ == ES_IDLE || state_ == ES_PROBING) return ST_NOT_CONNECTED;
  uint32_t now = safe_.nowMs();

  if (state_ == ES_LOST) {
    // Thử nối lại không quá một lần mỗi PROBE_MIN_GAP_MS; dùng đúng tổ hợp đã thành công.
    if (!rep_.connected) return ST_NOT_CONNECTED;
    if (haveReconnect_ && now - lastReconnectMs_ < PROBE_MIN_GAP_MS) return ST_NOT_CONNECTED;
    haveReconnect_ = true;
    lastReconnectMs_ = now;
    if (prober_.reconnect(rep_)) {
      state_ = ES_CONNECTED;
      reg_.connected = true;
      failStreak_ = 0;
    }
    return ST_NOT_CONNECTED;
  }

  if (!rep_.score.best || rep_.primaryTable == 0) return ST_NOT_CONNECTED;  // chưa có bố cục để giải mã
  honda::TableReading tr;
  Status st = sess_.readTable(rep_.primaryTable, tr);
  if (st == ST_OK && tr.state == TBL_DATA) {
    DecodedSet ds;
    if (decodeTable(*rep_.score.best, tr.data, tr.len, ds)) {
      for (int i = 0; i < SGN_COUNT; i++) {
        if (!ds.s[i].conf && !ds.s[i].valid) continue;  // trường không có trong bố cục
        reg_.s[i] = ds.s[i];
        if (!reg_.layoutConfident && reg_.s[i].conf > CONF_CANDIDATE) reg_.s[i].conf = CONF_CANDIDATE;
        reg_.stampMs[i] = now;
      }
      reg_.frames++;
      failStreak_ = 0;
      return ST_OK;
    }
  }
  if (++failStreak_ >= 3) {
    state_ = ES_LOST;
    reg_.connected = false;
  }
  return st == ST_OK ? ST_BAD_FORMAT : st;
}

Status EcuManager::refreshDtc() {
  if (state_ != ES_CONNECTED) return ST_NOT_CONNECTED;
  honda::DtcPage p;
  Status s = sess_.readDtc(honda::SVC_DTC_CURRENT, 1, p);
  if (s == ST_OK) reg_.dtcCount = p.count;
  return s;
}

}  // namespace moto
