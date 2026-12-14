// layout_scorer.h - chọn bố cục giải mã đúng cho một bảng bằng LUẬT VẬT LÝ HỢP LÝ, không tin số bảng.
// Ý tưởng: giải mã một loạt khung bằng từng bố cục ứng viên; bố cục nào cho giá trị vô lý
// (ắc quy 3 V, nhiệt độ 215 °C, MAP 255 kPa...) hoặc nhảy loạn giữa các khung bị trừ điểm.
// Chỉ kết luận CONFIDENT khi bố cục tốt nhất đủ điểm, KHÔNG vi phạm luật nào và hơn hẳn bố cục thứ hai.
// Ngược lại → AMBIGUOUS (nhiều bố cục khớp như nhau) hoặc NONE (không bố cục nào hợp lý): giao diện phải gắn nhãn "chưa chắc".
#pragma once
#include "decoder.h"

namespace moto {

enum Verdict : uint8_t { VERDICT_NONE = 0, VERDICT_AMBIGUOUS, VERDICT_CONFIDENT };
const char* verdictName(Verdict v);

struct LayoutScore {
  const DecodeLayout* layout;
  int score;          // càng cao càng hợp lý
  uint8_t violations; // số luật bị vi phạm
};

static const uint8_t kMaxCandidates = 8;

struct ScoreResult {
  LayoutScore ranked[kMaxCandidates];  // xếp giảm dần theo score
  uint8_t n;
  Verdict verdict;
  const DecodeLayout* best;            // = ranked[0].layout nếu n>0
  ScoreResult() : n(0), verdict(VERDICT_NONE), best(0) {}
};

struct FrameSet {
  static const uint8_t kMax = 16;
  uint8_t data[kMax][kMaxData];
  uint8_t len[kMax];
  uint8_t count;
  FrameSet() : count(0) { memset(data, 0, sizeof(data)); memset(len, 0, sizeof(len)); }
  bool add(const uint8_t* d, size_t n) {
    if (count >= kMax || n > kMaxData) return false;
    memcpy(data[count], d, n);
    len[count] = (uint8_t)n;
    count++;
    return true;
  }
};

// candidates: danh sách bố cục (chỉ những bố cục có layout->table == số bảng của frames).
ScoreResult scoreLayouts(const FrameSet& frames, const DecodeLayout* const* candidates, uint8_t nCand);

// Ngưỡng (đưa ra ngoài để test và hiệu chỉnh).
struct ScorerTuning {
  int minBestScore;     // điểm tối thiểu của bố cục tốt nhất
  int minMargin;        // chênh lệch tối thiểu so với bố cục thứ hai
  uint8_t minFrames;    // số khung tối thiểu
  ScorerTuning() : minBestScore(40), minMargin(15), minFrames(3) {}
};
extern ScorerTuning g_scorerTuning;

}  // namespace moto
