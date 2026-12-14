// unit_tests.cpp - kiểm thử đơn vị lõi firmware trên PC (khung thật + vector tính tay, không dùng chung mã với giả lập).
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../../firmware/MotoECU/src/core/ecu_manager.h"
#include "../../firmware/MotoECU/src/discovery/byte_analyzer.h"

using namespace moto;

static int g_pass = 0, g_fail = 0;
#define CHECK(c) do { if (c) g_pass++; else { g_fail++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)
#define NEAR(a, b, e) CHECK(fabs((double)(a) - (double)(b)) <= (e))

static size_t hexb(const char* s, uint8_t* o) {
  size_t n = 0;
  while (*s) {
    while (*s == ' ') s++;
    if (!*s) break;
    unsigned v; sscanf(s, "%2x", &v); o[n++] = (uint8_t)v; s += 2;
  }
  return n;
}

// Transport giả đơn giản: ghi lại mọi byte phát, không bao giờ trả byte.
struct NullTransport : ITransport {
  int writes; size_t bytes; uint32_t t;
  NullTransport() : writes(0), bytes(0), t(0) {}
  uint32_t nowMs() { return t; }
  void delayMs(uint32_t ms) { t += ms; }
  int lineLevel() { return 1; }
  void idleHigh(uint32_t ms) { t += ms; }
  void wakePulse(uint32_t lo, uint32_t hi) { t += lo + hi; }
  bool configure(uint32_t) { return true; }
  size_t write(const uint8_t*, size_t n) { writes++; bytes += n; return n; }
  int readByte(uint32_t to) { t += to; return -1; }
  void flushRx() {}
};

static void t_codec() {
  uint8_t b[32]; size_t n;
  n = honda::buildInit(b, sizeof b);           CHECK(n == 5);  uint8_t i[] = {0x72, 5, 0, 0xF0, 0x99};      CHECK(!memcmp(b, i, 5));
  n = honda::buildReadTable(b, sizeof b, 0x17); uint8_t r17[] = {0x72, 5, 0x71, 0x17, 0x01};                  CHECK(n == 5 && !memcmp(b, r17, 5));
  n = honda::buildReadTable(b, sizeof b, 0x00); uint8_t r00[] = {0x72, 5, 0x71, 0x00, 0x18};                  CHECK(n == 5 && !memcmp(b, r00, 5));
  n = honda::buildReadDtc(b, sizeof b, honda::SVC_DTC_CURRENT, 1); uint8_t d74[] = {0x72, 5, 0x74, 1, 0x14};  CHECK(n == 5 && !memcmp(b, d74, 5));
  n = honda::buildRequest(b, sizeof b, 0x60, (const uint8_t*)"\x01", 1); uint8_t c60[] = {0x72, 5, 0x60, 1, 0x28}; CHECK(n == 5 && !memcmp(b, c60, 5));
  CHECK(honda::buildRequest(b, 3, 0x71, (const uint8_t*)"\x17", 1) == 0);     // buffer quá nhỏ
  CHECK(honda::checksum((const uint8_t*)"\x72\x05\x00\xF0", 4) == 0x99);
  // khung thật từ log AB125
  const char* real[] = {"02 04 00 FA", "02 05 71 10 78", "02 05 71 17 79"[0] ? "02 05 71 11 77" : "",
                        "02 18 71 17 00 00 18 00 FF FF 89 46 34 70 7F 00 00 58 83 00 00 00 00 7B",
                        "02 08 71 20 C3 80 00 22", "02 0C 71 D1 00 00 00 00 00 00 00 B0",
                        "02 23 71 D0 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 FF FF 00 00 00 00 00 00 00 00 00 9C"};
  for (size_t k = 0; k < sizeof(real) / sizeof(real[0]); k++) { uint8_t f[64]; size_t m = hexb(real[k], f); CHECK(honda::frameValid(f, m)); }
  uint8_t bad[] = {0x02, 0x05, 0x71, 0x17, 0x00};   CHECK(!honda::frameValid(bad, 5));                // sai checksum
  uint8_t bad2[] = {0x02, 0x06, 0x71, 0x17, 0x76};  CHECK(!honda::frameValid(bad2, 5));               // sai len
  CHECK(!honda::frameValid(bad, 2));
  // classify
  honda::RespView v; uint8_t f[64]; size_t m;
  m = hexb("0E 04 72 7C", f);  CHECK(honda::classify(f, m, v) && v.kind == honda::RK_WAKE_REPLY);
  m = hexb("02 04 00 FA", f);  CHECK(honda::classify(f, m, v) && v.kind == honda::RK_INIT_OK);
  m = hexb("02 05 71 21 67", f); CHECK(honda::classify(f, m, v) && v.kind == honda::RK_TABLE_EMPTY && v.table == 0x21);
  m = hexb("02 08 71 20 C3 80 00 22", f); CHECK(honda::classify(f, m, v) && v.kind == honda::RK_TABLE_DATA && v.table == 0x20 && v.dataLen == 3);
  m = hexb("02 04 60 9A", f);  CHECK(honda::classify(f, m, v) && v.kind == honda::RK_CLEAR_ACK);
  // DTC: 02 0C 74 01 00 m1 s1 m2 s2 m3 s3 cks
  uint8_t d[12] = {0x02, 0x0C, 0x74, 0x01, 0x00, 12, 1, 21, 2, 0, 0, 0}; d[11] = honda::checksum(d, 11);
  CHECK(honda::classify(d, 12, v) && v.kind == honda::RK_DTC);
  honda::DtcPage pg; CHECK(honda::parseDtcPage(v, pg) && pg.count == 2 && pg.main[0] == 12 && pg.sub[1] == 2);
  // 3 mã
  uint8_t d3[12] = {0x02, 0x0C, 0x73, 0x01, 0x00, 1, 1, 2, 2, 3, 3, 0}; d3[11] = honda::checksum(d3, 11);
  CHECK(honda::classify(d3, 12, v) && honda::parseDtcPage(v, pg) && pg.count == 3);
  // wake variants
  CHECK(honda::wakeVariant(0) && honda::wakeVariant(0)->frameLen == 4 && honda::wakeVariant(0)->frame[2] == 0x72);
  CHECK(honda::wakeVariant(1) && honda::wakeVariant(1)->replyLen == 0);
  CHECK(honda::wakeVariant(7) == 0);
}

static void t_safety() {
  SafetyPolicy p;
  uint8_t f[16]; size_t n;
  // cho phép
  n = hexb("FE 04 72 8C", f);     CHECK(p.check(f, n));
  n = hexb("FE 04 FF FF", f);     CHECK(p.check(f, n));
  n = hexb("72 05 00 F0 99", f);  CHECK(p.check(f, n));
  for (int t = 0; t < 256; t++) { honda::buildReadTable(f, sizeof f, (uint8_t)t); CHECK(p.check(f, 5)); }
  for (int pg = 1; pg <= 11; pg++) {
    honda::buildReadDtc(f, sizeof f, 0x73, (uint8_t)pg); CHECK(p.check(f, 5));
    honda::buildReadDtc(f, sizeof f, 0x74, (uint8_t)pg); CHECK(p.check(f, 5));
  }
  // cấm
  honda::buildReadDtc(f, sizeof f, 0x74, 0);  CHECK(!p.check(f, 5));
  honda::buildReadDtc(f, sizeof f, 0x74, 12); CHECK(!p.check(f, 5));
  n = hexb("72 05 60 01 28", f);  CHECK(!p.check(f, n));      // xóa DTC
  uint8_t forbidden[] = {0x01, 0x10, 0x11, 0x14, 0x1A, 0x22, 0x27, 0x2E, 0x2F, 0x31, 0x3B, 0x3D, 0x75, 0x76, 0x77, 0x80, 0xA0, 0xFF};
  for (size_t k = 0; k < sizeof forbidden; k++) {
    uint8_t a = 0x01; size_t m = honda::buildRequest(f, sizeof f, forbidden[k], &a, 1); CHECK(!p.check(f, m));
  }
  // ghi bộ nhớ (0x72 7 byte là ĐỌC bộ nhớ → được; nhưng độ dài khác → không)
  n = hexb("72 07 72 17 00 10 00", f); f[6] = honda::checksum(f, 6); CHECK(p.check(f, 7));
  n = hexb("72 08 72 17 00 10 20 00", f); f[7] = honda::checksum(f, 7); CHECK(!p.check(f, n));
  // khung hỏng / header lạ / rỗng
  n = hexb("72 05 71 17 00", f); CHECK(!p.check(f, n));
  n = hexb("73 05 71 17 00", f); CHECK(!p.check(f, n));
  n = hexb("FE 04 72 00", f);    CHECK(!p.check(f, n));
  CHECK(!p.check(f, 0));
  CHECK(!p.check(0, 5));
  // đếm
  CHECK(p.blockedCount() > 20 && p.allowedCount() > 256);
  // allowWrite chỉ mở 0x60 (và không mở mọi thứ khác)
  SafetyPolicy w; w.setAllowWrite(true);
  n = hexb("72 05 60 01 28", f);  CHECK(w.check(f, n));
  honda::buildRequest(f, sizeof f, 0x3B, (const uint8_t*)"\x01", 1); CHECK(!w.check(f, 5));
  // cờ biên dịch mặc định phải khóa ghi
  CHECK(FEATURE_ECU_WRITE == 0);
  SafetyPolicy dflt; n = hexb("72 05 60 01 28", f); CHECK(!dflt.check(f, n));

  // SafetyTransport: lệnh cấm KHÔNG chạm tới transport bên dưới
  NullTransport nt; SafetyTransport st(nt);
  n = hexb("72 05 60 01 28", f); CHECK(st.write(f, n) == 0 && nt.writes == 0);
  n = hexb("72 05 71 17 01", f); CHECK(st.write(f, n) == 5 && nt.writes == 1);
}

static void t_decode_real() {
  uint8_t fr[40]; size_t n = hexb("02 18 71 17 00 00 18 00 FF FF 89 46 34 70 7F 00 00 58 83 00 00 00 00 7B", fr);
  CHECK(honda::frameValid(fr, n));
  const uint8_t* d = fr + 4; size_t dl = n - 5;       // d[0..], không cks
  const DecodeLayout* L = layoutById("ab2023_t17"); CHECK(L != 0);
  DecodedSet ds; CHECK(decodeTable(*L, d, dl, ds));
  NEAR(ds.s[SGN_RPM].v, 0, 0.01);
  NEAR(ds.s[SGN_ECT].v, 72, 0.01);
  NEAR(ds.s[SGN_IAT].v, 30, 0.01);
  NEAR(ds.s[SGN_VBAT].v, 12.7, 0.01);
  NEAR(ds.s[SGN_SPEED].v, 0, 0.01);
  NEAR(ds.s[SGN_TPS_V].v, 0x18 * 5.0 / 256.0, 0.01);
  CHECK(ds.s[SGN_ECT].conf == CONF_CONFIRMED);
  // payload ngắn hơn minLen → từ chối
  CHECK(!decodeTable(*L, d, 5, ds));
  // quét FF FF → "không có cảm biến"
  uint8_t t2[19]; memcpy(t2, d, 19); t2[9] = 0xFF;
  DecodedSet d2; CHECK(decodeTable(*L, t2, 19, d2) && !d2.s[SGN_ECT].valid);
}

static void t_scorer() {
  uint8_t fr[40]; size_t n = hexb("02 18 71 17 00 00 18 00 FF FF 89 46 34 70 7F 00 00 58 83 00 00 00 00 7B", fr);
  const char* ids[] = {"k2c_t17", "ab2023_t17", "wave_t17"};
  const DecodeLayout* c[3]; for (int i = 0; i < 3; i++) c[i] = layoutById(ids[i]);
  FrameSet fs; for (int i = 0; i < 6; i++) fs.add(fr + 4, n - 5);
  ScoreResult r = scoreLayouts(fs, c, 3);
  CHECK(r.verdict == VERDICT_CONFIDENT && r.best && !strcmp(r.best->id, "ab2023_t17"));
  FrameSet one; one.add(fr + 4, n - 5);
  ScoreResult r1 = scoreLayouts(one, c, 3);
  CHECK(r1.verdict != VERDICT_CONFIDENT);                                   // 1 khung: không đủ để tự tin
  // dữ liệu rác (ắc quy 25 V)
  uint8_t g[19]; memcpy(g, fr + 4, 19); g[10] = 250;
  FrameSet fg; for (int i = 0; i < 6; i++) fg.add(g, 19);
  ScoreResult rg = scoreLayouts(fg, c, 3);
  CHECK(rg.verdict != VERDICT_CONFIDENT);
  // không có ứng viên
  FrameSet f0; ScoreResult r0 = scoreLayouts(f0, c, 3); CHECK(r0.verdict != VERDICT_CONFIDENT);
  ScoreResult rn = scoreLayouts(fs, c, 0); CHECK(rn.n == 0 && rn.verdict == VERDICT_NONE);
}

static void t_calibration_guard() {
  // Ngưỡng đã hiệu chuẩn bằng fuzz (0 CONFIDENT sai / 600 ECU lạ). Nới thấp hơn phải đi kèm đo lại - nên chặn nới vô ý.
  CHECK(g_scorerTuning.minBestScore >= 40);
  CHECK(g_scorerTuning.minMargin >= 15);
  CHECK(g_scorerTuning.minFrames >= 3);
  // Hành vi ngưỡng: cùng dữ liệu nhưng ngưỡng cao hơn → hạ bậc, không bao giờ nâng bậc
  uint8_t fr[40]; size_t n = hexb("02 18 71 17 00 00 18 00 FF FF 89 46 34 70 7F 00 00 58 83 00 00 00 00 7B", fr);
  const DecodeLayout* c[3] = {layoutById("k2c_t17"), layoutById("ab2023_t17"), layoutById("wave_t17")};
  FrameSet fs; for (int i = 0; i < 6; i++) fs.add(fr + 4, n - 5);
  ScorerTuning saved = g_scorerTuning;
  g_scorerTuning.minMargin = 1000;  CHECK(scoreLayouts(fs, c, 3).verdict == VERDICT_AMBIGUOUS);
  g_scorerTuning.minMargin = saved.minMargin; g_scorerTuning.minBestScore = 1000; CHECK(scoreLayouts(fs, c, 3).verdict == VERDICT_NONE);
  g_scorerTuning = saved;
  CHECK(scoreLayouts(fs, c, 3).verdict == VERDICT_CONFIDENT);
}

static void t_analyzer() {
  FrameSet fs; float ctl[12];
  unsigned seed = 12345;
  for (int i = 0; i < 12; i++) {
    uint8_t p[8]; ctl[i] = (float)(i * 10);
    seed = seed * 1103515245u + 12345u;
    p[0] = (uint8_t)(i * 10);          // theo điều khiển
    p[1] = 0x55;                       // hằng
    p[2] = (uint8_t)(250 - i * 10);    // ngược
    p[3] = (uint8_t)((seed >> 16) & 0xFF); // nhiễu
    p[4] = p[5] = p[6] = p[7] = 0;
    fs.add(p, 8);
  }
  ByteReport br; CHECK(analyzeBytes(fs, ctl, br) && br.n == 8);
  CHECK(br.st[0].cls == BC_FOLLOWS);
  CHECK(br.st[1].cls == BC_CONSTANT && br.st[1].distinct == 1);
  CHECK(br.st[2].cls == BC_ANTI);
  CHECK(br.st[3].cls == BC_VARIES || br.st[3].cls == BC_CONSTANT);
  CHECK(br.st[0].minV == 0 && br.st[0].maxV == 110);
}

static void t_profiles() {
  CHECK(profileForYear(2021) && !strcmp(profileForYear(2021)->id, "honda_k2ca"));
  CHECK(profileForYear(2022) && !strcmp(profileForYear(2022)->id, "honda_k2ca"));
  CHECK(profileForYear(2023) && !strcmp(profileForYear(2023)->id, "honda_k2cf_k2cj"));
  CHECK(profileForYear(0) && !strcmp(profileForYear(0)->id, "honda_generic"));
  const uint8_t a[5] = {1, 3, 0xFD, 0x11, 1}, b[5] = {1, 4, 0xDF, 0x11, 1}, z[5] = {0, 0, 0, 0, 0};
  CHECK(findEcmId(a) && findEcmId(b) && !findEcmId(z));
  for (uint8_t i = 0; i < layoutCount(); i++) {              // toàn vẹn dữ liệu: offset nằm trong minLen+ngưỡng, mã duy nhất
    const DecodeLayout* L = layoutAt(i);
    for (uint8_t f = 0; f < L->nFields; f++) CHECK(L->fields[f].off + L->fields[f].len <= kMaxData);
    for (uint8_t j = i + 1; j < layoutCount(); j++) CHECK(strcmp(L->id, layoutAt(j)->id) != 0);
  }
  for (uint8_t i = 0; i < profileCount(); i++) {
    const EcuProfile* P = profileAt(i);
    for (uint8_t k = 0; k < P->layoutCount; k++) CHECK(layoutById(P->layoutIds[k]) != 0);
    for (uint8_t k = 0; k < 3; k++) CHECK(P->wakeVariantOrder[k] < honda::WAKE_VARIANT_COUNT);
    CHECK(P->tableProbeLen <= 16);
  }
  CHECK(kWakeTimingCount >= 1 && kWakeTimings[0].idleMs >= 300 && kWakeTimings[0].lowMs == 70 && kWakeTimings[0].highMs == 120);
}

static void t_status() {
  CHECK(!strcmp(statusName(ST_OK), "OK"));
  CHECK(!strcmp(verdictName(VERDICT_CONFIDENT), "CONFIDENT"));
  CHECK(!strcmp(signalName(SGN_RPM), "RPM"));
}

int main() {
  t_codec(); t_safety(); t_decode_real(); t_scorer(); t_calibration_guard(); t_analyzer(); t_profiles(); t_status();
  printf("unit_tests: %d đạt, %d trượt\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
