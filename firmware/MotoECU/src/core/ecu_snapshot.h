// ecu_snapshot.h - ảnh chụp trạng thái bộ dò/phiên ECU dạng POD, sao chép được giữa các luồng (không con trỏ động;
// các const char* trỏ tới chuỗi tĩnh trong flash). Giao diện KHÔNG đọc EcuManager trực tiếp mà đọc ảnh chụp này.
#pragma once
#include "types.h"
#include "../discovery/byte_analyzer.h"

namespace moto {

static const uint8_t kSnapTables = 24;   // số bảng có dữ liệu liệt kê được
static const uint8_t kSnapRank = 3;
static const uint8_t kSnapDtc = 8;       // số mã lỗi tối đa mỗi loại (đọc nhiều trang; mỗi trang 3 mã)
static const uint8_t kSnapAux = 8;       // số bảng phụ được hỏi xen kẽ (ngoài bảng chính)
static const uint8_t kSnapAuxBytes = 32; // số byte giữ lại mỗi bảng phụ
static const uint8_t kSnapCalBytes = 24; // số byte hiển thị ở màn phân tích

struct SnapRank {
  const char* id;
  int16_t score;
  uint8_t viol;
};

struct SnapCalByte {
  uint8_t mn, mx;
  int8_t corr100;     // Pearson×100
  uint8_t cls;        // ByteClass
};

struct EcuSnapshot {
  uint32_t seq;                    // tăng mỗi lần chụp
  // --- trạng thái ---
  uint8_t state;                   // EcuState
  uint8_t stage;                   // ProbeStage (đang chạy hoặc đã tới)
  uint8_t result;                  // ProbeResult
  bool connected;
  // --- pha 1 ---
  uint8_t attempt, attemptMax;     // số lần thử đã phát / trần
  uint8_t curVariant, curTiming;   // tổ hợp đang thử
  uint8_t wakeVariant, timing;     // tổ hợp thành công
  bool echoKnown, echoSeen;
  // --- pha 2 ---
  bool ecmValid;                   // đã đọc được ECM ID
  uint8_t ecmId[5];
  const char* ecmLabel;            // "" nếu ID chưa có trong cơ sở dữ liệu
  const char* profileId;           // profile đang dùng
  // --- pha 3 ---
  bool sweep, sweepAborted;
  uint16_t nData, nEmpty, nSilent, nBad;
  uint16_t tblDone, tblTotal;
  uint8_t nList;
  uint8_t listId[kSnapTables], listLen[kSnapTables];
  // --- pha 4 ---
  uint8_t verdict;                 // Verdict
  bool layoutUsable;
  uint8_t sigConfirmed, sigCandidate;  // số tín hiệu đang giải mã ở mức CONFIRMED (đã đối chiếu log xe thật) / CANDIDATE
  const char* layoutId;            // "" nếu không có
  uint8_t primaryTable;
  uint8_t framesScored;
  uint8_t nRank;
  SnapRank rank[kSnapRank];
  // --- DTC ---
  bool dtcRead;
  uint8_t nDtcCur, nDtcSto;
  uint8_t dtcCur[kSnapDtc][2], dtcSto[kSnapDtc][2];
  // --- bảng phụ (byte thô khung mới nhất; 0x00 và bảng chính không nằm ở đây) ---
  uint8_t nAux;
  uint8_t auxId[kSnapAux], auxLen[kSnapAux], auxData[kSnapAux][kSnapAuxBytes];
  // --- thống kê ---
  uint32_t framesRx, reconnects, elapsedMs;
  // --- pha 5 ---
  uint8_t calState;                // 0 chưa, 1 đang chụp, 2 xong
  uint16_t calFrames;
  uint32_t calMs;
  uint8_t calN;                    // số byte có báo cáo
  SnapCalByte cal[kSnapCalBytes];
  EcuSnapshot();
};

inline EcuSnapshot::EcuSnapshot() {
  memset(this, 0, sizeof(*this));
  ecmLabel = "";
  profileId = "";
  layoutId = "";
  for (uint8_t i = 0; i < kSnapRank; i++) rank[i].id = "";
}

}  // namespace moto
