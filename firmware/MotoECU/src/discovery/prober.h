// prober.h - BỘ DÒ THÔNG MINH (pha 0-4). Pha 5 (hiệu chuẩn có hướng dẫn) dùng byte_analyzer.h.
//   Pha 0  Kiểm tra trước   : mức K nghỉ + nghe thụ động; không phát gì. Kẹt thấp / bus đang có tiếng → dừng.
//   Pha 1  Dò đánh thức     : ma trận [biến thể wake] × [timing], thứ tự theo gợi ý đời xe; có trần số lần + nghỉ giữa các lần.
//   Pha 2  Nhận diện        : đọc bảng 0x00 → ECM ID → tra profile.
//   Pha 3  Kiểm kê bảng     : danh sách bảng đã biết (hoặc quét 0x00..0xFF ở chế độ kỹ thuật). Chỉ dịch vụ 0x71.
//   Pha 4  Đoán bố cục      : chụp nhiều khung, chấm điểm từng bố cục ứng viên bằng luật vật lý → CONFIDENT/AMBIGUOUS/NONE.
// Mọi lệnh phát ra đều đi qua SafetyTransport do người gọi dựng (xem ecu_manager).
#pragma once
#include "../protocol/honda/honda_session.h"
#include "../profiles/profile_db.h"
#include "../decode/layout_scorer.h"

namespace moto {

using honda::TableState;
using honda::TBL_UNKNOWN;
using honda::TBL_DATA;
using honda::TBL_EMPTY;
using honda::TBL_SILENT;
using honda::TBL_BAD;

enum ProbeStage : uint8_t { PS_NONE = 0, PS_PREFLIGHT, PS_WAKE, PS_IDENTIFY, PS_TABLES, PS_LAYOUT, PS_DONE };
enum ProbeResult : uint8_t {
  PR_OK = 0,
  PR_LINE_STUCK_LOW,   // K kẹt thấp: sai chân / chạm GND / ECU kéo giữ
  PR_BUS_BUSY,         // có lưu lượng trên K trước khi ta phát → không phát để khỏi phá bus
  PR_NO_RESPONSE,      // hết số lần thử mà không nhận được init OK
  PR_ABORTED,
  PR_BLOCKED           // SafetyPolicy chặn một lệnh (lỗi lập trình)
};
const char* probeResultName(ProbeResult r);
const char* probeStageName(ProbeStage s);

struct WakeAttempt {
  uint8_t variant;
  uint8_t timing;
  Status wakeStatus;
  Status initStatus;
  bool gotWakeReply;
  bool echoSeen;
};

struct TableEntry {
  TableState state;
  uint8_t len;
};

struct ProbeConfig {
  int hintYear;               // 0 = không biết
  bool sweepAll;              // quét 0x00..0xFF (chế độ kỹ thuật)
  uint8_t maxAttempts;        // trần số lần phát xung đánh thức
  uint32_t gapMs;             // nghỉ giữa hai lần phát xung
  uint32_t sweepGapMs;
  uint8_t captureFrames;      // số khung chụp để chấm bố cục (≤ FrameSet::kMax)
  uint32_t captureGapMs;
  uint32_t passiveListenMs;
  bool (*cancel)(void*);      // trả true → hủy
  void (*progress)(void*);    // gọi mỗi khi tiến độ đổi (đổi pha, mỗi lần thử, mỗi bảng); chạy trong luồng của bộ dò
  void* user;                 // đối số cho cancel và progress
  ProbeConfig();
};

struct ProbeReport {
  ProbeResult result;
  ProbeStage reached;
  // pha 0
  int lineLevel;
  uint8_t passiveBytes;
  // pha 1
  uint8_t attemptCount;
  WakeAttempt attempts[40];
  bool connected;
  uint8_t wakeVariant, timingIdx;
  bool echoKnown, echoSeen;
  // pha 2
  uint8_t ecmId[10];
  uint8_t ecmLen;
  const EcmIdEntry* ecmEntry;
  const EcuProfile* profile;
  // pha 3
  TableEntry tables[256];
  uint16_t nData, nEmpty, nSilent, nBad;
  bool sweepAborted;
  // pha 4
  uint8_t primaryTable;
  ScoreResult score;
  FrameSet frames;            // khung đã chụp của bảng chính
  DecodedSet decoded;         // khung cuối cùng giải mã bằng bố cục tốt nhất
  // DTC trang 1
  bool dtcRead;
  honda::DtcPage dtcCurrent, dtcStored;
  // tiến độ sống (cho giao diện)
  uint8_t curVariant, curTiming;   // tổ hợp đang thử ở pha 1
  uint16_t tblDone, tblTotal;      // pha 3
  bool sweepMode;
  // thống kê
  uint32_t startMs, endMs;
  uint32_t reconnects;
  ProbeReport();
  void reset();
};

class Prober {
 public:
  Prober(ITransport& t, honda::HondaSession& s) : t_(t), s_(s) {}
  // Chạy toàn bộ. Luôn trả về, kể cả khi lỗi; chi tiết nằm trong report.
  void run(const ProbeConfig& cfg, ProbeReport& rep);

  // Các bước lẻ (dùng lại bởi EcuManager khi nối lại / test).
  bool preflight(const ProbeConfig& cfg, ProbeReport& rep);
  bool wakeSearch(const ProbeConfig& cfg, const EcuProfile* prof, ProbeReport& rep);
  bool reconnect(ProbeReport& rep);         // thử lại đúng tổ hợp đã thành công (tăng rep.reconnects)

 private:
  bool cancelled(const ProbeConfig& cfg) { return cfg.cancel && cfg.cancel(cfg.user); }
  void notify(const ProbeConfig& cfg) { if (cfg.progress) cfg.progress(cfg.user); }
  void identify(const ProbeConfig& cfg, ProbeReport& rep);
  void inventory(const ProbeConfig& cfg, ProbeReport& rep);
  void chooseLayout(const ProbeConfig& cfg, ProbeReport& rep);

  ITransport& t_;
  honda::HondaSession& s_;
};

}  // namespace moto
