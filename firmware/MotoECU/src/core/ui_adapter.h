// ui_adapter.h - cầu nối SignalRegistry → ui::Data (ranh giới giữa lõi giao thức và giao diện).
// Giao diện chỉ biết ui::Data; thêm tín hiệu mới = thêm một dòng ánh xạ ở đây.
#pragma once
#include "signal_registry.h"
#include "ecu_snapshot.h"
#include "ecu_manager.h"
#include "../ui/ecu_data.h"

namespace moto {

inline void fillUiData(const SignalRegistry& r, ui::Data& d) {
  d.clear();
  d.connected = r.connected;
  struct Map { ui::Metric m; SignalId s; SignalId alt; };
  static const Map map[] = {
      {ui::M_RPM, SGN_RPM, SGN_RPM},   {ui::M_ECT, SGN_ECT, SGN_EOT}, {ui::M_IAT, SGN_IAT, SGN_IAT},
      {ui::M_TPS, SGN_TPS, SGN_TPS},   {ui::M_MAP, SGN_MAP, SGN_MAP}, {ui::M_O2, SGN_O2, SGN_O2},
      {ui::M_BATT, SGN_VBAT, SGN_VBAT}, {ui::M_SPEED, SGN_SPEED, SGN_SPEED},
      {ui::M_INJ, SGN_INJ, SGN_INJ},   {ui::M_IGN, SGN_IGN, SGN_IGN},
  };
  for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
    const SignalValue* sv = &r.s[map[i].s];
    if (!sv->valid) sv = &r.s[map[i].alt];
    if (!r.connected || !sv->valid) continue;
    d.v[map[i].m] = sv->v;
    d.valid[map[i].m] = true;
    d.candidate[map[i].m] = (sv->conf != CONF_CONFIRMED);
  }
  if (r.s[SGN_TPS_V].valid) d.tpsRaw = r.s[SGN_TPS_V].v;
  if (r.connected && r.s[SGN_ECT_V].valid) d.ectV = r.s[SGN_ECT_V].v;
  if (r.connected && r.s[SGN_IAT_V].valid) d.iatV = r.s[SGN_IAT_V].v;
  if (r.connected) { d.v[ui::M_DTC] = r.dtcCount; d.valid[ui::M_DTC] = true; }
}

// Chép chuỗi ASCII: dừng ở byte không phải ASCII in được hoặc ở '(' (phần mô tả tiếng Việt trong cơ sở dữ liệu), cắt khoảng trắng cuối.
inline void asciiCopy(char* dst, size_t n, const char* src) {
  size_t i = 0;
  for (; src && src[i] && i + 1 < n; i++) {
    unsigned char c = (unsigned char)src[i];
    if (c < 0x20 || c > 0x7E || c == '(') break;
    dst[i] = (char)c;
  }
  while (i > 0 && dst[i - 1] == ' ') i--;
  dst[i] = 0;
}

// EcuSnapshot (lõi) → ui::LinkInfo (giao diện). Giao diện không biết kiểu của lõi; mọi ánh xạ enum nằm ở đây.
inline void fillLinkInfo(const EcuSnapshot& s, ui::LinkInfo& L) {
  L.clear();
  L.present = true;
  static const uint8_t st[5] = {ui::LS_IDLE, ui::LS_PROBING, ui::LS_CONNECTED, ui::LS_LOST, ui::LS_FAILED};
  L.state = s.state < 5 ? st[s.state] : (uint8_t)ui::LS_IDLE;
  L.stage = s.stage <= PS_DONE ? s.stage : (uint8_t)ui::LG_NONE;  // ProbeStage và LinkStage cùng thứ tự
  switch (s.result) {
    case PR_LINE_STUCK_LOW: L.fail = ui::LF_STUCK; break;
    case PR_BUS_BUSY: L.fail = ui::LF_BUSY; break;
    case PR_NO_RESPONSE: L.fail = ui::LF_NORESP; break;
    case PR_ABORTED: L.fail = ui::LF_ABORT; break;
    case PR_BLOCKED: L.fail = ui::LF_BLOCK; break;
    default: L.fail = ui::LF_NONE; break;
  }
  if (s.state == ES_LOST && L.fail == ui::LF_NONE) L.fail = ui::LF_NORESP;
  L.attempt = s.attempt;
  L.attemptMax = s.attemptMax;
  if (s.state == ES_CONNECTED || s.state == ES_LOST) { L.wakeVariant = s.wakeVariant; L.timing = s.timing; }
  else if (s.attempt > 0) { L.wakeVariant = s.curVariant; L.timing = s.curTiming; }
  L.echo = s.echoKnown ? (s.echoSeen ? 1 : 2) : 0;
  L.ecmValid = s.ecmValid;
  memcpy(L.ecm, s.ecmId, 5);
  asciiCopy(L.ecmLabel, sizeof L.ecmLabel, s.ecmLabel);
  asciiCopy(L.profileId, sizeof L.profileId, s.profileId);
  L.nData = s.nData; L.nEmpty = s.nEmpty; L.nSilent = s.nSilent; L.nBad = s.nBad;
  L.tblDone = s.tblDone; L.tblTotal = s.tblTotal;
  L.sweep = s.sweep;
  L.nList = s.nList < ui::kLinkTables ? s.nList : (uint8_t)ui::kLinkTables;
  memcpy(L.listId, s.listId, L.nList);
  memcpy(L.listLen, s.listLen, L.nList);
  L.primaryTable = s.primaryTable;
  L.verdict = s.verdict == VERDICT_CONFIDENT ? ui::LV_CONFIDENT : (s.verdict == VERDICT_AMBIGUOUS ? ui::LV_AMBIGUOUS : ui::LV_NONE);
  asciiCopy(L.layoutId, sizeof L.layoutId, s.layoutId);
  L.nConfirmed = s.sigConfirmed;
  L.nCandidate = s.sigCandidate;
  L.framesScored = s.framesScored;
  L.nRank = s.nRank < ui::kLinkRank ? s.nRank : (uint8_t)ui::kLinkRank;
  for (uint8_t i = 0; i < L.nRank; i++) {
    asciiCopy(L.rank[i].id, sizeof L.rank[i].id, s.rank[i].id);
    L.rank[i].score = s.rank[i].score;
    L.rank[i].viol = s.rank[i].viol;
  }
  L.dtcRead = s.dtcRead;
  L.nDtcCur = s.nDtcCur < ui::kLinkDtc ? s.nDtcCur : (uint8_t)ui::kLinkDtc;
  L.nDtcSto = s.nDtcSto < ui::kLinkDtc ? s.nDtcSto : (uint8_t)ui::kLinkDtc;
  memcpy(L.dtcCur, s.dtcCur, sizeof L.dtcCur);
  memcpy(L.dtcSto, s.dtcSto, sizeof L.dtcSto);
  static_assert(kSnapDtc == ui::kLinkDtc && kSnapAux == ui::kLinkAux && kSnapAuxBytes == ui::kLinkAuxBytes, "kich thuoc LinkInfo != EcuSnapshot");
  L.nAux = s.nAux;
  memcpy(L.auxId, s.auxId, sizeof L.auxId);
  memcpy(L.auxLen, s.auxLen, sizeof L.auxLen);
  memcpy(L.auxData, s.auxData, sizeof L.auxData);
  L.framesRx = s.framesRx;
  L.reconnects = s.reconnects;
  L.elapsedSec = s.elapsedMs / 1000;
  L.calState = s.calState;
  L.calFrames = s.calFrames;
  L.calSec = s.calMs / 1000;
  L.nCal = s.calN < ui::kLinkBytes ? s.calN : (uint8_t)ui::kLinkBytes;
  for (uint8_t i = 0; i < L.nCal; i++) {
    L.cal[i].mn = s.cal[i].mn;
    L.cal[i].mx = s.cal[i].mx;
    L.cal[i].corr100 = s.cal[i].corr100;
    static const uint8_t cm[4] = {ui::LC_CONST, ui::LC_FOLLOWS, ui::LC_ANTI, ui::LC_VARIES};  // BC_CONSTANT, FOLLOWS, ANTI, VARIES
    L.cal[i].cls = s.cal[i].cls < 4 ? cm[s.cal[i].cls] : (uint8_t)ui::LC_VARIES;
  }
}

}  // namespace moto
