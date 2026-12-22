#include "prober.h"
#include "../config/build_flags.h"

namespace moto {

const char* probeResultName(ProbeResult r) {
  switch (r) {
    case PR_OK: return "OK";
    case PR_LINE_STUCK_LOW: return "LINE_STUCK_LOW";
    case PR_BUS_BUSY: return "BUS_BUSY";
    case PR_NO_RESPONSE: return "NO_RESPONSE";
    case PR_ABORTED: return "ABORTED";
    case PR_BLOCKED: return "BLOCKED";
  }
  return "?";
}
const char* probeStageName(ProbeStage s) {
  static const char* n[] = {"NONE", "PREFLIGHT", "WAKE", "IDENTIFY", "TABLES", "LAYOUT", "DONE"};
  return s <= PS_DONE ? n[s] : "?";
}

ProbeConfig::ProbeConfig()
    : hintYear(0), sweepAll(false), maxAttempts(PROBE_MAX_WAKE_ATTEMPTS), gapMs(PROBE_MIN_GAP_MS),
      sweepGapMs(SWEEP_MIN_GAP_MS), captureFrames(8), captureGapMs(100), passiveListenMs(1000),
      cancel(0), progress(0), user(0) {}

ProbeReport::ProbeReport() { reset(); }

// Đặt lại TẠI CHỖ (không tạo đối tượng tạm ~3 KB trên stack - loop() của ESP32 chỉ có 8 KB).
void ProbeReport::reset() {
  result = PR_NO_RESPONSE; reached = PS_NONE; lineLevel = -1; passiveBytes = 0; attemptCount = 0; connected = false;
  wakeVariant = 0; timingIdx = 0; echoKnown = false; echoSeen = false; ecmLen = 0; ecmEntry = 0; profile = 0;
  nData = 0; nEmpty = 0; nSilent = 0; nBad = 0; sweepAborted = false; primaryTable = 0; dtcRead = false;
  startMs = 0; endMs = 0; reconnects = 0;
  curVariant = 0; curTiming = 0; tblDone = 0; tblTotal = 0; sweepMode = false;
  score = ScoreResult(); frames.count = 0; decoded = DecodedSet(); dtcCurrent = honda::DtcPage(); dtcStored = honda::DtcPage();
  memset(attempts, 0, sizeof(attempts));
  memset(ecmId, 0, sizeof(ecmId));
  for (int i = 0; i < 256; i++) { tables[i].state = TBL_UNKNOWN; tables[i].len = 0; }
}

// ------------------------------------------------------------------------------------------------
// Pha 0
// ------------------------------------------------------------------------------------------------
bool Prober::preflight(const ProbeConfig& cfg, ProbeReport& rep) {
  rep.reached = PS_PREFLIGHT;
  notify(cfg);
  rep.lineLevel = t_.lineLevel();
  if (rep.lineLevel == 0) {
    rep.result = PR_LINE_STUCK_LOW;
    return false;
  }
  uint32_t t0 = t_.nowMs();
  while (t_.nowMs() - t0 < cfg.passiveListenMs) {
    if (cancelled(cfg)) { rep.result = PR_ABORTED; return false; }
    int b = t_.readByte(100);
    if (b >= 0 && rep.passiveBytes < 255) rep.passiveBytes++;
  }
  if (rep.passiveBytes > 0) {
    rep.result = PR_BUS_BUSY;
    return false;
  }
  return true;
}

// ------------------------------------------------------------------------------------------------
// Pha 1
// ------------------------------------------------------------------------------------------------
bool Prober::wakeSearch(const ProbeConfig& cfg, const EcuProfile* prof, ProbeReport& rep) {
  rep.reached = PS_WAKE;
  notify(cfg);
  uint8_t maxA = cfg.maxAttempts;
  if (maxA > sizeof(rep.attempts) / sizeof(rep.attempts[0])) maxA = sizeof(rep.attempts) / sizeof(rep.attempts[0]);
  // Vết xe thật (20 lần nối thành công): CẢ 20 lần đều dùng xung 70/120 ms (17 lần biến thể A, 3 lần B); xung 25/25 và 60/130 chưa
  // từng thành công, biến thể C (không khung) cũng chưa. Nên 2 trong 3 lần thử là 70/120 xen kẽ hai biến thể đầu của profile;
  // lần còn lại duyệt dần các tổ hợp khác (để vẫn chạy được trên đời xe có thời gian khác).
  uint8_t combos[9][2];
  uint8_t nExp = 0;
  for (uint8_t vi = 0; vi < 3; vi++)
    for (uint8_t ti = 0; ti < kWakeTimingCount && nExp < 9; ti++)
      if (!(vi < 2 && ti == 0)) { combos[nExp][0] = vi; combos[nExp][1] = ti; nExp++; }
  uint8_t expIdx = 0;
  for (uint8_t n = 0; n < maxA; n++) {
    uint8_t vi, ti;
    if (n % 3 != 2) { vi = (uint8_t)(n % 3); ti = 0; }
    else { vi = combos[expIdx % nExp][0]; ti = combos[expIdx % nExp][1]; expIdx++; }
    if (rep.attemptCount >= maxA) return false;
    if (cancelled(cfg)) { rep.result = PR_ABORTED; return false; }
    uint8_t variantIdx = prof->wakeVariantOrder[vi];
    const honda::WakeVariant* var = honda::wakeVariant(variantIdx);
    if (!var) continue;
    const WakeTiming& T = kWakeTimings[ti];
    if (rep.attemptCount > 0) t_.delayMs(cfg.gapMs);

    WakeAttempt& a = rep.attempts[rep.attemptCount++];
    rep.curVariant = variantIdx;
    rep.curTiming = ti;
    notify(cfg);
    a.variant = variantIdx;
    a.timing = ti;
    a.gotWakeReply = false;
    a.initStatus = ST_NOT_CONNECTED;
    s_.cfg.echo = honda::ECHO_AUTO;
    a.wakeStatus = s_.wake(*var, T.idleMs, T.lowMs, T.highMs, &a.gotWakeReply);
    if (a.wakeStatus == ST_BLOCKED) { rep.result = PR_BLOCKED; return false; }
    if (a.wakeStatus == ST_OK) a.initStatus = s_.init();
    if (a.initStatus == ST_BLOCKED) { rep.result = PR_BLOCKED; return false; }
    a.echoSeen = s_.echoSeen();
    notify(cfg);
    if (a.initStatus == ST_OK) {
      rep.connected = true;
      rep.wakeVariant = variantIdx;
      rep.timingIdx = ti;
      rep.echoKnown = s_.echoKnown();
      rep.echoSeen = s_.echoSeen();
      return true;
    }
  }
  return false;
}

bool Prober::reconnect(ProbeReport& rep) {
  rep.reconnects++;
  const honda::WakeVariant* var = honda::wakeVariant(rep.wakeVariant);
  if (!var) return false;
  const WakeTiming& T = kWakeTimings[rep.timingIdx];
  t_.delayMs(PROBE_MIN_GAP_MS);
  bool reply = false;
  if (s_.wake(*var, T.idleMs, T.lowMs, T.highMs, &reply) != ST_OK) return false;
  return s_.init() == ST_OK;
}

// ------------------------------------------------------------------------------------------------
// Pha 2
// ------------------------------------------------------------------------------------------------
void Prober::identify(const ProbeConfig& cfg, ProbeReport& rep) {
  rep.reached = PS_IDENTIFY;
  notify(cfg);
  honda::TableReading tr;
  s_.readTable(0x00, tr);
  rep.tables[0].state = tr.state;
  rep.tables[0].len = tr.len;
  if (tr.state == TBL_DATA && tr.len >= 5) {
    rep.ecmLen = tr.len < sizeof(rep.ecmId) ? tr.len : (uint8_t)sizeof(rep.ecmId);
    memcpy(rep.ecmId, tr.data, rep.ecmLen);
    rep.ecmEntry = findEcmId(rep.ecmId);
    if (rep.ecmEntry) {
      const EcuProfile* p = profileById(rep.ecmEntry->profileId);
      if (p) rep.profile = p;
    }
  }
}

// ------------------------------------------------------------------------------------------------
// Pha 3
// ------------------------------------------------------------------------------------------------
void Prober::inventory(const ProbeConfig& cfg, ProbeReport& rep) {
  rep.reached = PS_TABLES;
  rep.sweepMode = cfg.sweepAll && FEATURE_FULL_TABLE_SWEEP;
  uint8_t ids[256];
  int nIds = 0;
  if (cfg.sweepAll && FEATURE_FULL_TABLE_SWEEP) {
    for (int i = 0; i < 256; i++) ids[nIds++] = (uint8_t)i;
  } else {
    for (uint8_t i = 0; i < rep.profile->tableProbeLen; i++) ids[nIds++] = rep.profile->tableProbe[i];
  }
  rep.tblTotal = (uint16_t)nIds;
  rep.tblDone = 0;
  notify(cfg);
  uint8_t savedRetries = s_.cfg.retries;
  s_.cfg.retries = cfg.sweepAll ? 0 : 1;

  int silentStreak = 0, badStreak = 0;
  const int silentLimit = cfg.sweepAll ? 16 : 4;
  for (int k = 0; k < nIds; k++) {
    uint8_t id = ids[k];
    if (id == 0x00 && rep.tables[0].state != TBL_UNKNOWN) continue;  // đã đọc ở pha 2
    if (cancelled(cfg)) { rep.result = PR_ABORTED; break; }
    t_.delayMs(cfg.sweepGapMs);
    honda::TableReading tr;
    Status st = s_.readTable(id, tr);
    (void)st;
    rep.tables[id].state = tr.state;
    rep.tables[id].len = tr.len;
    rep.tblDone = (uint16_t)(k + 1);
    if ((k & 7) == 0 || tr.state == TBL_DATA) notify(cfg);
    if (tr.state == TBL_SILENT) { silentStreak++; badStreak = 0; }
    else if (tr.state == TBL_BAD) { badStreak++; silentStreak = 0; }
    else { silentStreak = 0; badStreak = 0; }

    if (badStreak >= SWEEP_ABORT_BAD_STREAK) { rep.sweepAborted = true; break; }
    if (silentStreak >= silentLimit) {
      // ECU có thể đã rớt phiên (im lặng quá lâu). Thử nối lại tối đa 3 lần cho cả lượt dò.
      if (rep.reconnects >= 3 || !reconnect(rep)) { rep.sweepAborted = true; break; }
      silentStreak = 0;
    }
  }
  s_.cfg.retries = savedRetries;
  for (int i = 0; i < 256; i++) {
    switch (rep.tables[i].state) {
      case TBL_DATA: rep.nData++; break;
      case TBL_EMPTY: rep.nEmpty++; break;
      case TBL_SILENT: rep.nSilent++; break;
      case TBL_BAD: rep.nBad++; break;
      default: break;
    }
  }
}

// ------------------------------------------------------------------------------------------------
// Pha 4
// ------------------------------------------------------------------------------------------------
static int verdictRank(Verdict v) { return v == VERDICT_CONFIDENT ? 2 : (v == VERDICT_AMBIGUOUS ? 1 : 0); }

void Prober::chooseLayout(const ProbeConfig& cfg, ProbeReport& rep) {
  rep.reached = PS_LAYOUT;
  notify(cfg);
  const EcuProfile* prof = rep.profile;
  uint8_t nFrames = cfg.captureFrames;
  if (nFrames > FrameSet::kMax) nFrames = FrameSet::kMax;
  if (nFrames < 1) nFrames = 1;

  bool haveBest = false;
  int bestRank = -1, bestScore = -100000;

  // Các bảng có dữ liệu mà ít nhất một bố cục của profile áp dụng được, theo thứ tự xuất hiện trong profile.
  uint8_t doneTable[256];
  memset(doneTable, 0, sizeof(doneTable));
  for (uint8_t li = 0; li < prof->layoutCount; li++) {
    const DecodeLayout* L0 = layoutById(prof->layoutIds[li]);
    if (!L0) continue;
    uint8_t tid = L0->table;
    if (doneTable[tid]) continue;
    doneTable[tid] = 1;
    if (rep.tables[tid].state != TBL_DATA) continue;
    if (cancelled(cfg)) { rep.result = PR_ABORTED; return; }

    const DecodeLayout* cands[kMaxCandidates];
    uint8_t nc = 0;
    for (uint8_t lj = 0; lj < prof->layoutCount && nc < kMaxCandidates; lj++) {
      const DecodeLayout* L = layoutById(prof->layoutIds[lj]);
      if (L && L->table == tid) cands[nc++] = L;
    }

    static FrameSet fs;   // tĩnh: ~2 KB không nên nằm trên stack (xem ProbeReport::reset)
    fs.count = 0;
    for (uint8_t i = 0; i < nFrames; i++) {
      if (i) t_.delayMs(cfg.captureGapMs);
      honda::TableReading tr;
      if (s_.readTable(tid, tr) == ST_OK && tr.state == TBL_DATA) fs.add(tr.data, tr.len);
    }
    if (fs.count == 0) continue;
    ScoreResult sc = scoreLayouts(fs, cands, nc);
    int rank = verdictRank(sc.verdict);
    int top = sc.n ? sc.ranked[0].score : -100000;
    if (!haveBest || rank > bestRank || (rank == bestRank && top > bestScore)) {
      haveBest = true;
      bestRank = rank;
      bestScore = top;
      rep.primaryTable = tid;
      rep.score = sc;
      rep.frames = fs;
    }
  }

  if (!haveBest) {
    // Không bố cục nào áp dụng được: chụp bảng DATA dài nhất (trừ nhận dạng 0x00) để phân tích byte về sau.
    int bestLen = 0, bestId = -1;
    for (int id = 1; id < 256; id++)
      if (rep.tables[id].state == TBL_DATA && rep.tables[id].len > bestLen) { bestLen = rep.tables[id].len; bestId = id; }
    if (bestId >= 0) {
      static FrameSet fs2;
      FrameSet& fs = fs2;
      fs.count = 0;
      for (uint8_t i = 0; i < nFrames; i++) {
        if (i) t_.delayMs(cfg.captureGapMs);
        honda::TableReading tr;
        if (s_.readTable((uint8_t)bestId, tr) == ST_OK && tr.state == TBL_DATA) fs.add(tr.data, tr.len);
      }
      rep.primaryTable = (uint8_t)bestId;
      rep.frames = fs;
    }
    return;
  }
  if (rep.score.best && rep.frames.count) {
    uint8_t last = rep.frames.count - 1;
    decodeTable(*rep.score.best, rep.frames.data[last], rep.frames.len[last], rep.decoded);
  }
}

// ------------------------------------------------------------------------------------------------
void Prober::run(const ProbeConfig& cfg, ProbeReport& rep) {
  rep.reset();
  rep.startMs = t_.nowMs();
  rep.profile = profileForYear(cfg.hintYear);
  do {
    if (!preflight(cfg, rep)) break;
    if (!wakeSearch(cfg, rep.profile, rep)) {
      if (rep.result != PR_ABORTED && rep.result != PR_BLOCKED) rep.result = PR_NO_RESPONSE;
      break;
    }
    identify(cfg, rep);
    inventory(cfg, rep);
    if (rep.result == PR_ABORTED) break;
    chooseLayout(cfg, rep);
    if (rep.result == PR_ABORTED) break;
    honda::DtcPage p;
    if (s_.readDtc(honda::SVC_DTC_CURRENT, 1, p) == ST_OK) { rep.dtcCurrent = p; rep.dtcRead = true; }
    if (s_.readDtc(honda::SVC_DTC_STORED, 1, p) == ST_OK) { rep.dtcStored = p; rep.dtcRead = true; }
    rep.result = PR_OK;
    rep.reached = PS_DONE;
  } while (0);
  rep.endMs = t_.nowMs();
  notify(cfg);
}

}  // namespace moto
