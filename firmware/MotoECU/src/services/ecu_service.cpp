#include "ecu_service.h"
#include <stdio.h>

namespace moto {

EcuService::EcuService(ITransport& raw, uint8_t* logBuf, size_t logCap, const char* source, bool simulated)
    : logT_(raw, 0), log_(logBuf, logCap), mgr_(logT_), source_(source), simulated_(simulated), lock_(0), unlock_(0), pace_(0), backendFn_(0), backendUser_(0), backendPending_(0), lockUser_(0),
      paceUser_(0), pollMs_(150), onPublish_(0), publishUser_(0), chatFn_(0), chatUser_(0), prevState_(0), trace_(0), pending_(0), pubSeq_(0), logResult_(LOGR_NONE), logOk_(true) {
  logT_.setLog(&log_);
  pubLink_.clear();
  pubLink_.simulated = simulated;
  mgr_.setListener(&EcuService::progressThunk, this);
}

// ---------------------------------------------------------------- luồng giao diện ----------
void EcuService::postConnect(const ProbeConfig& cfg, uint8_t backend) {
  lock();
  cfg_ = cfg;
  backendPending_ = backend;
  pending_ = (uint8_t)((pending_ | C_CONNECT) & ~C_DISCONNECT);
  autoRetry_ = true;
  unlock();
}
void EcuService::postDisconnect() {
  lock();
  autoRetry_ = false;            // người dùng đã ngắt: không tự dò lại
  pending_ = (uint8_t)((pending_ | C_DISCONNECT) & ~C_CONNECT);
  unlock();
  mgr_.requestCancel();          // nếu đang dò: dừng sớm
}
void EcuService::postCancel() {
  lock();
  autoRetry_ = false;
  pending_ = (uint8_t)(pending_ & ~C_CONNECT);
  unlock();
  mgr_.requestCancel();
}
void EcuService::postRefreshDtc() { lock(); pending_ |= C_DTC; unlock(); }
void EcuService::postCalibration(bool start) {
  lock();
  pending_ = start ? (uint8_t)((pending_ | C_CAL_START) & ~C_CAL_STOP) : (uint8_t)((pending_ | C_CAL_STOP) & ~C_CAL_START);
  unlock();
}
void EcuService::postLog(bool toFile) { lock(); pending_ |= toFile ? C_LOG_FILE : C_LOG_SERIAL; unlock(); }

uint32_t EcuService::latest(ui::Data& d, ui::LinkInfo& l) {
  lock();
  d = pubData_;
  l = pubLink_;
  uint32_t s = pubSeq_;
  unlock();
  return s;
}
LogResult EcuService::takeLogResult() {
  lock();
  LogResult r = logResult_;
  logResult_ = LOGR_NONE;
  unlock();
  return r;
}

// ---------------------------------------------------------------- luồng ECU ----------
void EcuService::publish() {
  fillUiData(mgr_.signals(), tmpData_);
  mgr_.snapshot(tmpSnap_);
  fillLinkInfo(tmpSnap_, tmpLink_);
  tmpLink_.simulated = simulated_;
  if (trace_ && trace_->enabled()) {
    logT_.flushRxLog();   // khung RX vừa đọc xong phải vào vết TRƯỚC bản ghi giá trị giải mã của nó
    trace_->onPublish(logT_.nowMs(), tmpLink_, mgr_.signals());
  }
  lock();
  pubData_ = tmpData_;
  pubLink_ = tmpLink_;
  pubSeq_++;
  unlock();
  if (onPublish_) onPublish_(publishUser_);
  if (pace_) pace_(paceUser_);
}

void EcuService::lineThunk(void* self, const char* text) {
  EcuService* s = static_cast<EcuService*>(self);
  if (s->io_.line) s->io_.line(s->io_.user, text);
}

void EcuService::exportChat(LineFn fn, void* user) {
  logT_.flushRxLog();
  log_.exportText(fn, user);
}

void EcuService::doLog(bool toFile) {
  LogResult res = LOGR_FAILED;
  if (io_.begin && io_.line && io_.end && io_.begin(io_.user, toFile)) {
    char head[48];
    snprintf(head, sizeof head, "# source=%s", source_ ? source_ : "?");
    io_.line(io_.user, head);
    logT_.flushRxLog();
    log_.exportText(&EcuService::lineThunk, this);
    bool ok = io_.end(io_.user);
    if (ok) res = toFile ? LOGR_SAVED : LOGR_DUMPED;
  }
  lock();
  logResult_ = res;
  unlock();
}

uint32_t EcuService::step() {
  uint8_t cmd;
  ProbeConfig cfg;
  uint8_t backend;
  lock();
  cmd = pending_;
  pending_ = 0;
  cfg = cfg_;
  backend = backendPending_;
  unlock();

  const bool wasLive = (mgr_.state() == ES_CONNECTED || mgr_.state() == ES_LOST);
  if ((cmd & (C_DISCONNECT | C_CONNECT)) && wasLive && chatFn_) chatFn_(chatUser_, 2, *this);   // phiên đang nối sắp kết thúc
  if (cmd & C_DISCONNECT) { mgr_.disconnect(); }
  if (cmd & C_CONNECT) {
    if (backendFn_) {
      backendFn_(backendUser_, backend);
      simulated_ = (backend == 0);
      source_ = simulated_ ? "sim" : "kline";
    }
    log_.clear();         // đoạn chat của phiên này không lẫn với phiên trước
    logT_.mark();
    // Một lần bấm = dò đến khi nối được hoặc người dùng hủy. ECU thường chỉ nhận đánh thức sau vài chục giây kể từ lúc bật
    // khóa điện (vết 19-20/12: 15-55 s), mà trước đây dò dừng sau 18 lần (~43 s) rồi bắt người dùng bấm lại.
    // Hết một lượt (tối đa PROBE_MAX_WAKE_ATTEMPTS lần) mà ECU im lặng thì làm lượt mới ngay, không chờ ai bấm.
    for (uint32_t round = 1;; round++) {
      bool ok = mgr_.connect(cfg);    // chặn tới khi xong; tiến độ được xuất bản qua listener
      if (ok || backend != 1 || mgr_.report().result != PR_NO_RESPONSE) break;
      if (maxRounds_ && round >= maxRounds_) break;
      lock();
      bool again = autoRetry_ && pending_ == 0;   // có lệnh mới (ngắt, đổi nguồn...) thì dừng để xử lý lệnh đó
      unlock();
      if (!again) break;
    }
    if (chatFn_) chatFn_(chatUser_, 1, *this);
  }
  if (cmd & C_CAL_START) mgr_.startCalibration();
  if (cmd & C_CAL_STOP) mgr_.stopCalibration();
  if (cmd & C_DTC) mgr_.refreshDtc();
  if (cmd & C_LOG_FILE) doLog(true);
  if (cmd & C_LOG_SERIAL) doLog(false);

  bool live = (mgr_.state() == ES_CONNECTED || mgr_.state() == ES_LOST);
  if (live) mgr_.poll();
  if (chatFn_ && prevState_ == ES_CONNECTED && mgr_.state() == ES_LOST) chatFn_(chatUser_, 2, *this);   // mất tín hiệu: chụp đuôi ngay
  prevState_ = (uint8_t)mgr_.state();
  publish();
  return live ? pollMs_ : 20;
}

}  // namespace moto
