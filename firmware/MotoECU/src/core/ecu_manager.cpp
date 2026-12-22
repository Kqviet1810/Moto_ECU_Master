#include "ecu_manager.h"
#include <math.h>

namespace moto {

bool EcuManager::connect(const ProbeConfig& cfgIn) {
  ProbeConfig cfg = cfgIn;
  cfg.cancel = &EcuManager::cancelThunk;
  cfg.progress = &EcuManager::progressThunk;
  cfg.user = this;
  cancel_ = false;
  calState_ = 0;
  cal_.reset();
  attemptMax_ = cfg.maxAttempts > 72 ? 72 : cfg.maxAttempts;   // ma trận 8 lượt × 3 biến thể × 3 timing
  state_ = ES_PROBING;
  reg_ = SignalRegistry();
  prober_.run(cfg, rep_);
  if (rep_.result != PR_OK || !rep_.connected) {
    state_ = ES_FAILED;
    notify();
    return false;
  }
  reg_.connected = true;
  reg_.layoutUsable = (rep_.score.best != 0 && rep_.score.verdict != VERDICT_NONE);
  reg_.layoutConfident = (rep_.score.verdict == VERDICT_CONFIDENT);
  reg_.layoutId = reg_.layoutUsable ? rep_.score.best->id : "";
  reg_.dtcCount = rep_.dtcCurrent.count;
  reg_.dtcCur = rep_.dtcCurrent;
  reg_.dtcSto = rep_.dtcStored;
  state_ = ES_CONNECTED;
  failStreak_ = 0;
  buildAuxList();
  refreshDtc();   // đọc đủ mọi trang mã lỗi ngay khi nối được (thường chỉ 2 lệnh khi xe không có lỗi)
  // Đưa khung cuối của lượt dò vào registry để giao diện có số liệu ngay (chỉ khi bố cục dùng được).
  if (reg_.layoutUsable && rep_.decoded.layout) {
    for (int i = 0; i < SGN_COUNT; i++) {
      reg_.s[i] = rep_.decoded.s[i];
      if (!reg_.layoutConfident && reg_.s[i].conf > CONF_CANDIDATE) reg_.s[i].conf = CONF_CANDIDATE;
      reg_.stampMs[i] = rep_.endMs;
    }
  }
  notify();
  return true;
}

void EcuManager::disconnect() {
  state_ = ES_IDLE;
  reg_ = SignalRegistry();
  rep_.reset();
  calState_ = 0;
  cal_.reset();
  notify();
}

void EcuManager::applyFrame(const honda::TableReading& tr, uint32_t now) {
  reg_.lastRawLen = tr.len < sizeof(reg_.lastRaw) ? tr.len : (uint8_t)sizeof(reg_.lastRaw);
  memcpy(reg_.lastRaw, tr.data, reg_.lastRawLen);
  DecodedSet ds;
  bool ok = false;
  if (reg_.layoutUsable) ok = decodeTable(*rep_.score.best, tr.data, tr.len, ds);
  if (ok) {
    for (int i = 0; i < SGN_COUNT; i++) {
      if (!ds.s[i].conf && !ds.s[i].valid) continue;  // trường không có trong bố cục
      reg_.s[i] = ds.s[i];
      if (!reg_.layoutConfident && reg_.s[i].conf > CONF_CANDIDATE) reg_.s[i].conf = CONF_CANDIDATE;
      reg_.stampMs[i] = now;
    }
  }
  if (calState_ == 1) {
    float ctl = NAN;
    if (ok && reg_.s[SGN_RPM].valid) ctl = reg_.s[SGN_RPM].v;
    else if (tr.len >= 2) ctl = (float)(tr.data[0] * 256 + tr.data[1]);   // RPM = d0..d1 ở mọi họ ECU đã biết
    cal_.add(tr.data, tr.len, ctl);
  }
  reg_.frames++;
}

Status EcuManager::poll() {
  if (state_ == ES_IDLE || state_ == ES_PROBING || state_ == ES_FAILED) return ST_NOT_CONNECTED;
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
      notify();
    }
    return ST_NOT_CONNECTED;
  }

  if (rep_.primaryTable == 0) return ST_NOT_CONNECTED;  // không có bảng dữ liệu nào để đọc
  honda::TableReading tr;
  Status st = sess_.readTable(rep_.primaryTable, tr);
  if (st == ST_OK && tr.state == TBL_DATA) {
    applyFrame(tr, now);
    failStreak_ = 0;
    pollAux();
    return ST_OK;
  }
  if (++failStreak_ >= 3) {
    state_ = ES_LOST;
    reg_.connected = false;
    if (calState_ == 1) { calState_ = 2; calEndMs_ = now; }
    notify();
  }
  return st == ST_OK ? ST_BAD_FORMAT : st;
}

static const uint8_t kDtcPages = 11;   // ECU trả đủ 11 trang cho mỗi loại (đã thấy trên Air Blade 2023 và K2CF)

// Đọc lần lượt các trang của một loại mã lỗi; dừng ở trang đầu tiên không có mã (mã được xếp liên tục từ trang 1).
Status EcuManager::readDtcAll(uint8_t svc, DtcList& out, honda::DtcPage& first) {
  out = DtcList();
  for (uint8_t pg = 1; pg <= kDtcPages; pg++) {
    honda::DtcPage p;
    Status s = sess_.readDtc(svc, pg, p);
    if (s != ST_OK) return pg == 1 ? s : ST_OK;   // trang sau không đọc được: giữ phần đã có
    if (pg == 1) first = p;
    if (p.count == 0) break;
    for (uint8_t i = 0; i < p.count && i < 3; i++) out.add(p.main[i], p.sub[i]);
  }
  return ST_OK;
}

Status EcuManager::refreshDtc() {
  if (state_ != ES_CONNECTED) return ST_NOT_CONNECTED;
  honda::DtcPage p;
  DtcList cur;
  Status s = readDtcAll(honda::SVC_DTC_CURRENT, cur, p);
  if (s == ST_OK) { reg_.dtcCur = p; reg_.dtcCurL = cur; reg_.dtcCount = cur.n; }
  honda::DtcPage q;
  DtcList sto;
  Status s2 = readDtcAll(honda::SVC_DTC_STORED, sto, q);
  if (s2 == ST_OK) { reg_.dtcSto = q; reg_.dtcStoL = sto; }
  rep_.dtcRead = rep_.dtcRead || s == ST_OK || s2 == ST_OK;
  return s != ST_OK ? s : s2;
}

void EcuManager::buildAuxList() {
  nAux_ = 0;
  auxNext_ = 0;
  reg_.nAux = 0;
  for (int id = 1; id < 256 && nAux_ < kRegAux; id++) {
    if (id == rep_.primaryTable || rep_.tables[id].state != TBL_DATA) continue;
    auxId_[nAux_] = (uint8_t)id;
    auxFail_[nAux_] = 0;
    reg_.aux[nAux_].id = (uint8_t)id;
    reg_.aux[nAux_].len = 0;
    nAux_++;
  }
  reg_.nAux = nAux_;
}

// Mỗi vòng hỏi thêm MỘT bảng phụ (luân phiên). Lỗi bảng phụ không tính vào failStreak_ (không làm rớt phiên);
// bảng im lặng 5 lần liên tiếp thì bỏ khỏi danh sách để không kéo chậm nhịp bảng chính.
void EcuManager::pollAux() {
  if (nAux_ == 0) return;
  uint8_t i = (uint8_t)(auxNext_ % nAux_);
  auxNext_ = (uint8_t)((i + 1) % nAux_);
  honda::TableReading tr;
  uint8_t savedRetries = sess_.cfg.retries;
  sess_.cfg.retries = 0;
  Status st = sess_.readTable(auxId_[i], tr);
  sess_.cfg.retries = savedRetries;
  if (st == ST_OK && tr.state == TBL_DATA) {
    auxFail_[i] = 0;
    for (uint8_t k = 0; k < reg_.nAux; k++) {
      if (reg_.aux[k].id != auxId_[i]) continue;
      reg_.aux[k].len = tr.len < kRegAuxBytes ? tr.len : (uint8_t)kRegAuxBytes;
      memcpy(reg_.aux[k].d, tr.data, reg_.aux[k].len);
    }
    return;
  }
  if (++auxFail_[i] >= 5) {   // bỏ bảng phụ này khỏi vòng hỏi
    for (uint8_t k = i; k + 1 < nAux_; k++) { auxId_[k] = auxId_[k + 1]; auxFail_[k] = auxFail_[k + 1]; }
    nAux_--;
    if (auxNext_ > i) auxNext_--;
  }
}

bool EcuManager::startCalibration() {
  if (state_ != ES_CONNECTED || rep_.primaryTable == 0) return false;
  cal_.reset();
  calState_ = 1;
  calStartMs_ = safe_.nowMs();
  calEndMs_ = calStartMs_;
  notify();
  return true;
}

void EcuManager::stopCalibration() {
  if (calState_ == 1) { calState_ = 2; calEndMs_ = safe_.nowMs(); notify(); }
}

void EcuManager::snapshot(EcuSnapshot& s) {
  s = EcuSnapshot();
  s.seq = ++seq_;
  s.state = state_;
  s.stage = rep_.reached;
  s.result = rep_.result;
  s.connected = reg_.connected;
  s.attempt = rep_.attemptCount;
  s.attemptMax = attemptMax_;
  s.curVariant = rep_.curVariant;
  s.curTiming = rep_.curTiming;
  s.wakeVariant = rep_.wakeVariant;
  s.timing = rep_.timingIdx;
  s.echoKnown = rep_.echoKnown;
  s.echoSeen = rep_.echoSeen;
  s.ecmValid = rep_.ecmLen >= 5;
  if (s.ecmValid) memcpy(s.ecmId, rep_.ecmId, 5);
  s.ecmLabel = rep_.ecmEntry ? rep_.ecmEntry->label : "";
  s.profileId = rep_.profile ? rep_.profile->id : "";
  s.sweep = rep_.sweepMode;
  s.sweepAborted = rep_.sweepAborted;
  s.nData = rep_.nData; s.nEmpty = rep_.nEmpty; s.nSilent = rep_.nSilent; s.nBad = rep_.nBad;
  s.tblDone = rep_.tblDone; s.tblTotal = rep_.tblTotal;
  for (int i = 0; i < 256 && s.nList < kSnapTables; i++) {
    if (rep_.tables[i].state == TBL_DATA) {
      s.listId[s.nList] = (uint8_t)i;
      s.listLen[s.nList] = rep_.tables[i].len;
      s.nList++;
    }
  }
  s.verdict = rep_.score.verdict;
  s.layoutUsable = reg_.layoutUsable;
  {
    if (reg_.layoutUsable)
      for (int i = 0; i < SGN_COUNT; i++) {
        if (!reg_.s[i].valid) continue;
        if (reg_.s[i].conf == CONF_CONFIRMED) s.sigConfirmed++; else s.sigCandidate++;
      }
  }
  s.layoutId = reg_.layoutUsable ? reg_.layoutId : "";
  s.primaryTable = rep_.primaryTable;
  s.framesScored = rep_.frames.count;
  s.nRank = rep_.score.n < kSnapRank ? rep_.score.n : kSnapRank;
  for (uint8_t i = 0; i < s.nRank; i++) {
    s.rank[i].id = rep_.score.ranked[i].layout ? rep_.score.ranked[i].layout->id : "";
    s.rank[i].score = (int16_t)rep_.score.ranked[i].score;
    s.rank[i].viol = rep_.score.ranked[i].violations;
  }
  s.dtcRead = rep_.dtcRead;
  s.nDtcCur = reg_.dtcCurL.n < kSnapDtc ? reg_.dtcCurL.n : kSnapDtc;
  s.nDtcSto = reg_.dtcStoL.n < kSnapDtc ? reg_.dtcStoL.n : kSnapDtc;
  for (uint8_t i = 0; i < s.nDtcCur; i++) { s.dtcCur[i][0] = reg_.dtcCurL.c[i][0]; s.dtcCur[i][1] = reg_.dtcCurL.c[i][1]; }
  for (uint8_t i = 0; i < s.nDtcSto; i++) { s.dtcSto[i][0] = reg_.dtcStoL.c[i][0]; s.dtcSto[i][1] = reg_.dtcStoL.c[i][1]; }
  s.nAux = reg_.nAux < kSnapAux ? reg_.nAux : kSnapAux;
  for (uint8_t i = 0; i < s.nAux; i++) {
    s.auxId[i] = reg_.aux[i].id;
    s.auxLen[i] = reg_.aux[i].len < kSnapAuxBytes ? reg_.aux[i].len : kSnapAuxBytes;
    memcpy(s.auxData[i], reg_.aux[i].d, s.auxLen[i]);
  }
  s.framesRx = reg_.frames;
  s.reconnects = rep_.reconnects;
  s.elapsedMs = (state_ == ES_PROBING) ? (safe_.nowMs() - rep_.startMs) : (rep_.endMs - rep_.startMs);
  s.calState = calState_;
  s.calFrames = cal_.count();
  s.calMs = (calState_ == 1 ? safe_.nowMs() : calEndMs_) - calStartMs_;
  if (calState_ != 0) {
    static ByteReport br;   // tĩnh: ~0.6 KB, tránh stack (luồng ECU)
    if (cal_.report(br)) {
      s.calN = br.n < kSnapCalBytes ? br.n : kSnapCalBytes;
      for (uint8_t i = 0; i < s.calN; i++) {
        s.cal[i].mn = br.st[i].minV;
        s.cal[i].mx = br.st[i].maxV;
        float c = br.st[i].corr * 100.0f;
        s.cal[i].corr100 = (int8_t)(c > 127 ? 127 : (c < -127 ? -127 : c));
        s.cal[i].cls = br.st[i].cls;
      }
    }
  }
}

}  // namespace moto
