#include "honda_codec.h"

namespace moto {
namespace honda {

uint8_t checksum(const uint8_t* d, size_t n) {
  uint32_t s = 0;
  for (size_t i = 0; i < n; i++) s += d[i];
  return (uint8_t)((0x100u - (s & 0xFFu)) & 0xFFu);
}

size_t buildRequest(uint8_t* out, size_t cap, uint8_t svc, const uint8_t* args, size_t nargs) {
  size_t n = 4 + nargs;  // hdr len svc ... cks
  if (cap < n || n > 255) return 0;
  out[0] = HDR_REQ;
  out[1] = (uint8_t)n;
  out[2] = svc;
  for (size_t i = 0; i < nargs; i++) out[3 + i] = args[i];
  out[n - 1] = checksum(out, n - 1);
  return n;
}

size_t buildInit(uint8_t* out, size_t cap) {
  static const uint8_t a[1] = {0xF0};
  return buildRequest(out, cap, SVC_INIT, a, 1);
}

size_t buildReadTable(uint8_t* out, size_t cap, uint8_t table) {
  return buildRequest(out, cap, SVC_READ_TABLE, &table, 1);
}

size_t buildReadDtc(uint8_t* out, size_t cap, uint8_t svc, uint8_t page) {
  if (svc != SVC_DTC_STORED && svc != SVC_DTC_CURRENT) return 0;
  return buildRequest(out, cap, svc, &page, 1);
}

bool frameValid(const uint8_t* f, size_t n) {
  if (n < 4 || n > kMaxFrame) return false;
  if (f[1] != n) return false;
  return checksum(f, n - 1) == f[n - 1];
}

bool classify(const uint8_t* f, size_t n, RespView& out) {
  out = RespView();
  if (!frameValid(f, n)) return false;
  out.svc = f[2];
  if (f[0] == HDR_WAKE_RSP) {
    out.kind = (n == 4 && f[2] == 0x72) ? RK_WAKE_REPLY : RK_OTHER;
    return true;
  }
  if (f[0] != HDR_RSP) {
    out.kind = RK_OTHER;
    return true;
  }
  switch (f[2]) {
    case SVC_INIT:
      out.kind = (n == 4) ? RK_INIT_OK : RK_OTHER;
      break;
    case SVC_READ_TABLE:
      if (n < 5) { out.kind = RK_OTHER; break; }
      out.table = f[3];
      if (n == 5) {
        out.kind = RK_TABLE_EMPTY;
      } else {
        out.kind = RK_TABLE_DATA;
        out.data = f + 4;
        out.dataLen = n - 5;
      }
      break;
    case SVC_DTC_STORED:
    case SVC_DTC_CURRENT:
      if (n < 5) { out.kind = RK_OTHER; break; }
      out.kind = RK_DTC;
      out.table = f[3];
      out.data = f + 4;
      out.dataLen = n - 5;
      break;
    case SVC_CLEAR_DTC:
      out.kind = (n == 4) ? RK_CLEAR_ACK : RK_OTHER;
      break;
    default:
      out.kind = RK_OTHER;
  }
  return true;
}

const WakeVariant WAKE_A = {"A:FE0472", {0xFE, 0x04, 0x72, 0x8C}, 4, {0x0E, 0x04, 0x72, 0x7C}, 4};
const WakeVariant WAKE_B = {"B:FE04FF", {0xFE, 0x04, 0xFF, 0xFF}, 4, {0}, 0};
const WakeVariant WAKE_PULSE = {"P:pulse", {0}, 0, {0}, 0};

const WakeVariant* wakeVariant(uint8_t idx) {
  switch (idx) {
    case 0: return &WAKE_A;
    case 1: return &WAKE_B;
    case 2: return &WAKE_PULSE;
  }
  return 0;
}

bool parseDtcPage(const RespView& v, DtcPage& out) {
  out = DtcPage();
  if (v.kind != RK_DTC) return false;
  out.page = v.table;
  // data = 00 m1 s1 m2 s2 m3 s3 (7 byte); chấp nhận ngắn hơn, bỏ phần dư.
  if (v.dataLen < 1) return false;
  size_t pairs = (v.dataLen - 1) / 2;
  if (pairs > 3) pairs = 3;
  for (size_t i = 0; i < pairs; i++) {
    uint8_t m = v.data[1 + 2 * i], s = v.data[2 + 2 * i];
    if (m != 0) {
      out.main[out.count] = m;
      out.sub[out.count] = s;
      out.count++;
    }
  }
  return true;
}

}  // namespace honda
}  // namespace moto
