#include "layout_scorer.h"
#include <math.h>

namespace moto {

ScorerTuning g_scorerTuning;

const char* verdictName(Verdict v) {
  switch (v) {
    case VERDICT_NONE: return "NONE";
    case VERDICT_AMBIGUOUS: return "AMBIGUOUS";
    case VERDICT_CONFIDENT: return "CONFIDENT";
  }
  return "?";
}

namespace {

struct Rule {
  SignalId sig;
  float lo, hi;     // dải hợp lý (khi có giá trị)
  int good;         // điểm khi mọi khung hợp lý
  int bad;          // điểm trừ khi có khung vô lý
  int na;           // điểm khi cảm biến báo "không có" (FF)
};

// Luật vật lý "bất cứ lúc nào". Không giả định xe đang nổ hay tắt máy.
// Trọng số "good" tỉ lệ với mức thông tin của luật: một byte ngẫu nhiên lọt vào dải càng khó thì điểm càng cao
// (VBAT/RPM/MAP hẹp → điểm cao; tốc độ/phun/đánh lửa dải rộng → điểm thấp). "na" phạt cảm biến cơ bản báo
// "không có" suốt cả đợt chụp (ECT/IAT/MAP vắng thường là sai bố cục hơn là hỏng cảm biến).
const Rule kRules[] = {
    {SGN_RPM,   0.0f,   14000.0f, 10, -30, 0},
    {SGN_VBAT,  8.0f,   16.5f,    25, -40, -40},
    {SGN_ECT,   -40.0f, 150.0f,   10, -25, -20},
    {SGN_EOT,   -40.0f, 160.0f,   4,  -10, -2},
    {SGN_IAT,   -40.0f, 120.0f,   6,  -20, -12},
    {SGN_MAP,   10.0f,  105.0f,   8,  -20, -12},
    {SGN_SPEED, 0.0f,   220.0f,   1,  -10, 0},
    {SGN_INJ,   0.0f,   30.0f,    1,  -8,  0},
    {SGN_IGN,   -20.0f, 70.0f,    1,  -8,  0},
    {SGN_TPS_V, 0.0f,   5.0f,     1,  -6,  0},
};

LayoutScore scoreOne(const DecodeLayout* L, const FrameSet& fs) {
  LayoutScore r;
  r.layout = L;
  r.score = 0;
  r.violations = 0;

  // Giải mã mọi khung một lần. Bộ đệm tĩnh: ~3 KB sẽ làm tràn stack 8 KB của tác vụ loop() trên ESP32 (lõi chạy đơn luồng).
  static DecodedSet ds[FrameSet::kMax];
  uint8_t nd = 0;
  for (uint8_t i = 0; i < fs.count; i++) {
    if (decodeTable(*L, fs.data[i], fs.len[i], ds[nd])) nd++;
  }
  if (nd == 0) {
    r.score = -100;
    r.violations = 1;
    return r;
  }

  // Chữ ký byte cố định: lệch ở BẤT KỲ khung nào → bố cục sai (bằng chứng mạnh hơn mọi luật dải).
  if (L->nConsts) {
    bool sigBad = false;
    for (uint8_t i = 0; i < fs.count && !sigBad; i++) {
      if (fs.len[i] < L->minLen) continue;
      for (uint8_t c = 0; c < L->nConsts; c++)
        if (L->consts[c].off < fs.len[i] && fs.data[i][L->consts[c].off] != L->consts[c].val) sigBad = true;
    }
    if (sigBad) { r.score -= 40; r.violations++; }
    else r.score += 8 * L->nConsts;
  }

  for (size_t k = 0; k < sizeof(kRules) / sizeof(kRules[0]); k++) {
    const Rule& R = kRules[k];
    // Layout có tín hiệu này không?
    bool has = false;
    for (uint8_t f = 0; f < L->nFields; f++) if (L->fields[f].sig == R.sig) has = true;
    if (!has) continue;
    int okN = 0, badN = 0, naN = 0;
    for (uint8_t i = 0; i < nd; i++) {
      const SignalValue& sv = ds[i].s[R.sig];
      if (!sv.valid) { naN++; continue; }
      if (sv.v >= R.lo && sv.v <= R.hi && !isnan(sv.v)) okN++; else badN++;
    }
    if (badN > 0) {
      r.score += R.bad;
      r.violations++;
    } else if (okN > 0 && naN == 0) {
      r.score += R.good;
    } else if (okN > 0) {
      r.score += R.good / 2;       // lúc có lúc không: nghi
    } else {
      r.score += R.na;             // luôn "không có"
      if (R.na <= -30) r.violations++;
    }
  }

  // Quan hệ vật lý: nước làm mát không thể lạnh hơn khí nạp quá ~20 °C ở mọi lúc (khởi động nguội: gần bằng nhau).
  {
    bool rel = false;
    for (uint8_t i = 0; i < nd; i++) {
      const SignalValue& e = ds[i].s[SGN_ECT];
      const SignalValue& a = ds[i].s[SGN_IAT];
      if (e.valid && a.valid && e.v < a.v - 20.0f) rel = true;
    }
    if (rel) { r.score -= 15; r.violations++; }
  }

  // Quan hệ vật lý: tốc độ xe bị chặn bởi vòng tua (hộp số/CVT không thể vượt ~50 km/h cho mỗi 1000 vòng/phút).
  // Máy chết hẳn (rpm<300) mà xe >30 km/h cũng vô lý khi ECU còn trả dữ liệu. Byte ngẫu nhiên hay lọt luật dải
  // từng tín hiệu riêng lẻ nhưng hiếm khi thoả quan hệ chéo này.
  {
    bool bad = false;
    for (uint8_t i = 0; i < nd; i++) {
      const SignalValue& rp = ds[i].s[SGN_RPM];
      const SignalValue& sp = ds[i].s[SGN_SPEED];
      if (!rp.valid || !sp.valid) continue;
      if (rp.v < 300.0f) { if (sp.v > 30.0f) bad = true; }
      else if (sp.v > rp.v * 0.05f + 10.0f) bad = true;
    }
    if (bad) { r.score -= 20; r.violations++; }
  }

  // Ổn định theo thời gian (khung cách nhau ~100 ms): ắc quy không thể nhảy loạn; nhiệt độ không đổi 5 °C trong 0,1 s.
  if (nd >= 3) {
    float vmin = 1e9f, vmax = -1e9f;
    bool anyV = false;
    for (uint8_t i = 0; i < nd; i++) {
      const SignalValue& sv = ds[i].s[SGN_VBAT];
      if (!sv.valid) continue;
      anyV = true;
      if (sv.v < vmin) vmin = sv.v;
      if (sv.v > vmax) vmax = sv.v;
    }
    if (anyV) {
      if (vmax - vmin <= 0.8f) r.score += 10;
      else { r.score -= 15; r.violations++; }
    }
    static const SignalId temps[] = {SGN_ECT, SGN_IAT, SGN_EOT};
    for (size_t t = 0; t < 3; t++) {
      bool jump = false;
      for (uint8_t i = 1; i < nd; i++) {
        const SignalValue& a = ds[i - 1].s[temps[t]];
        const SignalValue& b = ds[i].s[temps[t]];
        if (a.valid && b.valid && fabsf(a.v - b.v) > 5.0f) jump = true;
      }
      if (jump) { r.score -= 12; r.violations++; }
    }
    bool rjump = false;
    for (uint8_t i = 1; i < nd; i++) {
      const SignalValue& a = ds[i - 1].s[SGN_RPM];
      const SignalValue& b = ds[i].s[SGN_RPM];
      if (a.valid && b.valid && fabsf(a.v - b.v) > 4000.0f) rjump = true;
    }
    if (rjump) { r.score -= 20; r.violations++; }
  }
  return r;
}

}  // namespace

ScoreResult scoreLayouts(const FrameSet& frames, const DecodeLayout* const* cand, uint8_t nCand) {
  ScoreResult out;
  if (nCand > kMaxCandidates) nCand = kMaxCandidates;
  for (uint8_t i = 0; i < nCand; i++) out.ranked[out.n++] = scoreOne(cand[i], frames);
  // sắp xếp giảm dần (chèn), ổn định để thứ tự ưu tiên trong profile quyết định khi hòa điểm
  for (uint8_t i = 1; i < out.n; i++) {
    LayoutScore key = out.ranked[i];
    int j = i - 1;
    while (j >= 0 && out.ranked[j].score < key.score) { out.ranked[j + 1] = out.ranked[j]; j--; }
    out.ranked[j + 1] = key;
  }
  if (out.n == 0) return out;
  out.best = out.ranked[0].layout;
  const LayoutScore& b = out.ranked[0];
  int margin = (out.n > 1) ? (b.score - out.ranked[1].score) : 1000;
  const ScorerTuning& T = g_scorerTuning;
  if (b.violations == 0 && b.score >= T.minBestScore) {
    out.verdict = (frames.count >= T.minFrames && margin >= T.minMargin) ? VERDICT_CONFIDENT : VERDICT_AMBIGUOUS;
  } else {
    out.verdict = VERDICT_NONE;
  }
  return out;
}

}  // namespace moto
