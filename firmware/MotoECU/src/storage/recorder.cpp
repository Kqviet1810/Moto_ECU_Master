#include "recorder.h"
#include <stdio.h>
#include <string.h>
#include "../link/json_min.h"

namespace moto {
namespace store {

static const uint32_t kSampleMs = 1000, kLostEndMs = 15000;

Recorder::Recorder(Store& st, char* headBuf, size_t headCap, char* tailBuf, size_t tailCap)
    : st_(st), recordSim_(false), hintYear_(0), realKline_(true), clockUnix_(0), active_(false), startMs_(0), firstDoneMs_(0),
      lastSampleMs_(0), lostSince_(0), everConnected_(false), sawSim_(false), vbat0_(0), saved_(0), lastSeq_(0), lastFail_(false) {
  head_.d = headBuf; head_.cap = headCap; head_.tail = false;
  tail_.d = tailBuf; tail_.cap = tailCap; tail_.tail = true;
  fw_[0] = dec_[0] = 0;
  last_.clear();
}

void Recorder::setVersions(const char* fw, const char* decoder) {
  snprintf(fw_, sizeof fw_, "%s", fw ? fw : "");
  snprintf(dec_, sizeof dec_, "%s", decoder ? decoder : "");
}

const char* Recorder::csvHeader() { return "t_ms,rpm,ect,iat,tps,map,o2,batt,speed,inj,ign,dtc"; }

// ---------------------------------------------------------------- luồng ECU ----------
struct SinkCtx { char* d; size_t cap; size_t len; bool tail; };

void Recorder::sinkLine(void* user, const char* line) {
  SinkCtx* c = static_cast<SinkCtx*>(user);
  size_t n = strlen(line);
  if (n + 1 > c->cap) return;
  if (c->len + n + 1 > c->cap) {
    if (!c->tail) return;                       // đầu: giữ phần đã có, bỏ dòng mới
    size_t drop = c->cap / 2;                   // đuôi: bỏ nửa cũ nhất, cắt ở ranh giới dòng
    while (drop < c->len && c->d[drop - 1] != '\n') drop++;
    memmove(c->d, c->d + drop, c->len - drop);
    c->len -= drop;
  }
  memcpy(c->d + c->len, line, n);
  c->len += n;
  c->d[c->len++] = '\n';
}

void Recorder::hook(void* self, uint8_t phase, EcuService& svc) {
  Recorder* r = static_cast<Recorder*>(self);
  Buf& b = phase == PH_PROBE_END ? r->head_ : r->tail_;
  if (!b.d || b.state != 0) return;             // bộ đệm chưa được lấy đi: bỏ lượt này, không bao giờ chờ trong luồng ECU
  b.state = 1;
  SinkCtx c = {b.d, b.cap, 0, b.tail};
  svc.exportChat(&Recorder::sinkLine, &c);
  b.len = c.len;
  b.state = 2;
}

// ---------------------------------------------------------------- luồng loop() ----------
static void ecmText(const ui::LinkInfo& L, char* out, size_t cap) {
  out[0] = 0;
  if (!L.ecmValid) return;
  size_t n = 0;
  for (int i = 0; i < 5 && n + 4 < cap; i++) n += (size_t)snprintf(out + n, cap - n, "%s%02X", i ? " " : "", L.ecm[i]);
}

void Recorder::fill(SessionSummary& s, uint32_t nowMs) const {
  static const char* const fails[] = {"none", "stuck", "busy", "noresp", "abort", "block"};
  static const char* const verd[] = {"none", "ambiguous", "confident"};
  const ui::LinkInfo& L = last_;
  snprintf(s.fail, sizeof s.fail, "%s", fails[L.fail % 6]);
  snprintf(s.verdict, sizeof s.verdict, "%s", verd[L.verdict % 3]);
  ecmText(L, s.ecm, sizeof s.ecm);
  snprintf(s.ecmLabel, sizeof s.ecmLabel, "%s", L.ecmLabel);
  snprintf(s.profile, sizeof s.profile, "%s", L.profileId);
  snprintf(s.layout, sizeof s.layout, "%s", L.layoutId);
  if (L.wakeVariant != 0xFF) snprintf(s.wake, sizeof s.wake, "%c", 'A' + (L.wakeVariant % 3));
  s.timing = L.timing == 0xFF ? 0 : (uint8_t)(L.timing + 1);
  s.attempts = L.attempt;
  s.tablesDone = L.tblDone;
  s.tablesTotal = L.tblTotal;
  s.frames = L.framesRx;
  s.reconn = L.reconnects;
  s.probeMs = firstDoneMs_ ? firstDoneMs_ - startMs_ : nowMs - startMs_;
  s.durationMs = nowMs - startMs_;
  s.vbatMv = vbat0_;
  s.simulated = sawSim_;
  snprintf(s.fw, sizeof s.fw, "%s", fw_);
  snprintf(s.decoder, sizeof s.decoder, "%s", dec_);
  s.clockUnix = clockUnix_;
}

void Recorder::finish(uint32_t nowMs, const char* result) {
  SessionSummary sum;
  snprintf(sum.result, sizeof sum.result, "%s", result);
  fill(sum, nowMs);
  // đoạn chat: lấy những gì luồng ECU đã chụp (nếu có)
  const char* hd = 0; size_t hl = 0, tl = 0; const char* tp = 0;
  if (head_.state == 2) { hd = head_.d; hl = head_.len; }
  if (tail_.state == 2) { tp = tail_.d; tl = tail_.len; }
  // dò bị hủy mà chưa nhận ra ECU thì không có gì đáng lưu
  if (!strcmp(result, "cancelled") && !sum.ecm[0]) {
    st_.abandonSession(s_);
  } else {
    char dtc[200] = "", extra[360];
    const ui::LinkInfo& L = last_;
    link::JsonBuf d(dtc, sizeof dtc);
    d.fmt("{\"fmt\":1,\"read\":%s,\"cur\":[", L.dtcRead ? "true" : "false");
    for (int i = 0; i < L.nDtcCur && i < ui::kLinkDtc; i++) d.fmt("%s\"%u-%u\"", i ? "," : "", L.dtcCur[i][0], L.dtcCur[i][1]);
    d.raw("],\"sto\":[");
    for (int i = 0; i < L.nDtcSto && i < ui::kLinkDtc; i++) d.fmt("%s\"%u-%u\"", i ? "," : "", L.dtcSto[i][0], L.dtcSto[i][1]);
    d.raw("]}");
    link::JsonBuf e(extra, sizeof extra);
    e.fmt("{\"fmt\":1,\"hint_year\":%u,\"real_kline\":%d,\"echo\":%u,\"n_data\":%u,\"n_empty\":%u,\"n_silent\":%u,\"n_bad\":%u,"
          "\"primary_table\":%u,\"confirmed\":%u,\"candidates\":%u,\"frames_scored\":%u,\"sweep\":%d,\"cal_state\":%u,\"cal_frames\":%u}",
          (unsigned)hintYear_, realKline_ ? 1 : 0, (unsigned)L.echo, (unsigned)L.nData, (unsigned)L.nEmpty, (unsigned)L.nSilent, (unsigned)L.nBad,
          (unsigned)L.primaryTable, (unsigned)L.nConfirmed, (unsigned)L.nCandidate, (unsigned)L.framesScored, L.sweep ? 1 : 0,
          (unsigned)L.calState, (unsigned)L.calFrames);
    bool ok = st_.closeSession(s_, sum, hd, hl, tp, tl, d.ok() ? d.c_str() : 0, e.ok() ? e.c_str() : 0);
    lastFail_ = !ok;
    if (ok) { saved_++; lastSeq_ = s_.seq; }
  }
  head_.state = 0; head_.len = 0;
  tail_.state = 0; tail_.len = 0;
  active_ = false;
  everConnected_ = false;
  sawSim_ = false;
  lostSince_ = 0;
  firstDoneMs_ = 0;
}

void Recorder::tick(uint32_t now, const ui::LinkInfo& L, const ui::Data& D, uint16_t vbatMv) {
  if (!st_.ready()) return;
  const bool sessionState = L.present && (L.state == ui::LS_PROBING || L.state == ui::LS_CONNECTED || L.state == ui::LS_LOST ||
                                          (L.state == ui::LS_FAILED && L.stage != ui::LG_NONE));
  const bool skip = L.present && L.simulated && !recordSim_;

  if (!active_) {
    if (!sessionState || skip) return;
    if (L.state == ui::LS_FAILED && !L.simulated && last_.state == ui::LS_FAILED && last_.attempt == L.attempt && !everConnected_) {
      // trạng thái FAILED cũ còn đọng lại sau khi phiên trước đã lưu: không mở phiên mới
      last_ = L;
      return;
    }
    if (!st_.openSession(s_, now, csvHeader())) { lastFail_ = true; return; }
    active_ = true;
    startMs_ = now;
    firstDoneMs_ = 0;
    lastSampleMs_ = 0;
    lostSince_ = 0;
    everConnected_ = false;
    vbat0_ = vbatMv;
    sawSim_ = L.simulated;
    head_.state = head_.state == 2 ? 2 : 0;   // đoạn chat đã chụp trước khi mở phiên (dò rất nhanh) vẫn dùng được
  }

  // sau khi ngắt, LinkInfo bị xoá sạch: chỉ giữ bản cuối của lúc còn dò/nối để ghi vào meta
  if (L.present) { if (L.state != ui::LS_IDLE) last_ = L; sawSim_ = sawSim_ || L.simulated; }
  if (L.state == ui::LS_CONNECTED) {
    everConnected_ = true;
    lostSince_ = 0;
    if (!firstDoneMs_) firstDoneMs_ = now;
    if (now - lastSampleMs_ >= kSampleMs) {
      lastSampleMs_ = now;
      st_.addSample(s_, now - startMs_, D.v, D.valid, ui::M_COUNT);
    }
    return;
  }
  if (L.state == ui::LS_PROBING) return;
  if (L.state == ui::LS_LOST) {
    if (!lostSince_) lostSince_ = now;
    if (now - lostSince_ > kLostEndMs) finish(now, "lost");
    return;
  }
  // IDLE (ngắt / hủy / tắt) hoặc FAILED
  if (!firstDoneMs_) firstDoneMs_ = now;
  if (L.state == ui::LS_FAILED) finish(now, L.fail == ui::LF_ABORT ? "cancelled" : "failed");
  else finish(now, everConnected_ ? "ended" : "cancelled");
}

}  // namespace store
}  // namespace moto
