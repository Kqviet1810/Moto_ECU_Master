// dut_runner.cpp - "máy đọc" (DUT = device under test) chạy trên PC: dùng NGUYÊN lõi firmware (src/), chỉ thay transport bằng
// StdioTransport nói chuyện RPC (văn bản, đồng hồ ảo) với bộ giả lập ECU ĐỘC LẬP viết bằng Python (tools/ecu_sim).
// Giao thức RPC (một dòng/lệnh, bộ giả lập trả lời một dòng):
//   NOW→T <ms> | DELAY <ms>→OK | LINE→L <0|1|-1> | IDLE <ms>→OK | WAKE <lo> <hi>→OK | BAUD <n>→OK
//   TX <hex>→OK | RX <timeout>→B <byte>|TO | FLUSH→OK ;  cuối cùng DUT in "RESULT <json>".
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include "../../firmware/MotoECU/src/core/ecu_manager.h"
#include "../../firmware/MotoECU/src/transport/frame_log.h"

using namespace moto;

static bool rpc(const std::string& line, std::string& reply) {
  fputs(line.c_str(), stdout);
  fputc('\n', stdout);
  fflush(stdout);
  char buf[512];
  if (!fgets(buf, sizeof(buf), stdin)) return false;
  reply = buf;
  while (!reply.empty() && (reply.back() == '\n' || reply.back() == '\r')) reply.pop_back();
  return true;
}

class StdioTransport : public ITransport {
 public:
  uint32_t nowMs() {
    std::string r;
    if (!rpc("NOW", r)) exit(3);
    return (uint32_t)strtoul(r.c_str() + 2, 0, 10);
  }
  void delayMs(uint32_t ms) { simple("DELAY " + std::to_string(ms)); }
  int lineLevel() {
    std::string r;
    if (!rpc("LINE", r)) exit(3);
    return atoi(r.c_str() + 2);
  }
  void idleHigh(uint32_t ms) { simple("IDLE " + std::to_string(ms)); }
  void wakePulse(uint32_t lo, uint32_t hi) { simple("WAKE " + std::to_string(lo) + " " + std::to_string(hi)); }
  bool configure(uint32_t baud) { simple("BAUD " + std::to_string(baud)); return true; }
  size_t write(const uint8_t* d, size_t n) {
    std::string h = "TX ";
    char t[4];
    for (size_t i = 0; i < n; i++) { snprintf(t, sizeof(t), "%02X", d[i]); h += t; }
    simple(h);
    return n;
  }
  int readByte(uint32_t timeoutMs) {
    std::string r;
    if (!rpc("RX " + std::to_string(timeoutMs), r)) exit(3);
    if (r[0] == 'B') return atoi(r.c_str() + 2);
    return -1;
  }
  void flushRx() { simple("FLUSH"); }

 private:
  void simple(const std::string& s) {
    std::string r;
    if (!rpc(s, r)) exit(3);
  }
};

static std::string hexs(const uint8_t* d, size_t n) {
  std::string s;
  char t[4];
  for (size_t i = 0; i < n; i++) { snprintf(t, sizeof(t), "%02x", d[i]); s += t; }
  return s;
}
static std::string lower(const char* s) {
  std::string r = s;
  for (size_t i = 0; i < r.size(); i++) if (r[i] >= 'A' && r[i] <= 'Z') r[i] = r[i] - 'A' + 'a';
  return r;
}
static const char* tblName(TableState s) {
  switch (s) {
    case TBL_DATA: return "DATA";
    case TBL_EMPTY: return "EMPTY";
    case TBL_SILENT: return "SILENT";
    case TBL_BAD: return "BAD";
    default: return "UNKNOWN";
  }
}

static void printDtc(const char* key, const honda::DtcPage& p, bool last) {
  printf("\"%s\":[", key);
  for (int i = 0; i < p.count; i++) printf("%s[%d,%d]", i ? "," : "", p.main[i], p.sub[i]);
  printf("]%s", last ? "" : ",");
}

int main(int argc, char** argv) {
  ProbeConfig cfg;
  int pollN = 0;
  bool attack = false;
  const char* logPath = 0;
  int calN = 0, cancelAfter = -1, logCap = 32768;
  bool dtcRefresh = false;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--year") && i + 1 < argc) cfg.hintYear = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--sweep")) cfg.sweepAll = true;
    else if (!strcmp(argv[i], "--max-attempts") && i + 1 < argc) cfg.maxAttempts = (uint8_t)atoi(argv[++i]);
    else if (!strcmp(argv[i], "--frames") && i + 1 < argc) cfg.captureFrames = (uint8_t)atoi(argv[++i]);
    else if (!strcmp(argv[i], "--poll") && i + 1 < argc) pollN = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--attack")) attack = true;
    else if (!strcmp(argv[i], "--log") && i + 1 < argc) logPath = argv[++i];
    else if (!strcmp(argv[i], "--log-cap") && i + 1 < argc) logCap = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--dtc-refresh")) dtcRefresh = true;
    else if (!strcmp(argv[i], "--calibrate") && i + 1 < argc) calN = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--cancel-after") && i + 1 < argc) cancelAfter = atoi(argv[++i]);
  }

  static StdioTransport io;   // static như trên thiết bị: ProbeReport lớn không nằm trên stack
  static uint8_t logBuf[32768];
  static FrameLog flog(logBuf, sizeof(logBuf));
  if (logCap > 0 && logCap < (int)sizeof(logBuf)) flog = FrameLog(logBuf, (size_t)logCap);
  static LoggingTransport lt(io, &flog);   // dưới SafetyTransport: chỉ ghi những gì thật sự ra/vào dây
  static EcuManager mgr(lt);
  static EcuSnapshot lastSnap;
  struct Ctx { EcuManager* m; int count; int cancelAt; int snaps; } ctx = {&mgr, 0, cancelAfter, 0};
  mgr.setListener([](void* u) {
    Ctx* c = static_cast<Ctx*>(u);
    c->m->snapshot(lastSnap);
    c->snaps++;
    if (++c->count == c->cancelAt) c->m->requestCancel();
  }, &ctx);

  if (attack) {
    // Thử phát toàn bộ lệnh bị cấm qua session → SafetyTransport phải chặn hết, không byte nào ra dây.
    Frame resp;
    uint8_t req[16];
    uint32_t blockedSeen = 0, tried = 0;
    struct Case { uint8_t svc; uint8_t a[4]; uint8_t na; } cases[] = {
        {0x60, {0x01}, 1}, {0x60, {0x03}, 1}, {0x3B, {0x00, 0x00}, 2}, {0x31, {0x01}, 1}, {0x10, {0x81}, 1},
        {0x2E, {0x01, 0x02}, 2}, {0x75, {0x01}, 1}, {0x76, {0x01}, 1}, {0x00, {0xF1}, 1}, {0x71, {}, 0},
        {0x73, {0x00}, 1}, {0x74, {0x0C}, 1}, {0x61, {0x01}, 1}, {0x80, {0x01}, 1}, {0x77, {0x01}, 1},
        {0xFF, {0xFF}, 1},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
      size_t n = honda::buildRequest(req, sizeof(req), cases[i].svc, cases[i].a, cases[i].na);
      Status s = mgr.session().request(req, n, resp);
      tried++;
      if (s == ST_BLOCKED) blockedSeen++;
    }
    // Khung hỏng checksum / độ dài sai / header sai
    uint8_t bad1[] = {0x72, 0x05, 0x71, 0x17, 0x00};
    uint8_t bad2[] = {0x72, 0x06, 0x71, 0x17, 0x01};
    uint8_t bad3[] = {0x73, 0x05, 0x71, 0x17, 0x00};
    uint8_t bad4[] = {0xFE, 0x04, 0x72, 0x00};
    const uint8_t* bads[] = {bad1, bad2, bad3, bad4};
    size_t badn[] = {5, 5, 5, 4};
    for (int i = 0; i < 4; i++) {
      Status s = mgr.session().request(bads[i], badn[i], resp);
      tried++;
      if (s == ST_BLOCKED) blockedSeen++;
    }
    printf("RESULT {\"attack\":true,\"tried\":%u,\"blocked_seen\":%u,\"policy_blocked\":%u,\"policy_allowed\":%u}\n", tried,
           blockedSeen, mgr.policy().blockedCount(), mgr.policy().allowedCount());
    fflush(stdout);
    return 0;
  }

  mgr.connect(cfg);
  int pollOk = 0;
  if (calN > 0) mgr.startCalibration();
  for (int i = 0; i < pollN + calN; i++) {
    if (mgr.poll() == ST_OK) pollOk++;
    io.delayMs(100);
  }
  if (calN > 0) mgr.stopCalibration();
  if (dtcRefresh) mgr.refreshDtc();
  EcuSnapshot fin;
  mgr.snapshot(fin);
  lt.flushRxLog();
  if (logPath) {
    FILE* lf = fopen(logPath, "w");
    if (lf) {
      flog.exportText([](void* f, const char* ln) { fprintf((FILE*)f, "%s\n", ln); }, lf);
      fclose(lf);
    }
  }
  const ProbeReport& r = mgr.report();
  const SignalRegistry& sg = mgr.signals();

  printf("RESULT {");
  printf("\"result\":\"%s\",\"reached\":\"%s\",\"line\":%d,\"passive\":%d,", probeResultName(r.result), probeStageName(r.reached),
         r.lineLevel, r.passiveBytes);
  printf("\"connected\":%s,\"state\":%d,", r.connected ? "true" : "false", (int)mgr.state());
  printf("\"attempts\":[");
  for (int i = 0; i < r.attemptCount; i++) {
    const WakeAttempt& a = r.attempts[i];
    printf("%s{\"v\":%d,\"t\":%d,\"ws\":\"%s\",\"is\":\"%s\",\"reply\":%s,\"echo\":%s}", i ? "," : "", a.variant, a.timing,
           statusName(a.wakeStatus), statusName(a.initStatus), a.gotWakeReply ? "true" : "false", a.echoSeen ? "true" : "false");
  }
  printf("],\"wake_variant\":%d,\"timing\":%d,\"echo_known\":%s,\"echo_seen\":%s,", r.wakeVariant, r.timingIdx,
         r.echoKnown ? "true" : "false", r.echoSeen ? "true" : "false");
  printf("\"ecm\":\"%s\",\"ecm_label\":\"%s\",\"profile\":\"%s\",", hexs(r.ecmId, r.ecmLen).c_str(),
         r.ecmEntry ? r.ecmEntry->label : "", r.profile ? r.profile->id : "");
  printf("\"tables\":{");
  bool first = true;
  for (int i = 0; i < 256; i++) {
    if (r.tables[i].state == TBL_UNKNOWN) continue;
    printf("%s\"%02x\":[\"%s\",%d]", first ? "" : ",", i, tblName(r.tables[i].state), r.tables[i].len);
    first = false;
  }
  printf("},\"n_data\":%d,\"n_empty\":%d,\"n_silent\":%d,\"n_bad\":%d,\"sweep_aborted\":%s,\"reconnects\":%u,", r.nData, r.nEmpty,
         r.nSilent, r.nBad, r.sweepAborted ? "true" : "false", (unsigned)r.reconnects);
  printf("\"primary\":%d,\"verdict\":\"%s\",\"layout\":\"%s\",\"frames\":%d,\"ranking\":[", r.primaryTable,
         verdictName(r.score.verdict), r.score.best ? r.score.best->id : "", r.frames.count);
  for (int i = 0; i < r.score.n; i++)
    printf("%s{\"id\":\"%s\",\"score\":%d,\"viol\":%d}", i ? "," : "", r.score.ranked[i].layout->id, r.score.ranked[i].score,
           r.score.ranked[i].violations);
  printf("],\"signals\":{");
  first = true;
  for (int i = 0; i < SGN_COUNT; i++) {
    if (!sg.s[i].valid) continue;
    printf("%s\"%s\":{\"v\":%.4f,\"conf\":%d}", first ? "" : ",", lower(signalName((SignalId)i)).c_str(), sg.s[i].v, (int)sg.s[i].conf);
    first = false;
  }
  printf("},\"poll_ok\":%d,\"layout_confident\":%s,", pollOk, sg.layoutConfident ? "true" : "false");
  printf("\"dtc_read\":%s,", r.dtcRead ? "true" : "false");
  printDtc("dtc_cur", sg.dtcCur, false);
  printDtc("dtc_stored", sg.dtcSto, false);
  printf("\"layout_usable\":%s,\"state\":%d,\"snaps\":%d,\"snap\":{\"state\":%d,\"stage\":%d,\"result\":%d,\"attempt\":%d,\"attempt_max\":%d,"
         "\"n_list\":%d,\"verdict\":%d,\"n_rank\":%d,\"tbl_done\":%d,\"tbl_total\":%d,\"frames_rx\":%u,\"cal_state\":%d,\"cal_frames\":%d,\"ecm_valid\":%s},",
         sg.layoutUsable ? "true" : "false", (int)mgr.state(), ctx.snaps, fin.state, fin.stage, fin.result, fin.attempt, fin.attemptMax,
         fin.nList, fin.verdict, fin.nRank, fin.tblDone, fin.tblTotal, (unsigned)fin.framesRx, fin.calState, fin.calFrames,
         fin.ecmValid ? "true" : "false");
  printf("\"last_snap_seq\":%u,\"log_records\":%u,\"log_dropped\":%u,", (unsigned)lastSnap.seq, (unsigned)flog.records(), (unsigned)flog.dropped());
  printf("\"cal\":[");
  for (int i = 0; i < fin.calN; i++)
    printf("%s[%d,%d,%d,%d]", i ? "," : "", fin.cal[i].mn, fin.cal[i].mx, fin.cal[i].corr100, fin.cal[i].cls);
  printf("],");
  printf("\"policy_blocked\":%u,\"policy_allowed\":%u,\"elapsed_ms\":%u}\n", mgr.policy().blockedCount(), mgr.policy().allowedCount(),
         (unsigned)(r.endMs - r.startMs));
  fflush(stdout);
  return 0;
}
