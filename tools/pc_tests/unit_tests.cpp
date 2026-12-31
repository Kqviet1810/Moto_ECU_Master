// unit_tests.cpp - kiểm thử đơn vị lõi firmware trên PC (khung thật + vector tính tay, không dùng chung mã với giả lập).
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../../firmware/MotoECU/src/core/ecu_manager.h"
#include "../../firmware/MotoECU/src/discovery/byte_analyzer.h"
#include "../../firmware/MotoECU/src/transport/frame_log.h"
#include "../../firmware/MotoECU/src/transport/sim_ecu_transport.h"
#include "../../firmware/MotoECU/src/core/ui_adapter.h"
#include "../../firmware/MotoECU/src/services/ecu_service.h"
#include "../../firmware/MotoECU/src/transport/switch_transport.h"
#include "../../firmware/MotoECU/src/services/power_button.h"
#include "../../firmware/MotoECU/src/update/fw_package.h"
#include "../../firmware/MotoECU/src/ui/diff_push.h"
#include <string>
#include <vector>
#include <type_traits>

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

// Transport kịch bản: trả các byte đã nạp, mỗi byte cách nhau gapMs; hết thì timeout.
struct ScriptTransport : ITransport {
  uint8_t rx[256]; int n, i; uint32_t t, gap; int writes;
  ScriptTransport() : n(0), i(0), t(0), gap(1), writes(0) {}
  uint32_t nowMs() { return t; }
  void delayMs(uint32_t ms) { t += ms; }
  int lineLevel() { return 1; }
  void idleHigh(uint32_t ms) { t += ms; }
  void wakePulse(uint32_t lo, uint32_t hi) { t += lo + hi; }
  bool configure(uint32_t) { return true; }
  size_t write(const uint8_t*, size_t k) { writes++; t += 2; return k; }
  int readByte(uint32_t to) { if (i < n) { t += gap; return rx[i++]; } t += to; return -1; }
  void flushRx() {}
};
struct LineCollector { char lines[64][256]; int n; LineCollector() : n(0) {} };
static void collect(void* u, const char* ln) { LineCollector* c = (LineCollector*)u; if (c->n < 64) { strncpy(c->lines[c->n], ln, 255); c->lines[c->n][255] = 0; c->n++; } }

static void t_framelog() {
  uint8_t buf[256]; FrameLog lg(buf, sizeof buf);
  CHECK(lg.records() == 0);
  uint8_t a[] = {0x72, 5, 0x71, 0x17, 1};
  lg.add(FrameLog::K_TX, 1000, a, 5);
  uint8_t p[] = {70, 0, 120, 0};
  lg.add(FrameLog::K_PULSE, 1100, p, 4);
  lg.add(FrameLog::K_MARK, 1200, 0, 0);
  LineCollector c; lg.exportText(collect, &c);
  CHECK(c.n == 4 && !strcmp(c.lines[0], "# MotoECU rawlog v1"));
  CHECK(!strcmp(c.lines[1], "1000 TX 72 05 71 17 01"));
  CHECK(!strcmp(c.lines[2], "1100 PULSE 70 120"));
  CHECK(!strcmp(c.lines[3], "1200 MARK"));
  // đè bản ghi cũ: thêm nhiều, bản ghi mới nhất vẫn còn, dòng nào cũng nguyên vẹn, đếm dropped
  for (int k = 0; k < 100; k++) lg.add(FrameLog::K_RX, 2000 + k, a, 5);
  CHECK(lg.dropped() > 0 && lg.bytesUsed() <= sizeof buf);
  LineCollector d; lg.exportText(collect, &d);
  CHECK(d.n >= 3 && !strcmp(d.lines[d.n - 1], "2099 RX 72 05 71 17 01"));
  bool whole = true; for (int k = 1; k < d.n; k++) if (d.lines[k][0] != '#') whole = whole && (strlen(d.lines[k]) >= 7);
  CHECK(whole);
  // payload quá dài bị cắt, bộ đệm quá nhỏ không làm hỏng
  uint8_t big[200]; memset(big, 0xAB, sizeof big);
  FrameLog l2(buf, sizeof buf); l2.add(FrameLog::K_TX, 5, big, 200);
  LineCollector e; l2.exportText(collect, &e);
  CHECK(e.n == 2 && strlen(e.lines[1]) == strlen("5 TX") + 3 * FrameLog::kMaxPayload);
  uint8_t tiny[8]; FrameLog l3(tiny, sizeof tiny); l3.add(FrameLog::K_TX, 1, a, 5); CHECK(l3.records() == 0);
  FrameLog l4(0, 0); l4.add(FrameLog::K_TX, 1, a, 5); CHECK(l4.records() == 0);
  l4.exportText(0, 0);
  lg.clear(); CHECK(lg.records() == 0 && lg.bytesUsed() == 0 && lg.dropped() == 0);

  // LoggingTransport: gom byte RX theo khoảng lặng, TX/PULSE xả RX trước
  ScriptTransport st; const uint8_t bytes[] = {1, 2, 3, 4}; memcpy(st.rx, bytes, 4); st.n = 4;
  uint8_t lb[512]; FrameLog l5(lb, sizeof lb); LoggingTransport lt(st, &l5);
  lt.wakePulse(70, 120);
  CHECK(lt.readByte(10) == 1 && lt.readByte(10) == 2);
  st.t += 20;                                      // khoảng lặng > 6 ms → khung RX mới
  CHECK(lt.readByte(10) == 3);
  uint8_t tx[] = {0x72, 5, 0, 0xF0, 0x99}; lt.write(tx, 5);
  CHECK(lt.readByte(10) == 4);
  CHECK(lt.readByte(10) == -1);                    // timeout xả RX đệm
  LineCollector f; l5.exportText(collect, &f);
  CHECK(f.n == 6);   // tiêu đề + PULSE + RX(1 2) + RX(3) + TX + RX(4)
  CHECK(strstr(f.lines[1], "PULSE 70 120") && strstr(f.lines[2], "RX 01 02") && strstr(f.lines[3], "RX 03") && strstr(f.lines[4], "TX 72 05 00 F0 99") && strstr(f.lines[5], "RX 04"));
  // không có log → trong suốt
  LoggingTransport pass(st, 0); st.i = 0; CHECK(pass.readByte(5) == 1 && pass.write(tx, 5) == 5);
}

static void t_accumulator() {
  ByteAccumulator a; ByteReport r;
  CHECK(!a.report(r));                                  // chưa có khung
  uint8_t f[3] = {1, 2, 3}; a.add(f, 3, 1.0f); CHECK(!a.report(r));   // 1 khung chưa đủ
  a.reset();
  for (int i = 0; i < 20; i++) {
    uint8_t d[4] = {(uint8_t)(i * 5), 0x77, (uint8_t)(200 - i * 5), (uint8_t)((i * 37) % 11)};
    a.add(d, 4, (float)(i * 100));
  }
  CHECK(a.count() == 20 && a.report(r) && r.n == 4);
  CHECK(r.st[0].cls == BC_FOLLOWS && r.st[0].corr > 0.999f);
  CHECK(r.st[1].cls == BC_CONSTANT && r.st[1].distinct == 1);
  CHECK(r.st[2].cls == BC_ANTI && r.st[2].corr < -0.999f);
  CHECK(r.st[3].cls == BC_VARIES);
  CHECK(r.st[0].minV == 0 && r.st[0].maxV == 95 && r.st[0].distinct == 20);
  // control NAN: vẫn có min/max/hằng nhưng không có tương quan
  a.reset(); for (int i = 0; i < 10; i++) { uint8_t d[2] = {(uint8_t)i, 9}; a.add(d, 2, NAN); }
  CHECK(a.report(r) && r.st[0].cls == BC_VARIES && r.st[0].corr == 0 && r.st[1].cls == BC_CONSTANT);
  // control hằng (mẫu số 0) → không chia 0
  a.reset(); for (int i = 0; i < 10; i++) { uint8_t d[1] = {(uint8_t)i}; a.add(d, 1, 5.0f); }
  CHECK(a.report(r) && r.st[0].corr == 0 && r.st[0].cls == BC_VARIES);
  // khung dài hơn kAccBytes bị cắt; khung ngắn nhất quyết định n
  a.reset(); uint8_t big[100]; memset(big, 1, 100); a.add(big, 100, 1); big[0] = 2; a.add(big, 100, 2);
  CHECK(a.report(r) && r.n == kAccBytes);
  a.reset(); uint8_t s1[5] = {1, 2, 3, 4, 5}, s2[3] = {1, 2, 3}; a.add(s1, 5, 1); a.add(s2, 3, 2); CHECK(a.report(r) && r.n == 3);
  CHECK(r.n <= kAccBytes);
  a.add(0, 5, 1); a.add(s1, 0, 1);   // đầu vào rỗng không làm hỏng
}

static void t_manager() {
  // 1) Không có ECU: ES_FAILED + NO_RESPONSE, không treo, không lệnh cấm
  { ScriptTransport st; EcuManager m(st);
    ProbeConfig pc; CHECK(!m.connect(pc));
    CHECK(m.state() == ES_FAILED && m.report().result == PR_NO_RESPONSE);
    EcuSnapshot s; m.snapshot(s);
    CHECK(s.state == ES_FAILED && s.result == PR_NO_RESPONSE && !s.connected && s.attempt > 0 && s.attempt <= PROBE_MAX_WAKE_ATTEMPTS && s.nList == 0);
    CHECK(m.poll() == ST_NOT_CONNECTED);
    CHECK(m.policy().blockedCount() == 0);
    m.disconnect(); EcuSnapshot s2; m.snapshot(s2); CHECK(s2.state == ES_IDLE && s2.seq > s.seq && s2.attempt == 0);
  }
  // 2) ECU mô phỏng của firmware: kết nối, snapshot, DTC, phân tích byte
  { SimEcuTransport sim; EcuManager m(sim);
    struct L { int n; } l = {0};
    m.setListener([](void* u) { ((L*)u)->n++; }, &l);
    ProbeConfig pc; CHECK(m.connect(pc) && m.state() == ES_CONNECTED);
    CHECK(l.n >= 5);
    EcuSnapshot s; m.snapshot(s);
    CHECK(s.state == ES_CONNECTED && s.connected && s.stage == PS_DONE && s.verdict == VERDICT_CONFIDENT && s.layoutUsable);
    CHECK(!strcmp(s.layoutId, "ab2023_t17") && s.nRank == kSnapRank && s.rank[0].score >= s.rank[1].score);
    CHECK(s.ecmValid && s.ecmId[0] == 0x01 && s.nList >= 2 && s.listId[0] == 0x00);
    CHECK(s.attempt == 1 && s.attemptMax == PROBE_MAX_WAKE_ATTEMPTS && s.tblDone == s.tblTotal);
    CHECK(!m.startCalibration() == false);                 // đang kết nối → được phép
    for (int i = 0; i < 40; i++) { m.poll(); sim.delayMs(100); }
    CHECK(m.calibrating() && m.calibrationFrames() >= 35);
    m.stopCalibration(); CHECK(!m.calibrating());
    EcuSnapshot s3; m.snapshot(s3);
    CHECK(s3.calState == 2 && s3.calN >= 16 && s3.calFrames >= 35 && s3.framesRx >= 35);
    CHECK(m.refreshDtc() == ST_OK);
    // cập nhật registry → giao diện
    ui::Data d; fillUiData(m.signals(), d);
    CHECK(d.connected && d.valid[ui::M_RPM] && d.valid[ui::M_ECT] && d.valid[ui::M_BATT]);
    CHECK(d.candidate[ui::M_TPS]);                        // TPS% là CONF_CANDIDATE
    CHECK(!d.candidate[ui::M_BATT] || d.candidate[ui::M_BATT] == false);
    // hủy trước khi chạy: không ảnh hưởng lượt sau (cờ hủy được xóa khi connect)
    m.requestCancel(); CHECK(m.connect(pc) && m.state() == ES_CONNECTED);
  }
  // 3) Hủy giữa chừng bằng listener
  { ScriptTransport st; EcuManager m(st);
    struct C { EcuManager* m; int n; } c = {&m, 0};
    m.setListener([](void* u) { C* x = (C*)u; if (++x->n == 3) x->m->requestCancel(); }, &c);
    ProbeConfig pc; CHECK(!m.connect(pc) && m.report().result == PR_ABORTED && m.state() == ES_FAILED);
  }
  // 4) Verdict NONE → không có tín hiệu hợp lệ nào lên giao diện
  { SignalRegistry r; r.connected = true; r.layoutUsable = false; ui::Data d; fillUiData(r, d);
    bool any = false; for (int i = 0; i < ui::M_COUNT; i++) if (i != ui::M_DTC && d.valid[i]) any = true;
    CHECK(!any && d.connected); }
}


// ---------------------------------------------------------------- LinkInfo + EcuService ----------
struct LogCap {
  bool openOk, endOk, toFile, ended; int begins, lines; std::string all; char first[64], second[64];
  LogCap() : openOk(true), endOk(true), toFile(false), ended(false), begins(0), lines(0) { first[0] = second[0] = 0; }
};
static bool lcBegin(void* u, bool f) { LogCap* c = (LogCap*)u; c->begins++; c->toFile = f; c->ended = false; c->lines = 0; c->all.clear(); return c->openOk; }
static void lcLine(void* u, const char* t) {
  LogCap* c = (LogCap*)u;
  if (c->lines == 0) { strncpy(c->first, t, 63); c->first[63] = 0; }
  if (c->lines == 1) { strncpy(c->second, t, 63); c->second[63] = 0; }
  c->lines++; c->all += t; c->all += "\n";
}
static bool lcEnd(void* u) { LogCap* c = (LogCap*)u; c->ended = true; return c->endOk; }

struct LockCount { int lk, ul; };
static void lockCb(void* u) { ((LockCount*)u)->lk++; }
static void unlockCb(void* u) { ((LockCount*)u)->ul++; }

static void t_linkinfo() {
  static_assert(std::is_trivially_copyable<EcuSnapshot>::value, "EcuSnapshot phải sao chép được bằng memcpy");
  static_assert(std::is_trivially_copyable<ui::LinkInfo>::value, "LinkInfo phải sao chép được bằng memcpy");
  CHECK(sizeof(ui::LinkInfo) < 1400);
  // chép ASCII: dừng ở byte >0x7E hoặc '(', cắt khoảng trắng, không tràn bộ đệm
  { char b[20]; asciiCopy(b, sizeof b, "K2CA-V11-V01 (b\xc3\xa1o c\xc3\xa1o K2C)"); CHECK(!strcmp(b, "K2CA-V11-V01")); }
  { char b[4]; asciiCopy(b, sizeof b, "ABCDEFG"); CHECK(!strcmp(b, "ABC")); }
  { char b[8]; asciiCopy(b, sizeof b, 0); CHECK(b[0] == 0); }
  { char b[8]; asciiCopy(b, sizeof b, "\xc4\x90" "x"); CHECK(b[0] == 0); }
  // ánh xạ trạng thái/kết quả
  for (int st = 0; st < 5; st++)
    for (int pr = 0; pr <= PR_BLOCKED; pr++) {
      EcuSnapshot s; s.state = (uint8_t)st; s.result = (uint8_t)pr; s.stage = PS_WAKE;
      ui::LinkInfo L; fillLinkInfo(s, L);
      CHECK(L.present && L.state == st && L.stage == ui::LG_WAKE);
      static const uint8_t exp[6] = {ui::LF_NONE, ui::LF_STUCK, ui::LF_BUSY, ui::LF_NORESP, ui::LF_ABORT, ui::LF_BLOCK};
      CHECK(L.fail == (st == ES_LOST && pr == PR_OK ? (uint8_t)ui::LF_NORESP : exp[pr]));
    }
  // hướng dẫn: ProbeStage và LinkStage cùng thứ tự
  CHECK((int)PS_PREFLIGHT == (int)ui::LG_PRE && (int)PS_WAKE == (int)ui::LG_WAKE && (int)PS_IDENTIFY == (int)ui::LG_IDENTIFY &&
        (int)PS_TABLES == (int)ui::LG_TABLES && (int)PS_LAYOUT == (int)ui::LG_LAYOUT && (int)PS_DONE == (int)ui::LG_DONE);
  // từ ECU mô phỏng
  SimEcuTransport sim; EcuManager m(sim); ProbeConfig pc; CHECK(m.connect(pc));
  EcuSnapshot s; m.snapshot(s); ui::LinkInfo L; fillLinkInfo(s, L);
  CHECK(L.state == ui::LS_CONNECTED && L.stage == ui::LG_DONE && L.fail == ui::LF_NONE && L.verdict == ui::LV_CONFIDENT);
  CHECK(!strcmp(L.layoutId, "ab2023_t17") && L.nRank == ui::kLinkRank && !strcmp(L.rank[0].id, "ab2023_t17"));
  CHECK(L.ecmValid && L.wakeVariant != 0xFF && L.echo == 1 && L.nList >= 2 && L.primaryTable == 0x17);
  CHECK(L.nConfirmed >= 3 && L.nCandidate >= 1);       // Air Blade 2023: hầu hết đã đối chiếu, TPS% vẫn là ứng viên
  for (int i = 0; i < ui::kLinkRank; i++) for (size_t k = 0; k < sizeof L.rank[i].id; k++) CHECK((unsigned char)L.rank[i].id[k] < 0x80);
  for (size_t k = 0; k < sizeof L.ecmLabel; k++) CHECK((unsigned char)L.ecmLabel[k] < 0x80);
  // chấm điểm bố cục NONE: không có layoutId, không có tín hiệu
  { EcuSnapshot z; z.state = ES_CONNECTED; z.verdict = VERDICT_NONE; ui::LinkInfo Z; fillLinkInfo(z, Z); CHECK(Z.verdict == ui::LV_NONE && !Z.layoutId[0] && Z.nConfirmed == 0); }
}

static void t_service() {
  // 1) ECU mô phỏng đi trọn vòng đời qua dịch vụ
  {
    SimEcuTransport sim; static uint8_t buf[8192];
    EcuService svc(sim, buf, sizeof buf, "sim", true);
    LockCount lc = {0, 0}; svc.setLock(lockCb, unlockCb, &lc);
    LogCap cap; LogIo io; io.begin = lcBegin; io.line = lcLine; io.end = lcEnd; io.user = &cap; svc.setLogIo(io);
    struct P { int n; } paces = {0}; svc.setPace([](void* u) { ((P*)u)->n++; }, &paces);
    ui::Data d; ui::LinkInfo L;
    CHECK(svc.latest(d, L) == 0 && !L.present && L.simulated && !d.connected);
    CHECK(svc.step() == 20);                                     // chưa có lệnh: nhàn rỗi
    CHECK(svc.latest(d, L) == 1 && L.present && L.state == ui::LS_IDLE && L.simulated);
    ProbeConfig pc; svc.postConnect(pc);
    uint32_t sleep = svc.step();
    CHECK(sleep == 150);
    uint32_t seq = svc.latest(d, L);
    CHECK(seq > 5 && paces.n >= 5);                              // tiến độ được xuất bản nhiều lần trong lượt dò
    CHECK(L.state == ui::LS_CONNECTED && L.simulated && !strcmp(L.layoutId, "ab2023_t17") && d.connected && d.valid[ui::M_RPM]);
    for (int i = 0; i < 10; i++) { svc.step(); sim.delayMs(100); }
    svc.latest(d, L); CHECK(L.framesRx >= 10);
    svc.postRefreshDtc(); svc.step(); svc.latest(d, L); CHECK(L.dtcRead);
    svc.postCalibration(true); for (int i = 0; i < 30; i++) { svc.step(); sim.delayMs(100); }
    svc.latest(d, L); CHECK(L.calState == 1 && L.calFrames >= 25 && L.nCal >= 16);
    svc.postCalibration(false); svc.step(); svc.latest(d, L); CHECK(L.calState == 2);
    // nhật ký: Lưu → LittleFS (giả), nội dung khớp những gì đã phát
    svc.postLog(true); svc.step();
    CHECK(svc.takeLogResult() == LOGR_SAVED && svc.takeLogResult() == LOGR_NONE);
    CHECK(cap.toFile && cap.ended && cap.lines > 10 && !strcmp(cap.first, "# source=sim") && !strcmp(cap.second, "# MotoECU rawlog v1"));
    CHECK(cap.all.find(" TX 72 05 00 F0 99") != std::string::npos && cap.all.find(" PULSE 70 120") != std::string::npos);
    CHECK(cap.all.find(" TX 72 05 60") == std::string::npos && cap.all.find("MARK") != std::string::npos);   // không bao giờ phát 0x60
    cap.openOk = false; svc.postLog(true); svc.step(); CHECK(svc.takeLogResult() == LOGR_FAILED);
    cap.openOk = true; cap.endOk = false; svc.postLog(true); svc.step(); CHECK(svc.takeLogResult() == LOGR_FAILED);
    cap.endOk = true; svc.postLog(false); svc.step(); CHECK(svc.takeLogResult() == LOGR_DUMPED && !cap.toFile);
    // Ngắt kết nối: về IDLE, không còn số liệu
    svc.postDisconnect(); svc.step();
    svc.latest(d, L);
    CHECK(L.state == ui::LS_IDLE && !d.connected && !d.valid[ui::M_RPM] && L.nList == 0 && !L.layoutId[0]);
    CHECK(svc.step() == 20);
    // Kết nối rồi Hủy trước khi vòng ECU xử lý → lệnh Kết nối bị bỏ
    svc.postConnect(pc); svc.postCancel(); svc.step(); svc.latest(d, L);
    CHECK(L.state == ui::LS_IDLE);
    // khóa luôn cân bằng
    CHECK(lc.lk == lc.ul && lc.lk > 20);
    // không có byte lạ nào chạm cấm trên dây (SafetyPolicy đứng sau log)
    CHECK(svc.manager().policy().blockedCount() == 0);
  }
  // 2) Không có ECU: kết nối thất bại, báo đúng lý do, không treo
  {
    ScriptTransport st; static uint8_t buf[2048];
    EcuService svc(st, buf, sizeof buf, "kline", false);
    ProbeConfig pc; svc.postConnect(pc); svc.step();
    ui::Data d; ui::LinkInfo L; svc.latest(d, L);
    CHECK(L.state == ui::LS_FAILED && L.fail == ui::LF_NORESP && !L.simulated && L.attempt > 0 && !d.connected);
    CHECK(svc.step() == 20);
    // Kết nối lại sau thất bại
    svc.postConnect(pc); svc.step(); svc.latest(d, L); CHECK(L.state == ui::LS_FAILED);
  }
  // 3) Hủy giữa lượt dò từ luồng giao diện (mô phỏng bằng hàm pace)
  {
    ScriptTransport st; static uint8_t buf[2048];
    EcuService svc(st, buf, sizeof buf, "kline", false);
    struct H { EcuService* s; int n; } h = {&svc, 0};
    svc.setPace([](void* u) { H* x = (H*)u; if (++x->n == 4) x->s->postCancel(); }, &h);
    ProbeConfig pc; svc.postConnect(pc); svc.step();
    ui::Data d; ui::LinkInfo L; svc.latest(d, L);
    CHECK(L.state == ui::LS_FAILED && L.fail == ui::LF_ABORT && L.attempt < 6);
  }
  // 4) Đích log chưa gắn → báo thất bại, không crash
  {
    SimEcuTransport sim; static uint8_t buf[512];
    EcuService svc(sim, buf, sizeof buf, "sim", true);
    svc.postLog(true); svc.step(); CHECK(svc.takeLogResult() == LOGR_FAILED);
  }
}

static void t_switch() {
  // SwitchTransport chuyển tiếp đúng nguồn; EcuService gọi hook TRƯỚC khi connect và gắn nhãn nguồn theo backend.
  static uint8_t buf[8192];
  SimEcuTransport sim; ScriptTransport real;
  SwitchTransport sw(sim, real);
  CHECK(sw.selected() == 0);
  sim.delayMs(50); uint32_t a = sim.nowMs();
  CHECK(sw.nowMs() == a);                       // đang chọn mô phỏng
  sw.select(1); CHECK(sw.selected() == 1 && sw.nowMs() == real.nowMs());
  sw.select(7); CHECK(sw.selected() == 1);      // giá trị lạ → coi là 1 (bool)
  sw.select(0);
  struct H { SwitchTransport* sw; int calls; uint8_t last; } h = {&sw, 0, 9};
  EcuService svc(sw, buf, sizeof buf, "sim", true);
  svc.setBackendHook([](void* u, uint8_t b) { H* p = (H*)u; p->calls++; p->last = b; p->sw->select(b); }, &h);
  LogCap cap; LogIo io; io.begin = lcBegin; io.line = lcLine; io.end = lcEnd; io.user = &cap; svc.setLogIo(io);
  ProbeConfig pc;
  CHECK(h.calls == 0);
  svc.postConnect(pc, 0); svc.step();
  ui::Data d; ui::LinkInfo L; svc.latest(d, L);
  CHECK(h.calls == 1 && h.last == 0 && sw.selected() == 0 && L.simulated && L.state == ui::LS_CONNECTED);
  svc.postLog(true); svc.step(); CHECK(!strcmp(cap.first, "# source=sim"));
  svc.postDisconnect(); svc.step();
  svc.setRetryRounds(1);                          // thật ra máy dò mãi; bản thử chỉ một lượt
  svc.postConnect(pc, 1); svc.step();             // nguồn "thật" = ScriptTransport không có ECU → thất bại, nhưng đã chọn đúng backend
  svc.latest(d, L);
  CHECK(h.calls == 2 && h.last == 1 && sw.selected() == 1 && !L.simulated && L.state == ui::LS_FAILED && !d.connected);
  svc.postLog(true); svc.step(); CHECK(!strcmp(cap.first, "# source=kline"));
  svc.postConnect(pc, 1); svc.postCancel(); svc.step();   // hủy trước khi xử lý: hook không được gọi
  CHECK(h.calls == 2);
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

static void t_power_button() {
  typedef PowerButton PB;
  { // nhả nút bật máy rồi giữ 2 s → LONG_PRESS, nhả → SHUTDOWN
    PB b(1500); uint32_t t = 1000;
    CHECK(b.update(true, t) == PB::NONE);                       // nút bật máy còn đang giữ lúc khởi động
    for (t = 1010; t < 3000; t += 10) CHECK(b.update(true, t) == PB::NONE);   // giữ lâu cũng KHÔNG tính
    for (t = 3000; t < 3100; t += 10) CHECK(b.update(false, t) == PB::NONE);  // nhả
    int lp = 0, sd = 0; uint32_t t0 = 4000;
    for (t = t0; t < t0 + 2000; t += 10) { PB::Event e = b.update(true, t); lp += e == PB::LONG_PRESS; sd += e == PB::SHUTDOWN; }
    CHECK(lp == 1 && sd == 0 && b.armed());
    int sdAt = -1;
    for (t = t0 + 2000; t < t0 + 2200; t += 10) if (b.update(false, t) == PB::SHUTDOWN) sdAt = (int)(t - (t0 + 2000));
    CHECK(sdAt >= 30 && sdAt <= 40);                            // chỉ tắt sau khi nhả ổn định (chống dội)
    CHECK(!b.armed());
  }
  { // nhấn ngắn không tắt
    PB b(1500); uint32_t t = 500;
    for (; t < 700; t += 10) b.update(false, t);
    int ev = 0;
    for (uint32_t u = t; u < t + 800; u += 10) ev += b.update(true, u) != PB::NONE;
    for (uint32_t u = t + 800; u < t + 1000; u += 10) { PB::Event e = b.update(false, u); ev += e == PB::LONG_PRESS || e == PB::SHUTDOWN; }
    CHECK(ev == 0);
  }
  { // dội phím: nhả rất ngắn trong lúc giữ không làm mất lần giữ
    PB b(1500); uint32_t t = 100; for (; t < 300; t += 10) b.update(false, t);
    int lp = 0;
    for (uint32_t u = 300; u < 2200; u += 10) lp += b.update(!(u == 1000 || u == 1010), u) == PB::LONG_PRESS;
    CHECK(lp == 1);
  }
  { // khởi động mà nút không giữ: nhấn ngay lập tức được tính
    PB b(1000); uint32_t t = 0; int lp = 0;
    for (; t < 100; t += 10) b.update(false, t);
    for (; t < 1500; t += 10) lp += b.update(true, t) == PB::LONG_PRESS;
    CHECK(lp == 1);
  }
  { // tắt không thành công → reset() phải đợi nhả lại trước khi tính tiếp
    PB b(500); uint32_t t = 100; for (; t < 200; t += 10) b.update(false, t);
    for (; t < 900; t += 10) b.update(true, t);
    CHECK(b.armed());
    b.reset();
    int ev = 0; for (; t < 2000; t += 10) ev += b.update(true, t) != PB::NONE;
    CHECK(ev == 0);
  }
  { // tràn bộ đếm millis (uint32) không làm hỏng
    PB b(1500); uint32_t t = 0xFFFFFF00u; int lp = 0, sd = 0;
    for (int i = 0; i < 10; i++, t += 10) b.update(false, t);
    for (int i = 0; i < 200; i++, t += 10) { PB::Event e = b.update(true, t); lp += e == PB::LONG_PRESS; }
    for (int i = 0; i < 10; i++, t += 10) sd += b.update(false, t) == PB::SHUTDOWN;
    CHECK(lp == 1 && sd == 1);
  }
  { // tắt ngay khi giữ đủ 2 s (không cần nhả); chỉ báo một lần dù giữ tiếp
    PB b(2000, 40, true); uint32_t t = 100; for (; t < 300; t += 10) b.update(false, t);
    int sd = 0, lp = 0, sdAt = -1; uint32_t t0 = t;
    for (; t < t0 + 5000; t += 10) {
      PB::Event e = b.update(true, t);
      if (e == PB::SHUTDOWN) { sd++; if (sdAt < 0) sdAt = (int)(t - t0); }
      lp += e == PB::LONG_PRESS;
    }
    CHECK(sd == 1 && lp == 0 && sdAt >= 2000 && sdAt <= 2010);
    for (uint32_t u = t; u < t + 200; u += 10) CHECK(b.update(false, u) == PB::NONE);   // nhả: không báo thêm
  }
  { // chế độ tắt ngay: giữ 1,5 s rồi nhả KHÔNG tắt; nhấn ngắn vẫn là SHORT_PRESS
    PB b(2000, 40, true); uint32_t t = 100; for (; t < 300; t += 10) b.update(false, t);
    int sd = 0;
    for (uint32_t u = t; u < t + 1500; u += 10) sd += b.update(true, u) == PB::SHUTDOWN;
    for (uint32_t u = t + 1500; u < t + 1800; u += 10) sd += b.update(false, u) == PB::SHUTDOWN;
    CHECK(sd == 0);
    PB c(2000, 40, true); t = 100; for (; t < 300; t += 10) c.update(false, t);
    int sp = 0;
    for (uint32_t u = t; u < t + 300; u += 10) c.update(true, u);
    for (uint32_t u = t + 300; u < t + 600; u += 10) sp += c.update(false, u) == PB::SHORT_PRESS;
    CHECK(sp == 1);
  }
}

static void t_update() {
  using namespace moto::fwpkg;
  { // số bản
    CHECK(parseVersion("fw-1.1.0") == ((1u << 16) | (1u << 8) | 0));
    CHECK(parseVersion("v2.10.3") == ((2u << 16) | (10u << 8) | 3));
    CHECK(parseVersion("1.2") == ((1u << 16) | (2u << 8)));
    CHECK(parseVersion("") == 0 && parseVersion("abc") == 0 && parseVersion(nullptr) == 0 && parseVersion("1.999.0") == 0);
    CHECK(parseVersion("1.2.0") > parseVersion("1.1.9") && parseVersion("1.10.0") > parseVersion("1.9.0"));
    char b[16];
    versionStr(parseVersion("fw-12.0.7"), b, sizeof b);
    CHECK(!strcmp(b, "12.0.7"));
    versionStr(0, b, sizeof b);
    CHECK(!strcmp(b, "0.0.0"));
  }
  { // đầu gói
    uint8_t h[kHdrLen];
    memset(h, 0, sizeof h);
    memcpy(h, "OCFW", 4); h[4] = 1; h[5] = kChipEsp32S3;
    uint32_t sz = 1800000, ver = (1u << 16) | (2u << 8);
    memcpy(h + 8, &sz, 4); memcpy(h + 12, &ver, 4);   // máy thử là little-endian như ESP32
    memcpy(h + 48, "MOTOECU", 7);
    memset(h + 16, 0xAB, 32); memset(h + 64, 0xCD, 64);
    Header hd;
    CHECK(parse(h, 0x1F0000, hd) == E_OK && hd.imageSize == sz && hd.version == ver && hd.sha[0] == 0xAB && hd.sig[63] == 0xCD);
    CHECK(parse(h, 1000000, hd) == E_SIZE);                       // lớn hơn khe
    uint8_t g[kHdrLen]; memcpy(g, h, sizeof g);
    g[0] = 'X'; CHECK(parse(g, 0x1F0000, hd) == E_MAGIC);
    memcpy(g, h, sizeof g); g[4] = 2; CHECK(parse(g, 0x1F0000, hd) == E_FORMAT);
    memcpy(g, h, sizeof g); g[5] = 5; CHECK(parse(g, 0x1F0000, hd) == E_CHIP);
    memcpy(g, h, sizeof g); memcpy(g + 48, "OTHER", 6); CHECK(parse(g, 0x1F0000, hd) == E_PRODUCT);
    memcpy(g, h, sizeof g); uint32_t tiny = 10; memcpy(g + 8, &tiny, 4); CHECK(parse(g, 0x1F0000, hd) == E_SIZE);
  }
  { // latest.json
    const char* j = R"JS({
     "version": "1.2.0",
     "file": "oc-1.2.0.ocfw",
     "size": 1816912,
     "notes": "a \"b\""
    })JS";
    char v[32];
    CHECK(jsonGet(j, "version", v, sizeof v) == 5 && !strcmp(v, "1.2.0"));
    CHECK(jsonGet(j, "file", v, sizeof v) && !strcmp(v, "oc-1.2.0.ocfw"));
    CHECK(jsonGet(j, "size", v, sizeof v) && !strcmp(v, "1816912"));
    CHECK(jsonGet(j, "notes", v, sizeof v) && !strcmp(v, "a \"b\""));
    CHECK(jsonGet(j, "missing", v, sizeof v) == 0);
    char small[4];
    CHECK(jsonGet(j, "file", small, sizeof small) == 3);          // cắt gọn, không tràn
  }
  { // tên tệp từ máy chủ không được chứa đường dẫn lạ
    CHECK(safeFileName("oc-1.2.0.ocfw"));
    CHECK(!safeFileName("../evil.ocfw") && !safeFileName("a/b.ocfw") && !safeFileName("http://x.ocfw") && !safeFileName(".hidden"));
    CHECK(!safeFileName("") && !safeFileName("a b.ocfw") && !safeFileName("x..y.ocfw"));
  }
}


// diff_push.h: đẩy vùng đổi ra panel phải TÁI TẠO ĐÚNG khung mới (bóng sau khi chép các vùng = khung mới), kể cả khi thiếu chỗ chứa hình chữ nhật
static void t_diffpush() {
  const int W = 480, H = 320;
  std::vector<uint16_t> cur((size_t)W * H), shadow((size_t)W * H);
  uint32_t seed = 12345;
  auto rnd = [&]() { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
  for (auto& v : cur) v = (uint16_t)rnd();
  shadow = cur;
  ui::DPRect out[64];
  CHECK(ui::dpDiff(cur.data(), shadow.data(), W, {0, 0, W, H}, out, 64) == 0);   // không đổi → không đẩy gì
  CHECK(ui::dpChangedPercent(cur.data(), shadow.data(), W, {0, 0, W, H}) == 0);   // giống hệt → 0%
  { std::vector<uint16_t> other((size_t)W * H);
    for (size_t i = 0; i < other.size(); i++) other[i] = (uint16_t)(cur[i] ^ 0x1);
    CHECK(ui::dpChangedPercent(cur.data(), other.data(), W, {0, 0, W, H}) == 100);   // đổi hết → 100%
    other = cur;
    for (int y = 0; y < H; y++) for (int x = 0; x < W / 2; x++) other[(size_t)y * W + x] ^= 1;   // nửa trái đổi → ~50%
    const int pc = ui::dpChangedPercent(cur.data(), other.data(), W, {0, 0, W, H});
    CHECK(pc >= 45 && pc <= 55);
  }
  for (int round = 0; round < 200; round++) {
    const int k = 1 + (int)(rnd() % 6);
    for (int i = 0; i < k; i++) {   // vài mảng đổi ngẫu nhiên (kể cả 1 điểm ảnh, sát mép phải/dưới)
      const int w = 1 + (int)(rnd() % 90), h = 1 + (int)(rnd() % 60);
      const int x = (int)(rnd() % (W - w + 1)), y = (int)(rnd() % (H - h + 1));
      for (int yy = y; yy < y + h; yy++) for (int xx = x; xx < x + w; xx++) cur[(size_t)yy * W + xx] = (uint16_t)rnd();
    }
    const int maxOut = (round % 3 == 0) ? 2 : 64;   // thiếu chỗ: phải gộp mà vẫn phủ hết
    const int n = ui::dpDiff(cur.data(), shadow.data(), W, {0, 0, W, H}, out, maxOut);
    CHECK(n <= maxOut);
    for (int i = 0; i < n; i++) {
      CHECK(out[i].x >= 0 && out[i].y >= 0 && out[i].x + out[i].w <= W && out[i].y + out[i].h <= H && out[i].w > 0 && out[i].h > 0);
      ui::dpCommit(cur.data(), shadow.data(), W, out[i]);
    }
    CHECK(shadow == cur);
  }
  // chỉ xét một vùng con: ngoài vùng không bị đụng tới
  std::vector<uint16_t> a((size_t)W * H, 7), b((size_t)W * H, 7);
  a[(size_t)10 * W + 10] = 1; a[(size_t)200 * W + 300] = 2;
  const int n = ui::dpDiff(a.data(), b.data(), W, {0, 0, 100, 100}, out, 64);
  CHECK(n == 1 && out[0].x <= 10 && out[0].x + out[0].w > 10 && out[0].y <= 10 && out[0].y + out[0].h > 10);
}

int main() {
  t_codec(); t_safety(); t_decode_real(); t_scorer(); t_calibration_guard(); t_analyzer(); t_framelog(); t_accumulator(); t_manager(); t_linkinfo(); t_service(); t_switch(); t_profiles(); t_status(); t_power_button(); t_update(); t_diffpush();
  printf("unit_tests: %d đạt, %d trượt\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
