// honda_codec.h - dựng / kiểm / phân loại khung K-line kiểu Honda PGM-FI (10400 8N1).
// Khung: [hdr][len][svc][args...][cks]; len = tổng số byte kể cả hdr và cks;
//        cks = (0x100 - (Σ các byte trước & 0xFF)) & 0xFF.
// Tester → ECU: hdr 0x72.  ECU → tester: hdr 0x02 (riêng phản hồi wake: 0x0E).
// Nguồn quy ước: ECU_RESEARCH/PROTOCOL_ANALYSIS.md + báo cáo K2C; Honda KHÔNG dùng OBD-II PID.
#pragma once
#include "../../core/types.h"

namespace moto {
namespace honda {

static const uint8_t HDR_REQ = 0x72;
static const uint8_t HDR_RSP = 0x02;
static const uint8_t HDR_WAKE_RSP = 0x0E;

static const uint8_t SVC_INIT = 0x00;        // "72 05 00 F0 99"
static const uint8_t SVC_CLEAR_DTC = 0x60;   // GHI/XÓA - bị SafetyPolicy chặn
static const uint8_t SVC_READ_TABLE = 0x71;  // "72 05 71 <bảng> cks"
static const uint8_t SVC_READ_MEM = 0x72;    // "72 07 72 <bảng> <start> <len> cks" (chỉ đọc)
static const uint8_t SVC_DTC_STORED = 0x73;
static const uint8_t SVC_DTC_CURRENT = 0x74;

uint8_t checksum(const uint8_t* d, size_t n);  // bù 2 của tổng n byte đầu

// Dựng khung yêu cầu. Trả về độ dài, 0 nếu không đủ chỗ.
size_t buildRequest(uint8_t* out, size_t cap, uint8_t svc, const uint8_t* args, size_t nargs);
size_t buildInit(uint8_t* out, size_t cap);
size_t buildReadTable(uint8_t* out, size_t cap, uint8_t table);
size_t buildReadDtc(uint8_t* out, size_t cap, uint8_t svc, uint8_t page);

// len đúng và checksum đúng (không xét nội dung).
bool frameValid(const uint8_t* f, size_t n);

enum RespKind : uint8_t {
  RK_INVALID = 0,
  RK_WAKE_REPLY,   // 0E 04 72 7C
  RK_INIT_OK,      // 02 04 00 FA
  RK_TABLE_DATA,   // 02 len 71 tbl data... cks
  RK_TABLE_EMPTY,  // 02 05 71 tbl cks   (bảng không có dữ liệu)
  RK_DTC,          // 02 0C 73|74 page 00 m1 s1 m2 s2 m3 s3 cks
  RK_CLEAR_ACK,    // 02 04 60 9A
  RK_OTHER         // khung hợp lệ nhưng lạ
};

struct RespView {
  RespKind kind;
  uint8_t svc;
  uint8_t table;          // số bảng / số trang DTC
  const uint8_t* data;    // trỏ vào khung gốc
  size_t dataLen;
  RespView() : kind(RK_INVALID), svc(0), table(0), data(0), dataLen(0) {}
};

bool classify(const uint8_t* f, size_t n, RespView& out);

// Hai biến thể khung đánh thức (xem báo cáo K2C: A cho 2021-22, B cho 2023+; hai biến thể đều có trong nguồn).
struct WakeVariant {
  const char* name;
  uint8_t frame[8];  uint8_t frameLen;   // khung phát sau xung (0 = chỉ xung)
  uint8_t reply[8];  uint8_t replyLen;   // phản hồi mong đợi (0 = không đợi)
};
extern const WakeVariant WAKE_A;       // FE 04 72 8C → 0E 04 72 7C
extern const WakeVariant WAKE_B;       // FE 04 FF FF (không phản hồi)
extern const WakeVariant WAKE_PULSE;   // chỉ xung rồi gửi init ngay
const WakeVariant* wakeVariant(uint8_t idx);  // 0=A 1=B 2=PULSE; nullptr nếu ngoài dải
static const uint8_t WAKE_VARIANT_COUNT = 3;

// DTC: 02 0C 74 <page> 00 m1 s1 m2 s2 m3 s3 cks  → tối đa 3 mã (m-s) mỗi trang.
struct DtcPage {
  uint8_t page;
  uint8_t count;
  uint8_t main[3];
  uint8_t sub[3];
  DtcPage() : page(0), count(0) { memset(main, 0, 3); memset(sub, 0, 3); }
};
bool parseDtcPage(const RespView& v, DtcPage& out);

}  // namespace honda
}  // namespace moto
