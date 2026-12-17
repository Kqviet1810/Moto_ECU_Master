// device_native.cpp - "thiết bị" chạy trên PC, dùng ĐÚNG mã giao thức của firmware, nói chuyện qua stdin/stdout.
// Dùng để thử đầu cuối trang web (tools/web_tests) và công cụ DevLink (tools/dev) khi chưa có board. Chỉ Linux/WSL.
//   device_native link [--trusted]                        giao thức web (docs/11) trên ECU mô phỏng
//   device_native devlink <mã bí mật> <tệp ghi firmware>  kênh phát triển (docs/13): có cả ECU mô phỏng chạy thật, luồng vết và thẻ nhớ (trong RAM)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <sys/select.h>
#include <time.h>
#include <unistd.h>

#include "dev/devlink_session.h"
#include "dev/log_ring.h"
#include "dev/trace.h"
#include "mem_fs.h"
#include "storage/recorder.h"
#include "storage/storage_api.h"
#include "storage/store.h"
#include "link/link_server.h"
#include "services/ecu_service.h"
#include "transport/sim_ecu_transport.h"

using namespace moto;

static uint32_t nowMs() {
  timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (uint32_t)(t.tv_sec * 1000ull + t.tv_nsec / 1000000);
}

static bool writeAll(const uint8_t* d, size_t n) {
  while (n) {
    ssize_t w = write(1, d, n);
    if (w <= 0) return false;
    d += w;
    n -= (size_t)w;
  }
  return true;
}

// Chờ tối đa ms rồi đọc stdin. -1 = đầu kia đã đóng, 0 = chưa có gì.
static int readStdin(uint8_t* buf, size_t cap, int ms) {
  fd_set f;
  FD_ZERO(&f);
  FD_SET(0, &f);
  timeval tv = {ms / 1000, (ms % 1000) * 1000};
  if (select(1, &f, 0, 0, &tv) <= 0) return 0;
  ssize_t n = read(0, buf, cap);
  return n > 0 ? (int)n : -1;
}

// ---------------------------------------------------------------- giao thức web ----------
struct StdoutSink : link::Sink {
  bool send(const uint8_t* d, size_t n, bool) { return writeAll(d, n); }
};

struct PcHost : link::Host {
  EcuService* svc;
  uint32_t lastSeq, pubAt;
  link::NetConfig cfg;
  PcHost() : svc(0), lastSeq(0), pubAt(0) {
    memset(&cfg, 0, sizeof cfg);
    cfg.ble = true;
    strcpy(cfg.apSsid, "MotoECU-PC01");
    strcpy(cfg.apPass, "abcd2345ef");
    strcpy(cfg.host, "motoecu-pc01.local");
  }
  uint32_t nowMs() { return ::nowMs(); }
  uint32_t snapshot(ui::Data& d, ui::LinkInfo& l, uint32_t& age) {
    uint32_t s = svc->latest(d, l);
    if (s != lastSeq) { lastSeq = s; pubAt = ::nowMs(); }
    age = ::nowMs() - pubAt;
    return s;
  }
  void ecuCommand(link::EcuCmd c) {
    ProbeConfig pc;
    if (c == link::ECU_CONNECT_SIM || c == link::ECU_CONNECT_KLINE) svc->postConnect(pc, c == link::ECU_CONNECT_KLINE);
    else if (c == link::ECU_DISCONNECT) svc->postDisconnect();
    else if (c == link::ECU_CANCEL) svc->postCancel();
    else svc->postRefreshDtc();
  }
  const char* deviceName() { return "MotoECU-PC01"; }
  const char* pairKey() { return "TEST2345"; }
  const char* fwVersion() { return "pc-0.4.0"; }
  void stats(link::DeviceStats& s) {
    memset(&s, 0, sizeof s);
    s.uptimeS = ::nowMs() / 1000;
  }
  bool hasConfig() { return true; }
  void getConfig(link::NetConfig& c) { c = cfg; }
  bool setConfig(const link::NetConfigSet& s) {
    if (s.ble >= 0) cfg.ble = s.ble != 0;
    if (s.wifi >= 0) cfg.wifi = (uint8_t)s.wifi;
    if (s.usb >= 0) cfg.usb = (uint8_t)s.usb;
    if (s.hasSsid) strcpy(cfg.ssid, s.ssid);
    if (s.hasPass) cfg.passSet = s.pass[0] != 0;
    cfg.rebootNeeded = true;
    return true;
  }
};

static link::Server* g_server = 0;

static int runLink(bool trusted) {
  static uint8_t logBuf[32 * 1024];
  SimEcuTransport sim;
  EcuService svc(sim, logBuf, sizeof logBuf, "sim", true);
  PcHost host;
  host.svc = &svc;
  link::Server server(host);
  g_server = &server;
  // ECU mô phỏng chạy theo đồng hồ ảo: ngủ một chút mỗi bước dò để trang kịp thấy tiến trình.
  svc.setPace([](void* u) {
    EcuService* s = (EcuService*)u;
    if (s->manager().state() == ES_PROBING) { usleep(20000); g_server->tick(); }
  }, &svc);
  StdoutSink sink;
  int id = server.attach(&sink, trusted);
  uint32_t next = 0;
  uint8_t buf[512];
  for (;;) {
    int n = readStdin(buf, sizeof buf, 5);
    if (n < 0) return 0;
    if (n > 0) server.receive(id, buf, (size_t)n);
    uint32_t now = nowMs();
    if ((int32_t)(now - next) >= 0) {
      // Giống firmware: nhịp đọc ECU co theo tần số trang yêu cầu (tối thiểu 20 ms).
      uint8_t hz = server.maxHz();
      if (hz) svc.setPollMs(link::pollMsFor(hz));
      next = now + svc.step();
    }
    server.tick();
  }
}

// ---------------------------------------------------------------- DevLink ----------
struct PcTarget : dev::Target {
  std::string tok, path, err;
  dev::LogRing ring;
  uint8_t ringBuf[4096];
  FILE* f;
  dev::Tracer* tracer;
  store::StorageApi* api;
  PcTarget() : f(0), tracer(0), api(0) { ring.begin(ringBuf, sizeof ringBuf); }
  void note(const std::string& s) { ring.write((const uint8_t*)s.data(), s.size()); }
  void random(uint8_t* out, size_t n) {
    FILE* r = fopen("/dev/urandom", "rb");
    if (!r || fread(out, 1, n, r) != n) memset(out, 7, n);
    if (r) fclose(r);
  }
  const char* token() { return tok.c_str(); }
  void info(char* out, size_t cap) { snprintf(out, cap, "{\"name\":\"MotoECU-PC01\",\"fw\":\"pc-0.4.0\",\"partition\":\"app0\",\"heap\":123456}"); }
  void input(const uint8_t* d, size_t n) { note("[IN] " + std::string((const char*)d, n)); }
  uint32_t logOldest() { return ring.oldest(); }
  bool flashBegin(uint32_t size) {
    if (size > 0x1E0000) { err = "Ảnh lớn hơn phân vùng"; return false; }
    f = fopen((path + ".part").c_str(), "wb");
    if (!f) { err = "Không tạo được tệp"; return false; }
    return true;
  }
  bool flashWrite(const uint8_t* d, size_t n) { err = "Ghi lỗi"; return f && fwrite(d, 1, n, f) == n; }
  bool flashCommit() {
    if (!f) return false;
    fclose(f);
    f = 0;
    return rename((path + ".part").c_str(), path.c_str()) == 0;
  }
  void flashAbort() {
    if (f) fclose(f);
    f = 0;
    remove((path + ".part").c_str());
  }
  const char* flashError() { return err.c_str(); }
  void reboot() { note("[BOOT] khoi dong lai\n"); }
  bool traceSet(bool on) { if (!tracer) return false; tracer->enable(on); return true; }
  size_t traceRead(uint8_t* out, size_t cap) { return tracer ? tracer->read(out, cap) : 0; }
  bool stAvailable() { return api != 0; }
  bool stSubmit(const char* line) { return api && api->submit(store::kDevClient, line); }
  int stPoll(char* out, size_t cap) { return api ? api->pollDev(out, cap) : 0; }
};

struct StdoutIo : dev::Io {
  bool write(const uint8_t* d, size_t n) { return writeAll(d, n); }
};

static int runDevlink(const char* token, const char* path) {
  PcTarget t;
  t.tok = token;
  t.path = path;
  t.note("[BOOT] MotoECU pc-0.4.0\n");
  // ECU mô phỏng chạy thật + luồng vết + thẻ nhớ trong RAM: đủ để thử công cụ mà chưa cần board.
  static uint8_t logBuf[16384], traceBuf[32768];
  static char hb[64 * 1024], tb[16 * 1024];
  SimEcuTransport sim;
  EcuService svc(sim, logBuf, sizeof logBuf, "sim", true);
  dev::Tracer tracer(traceBuf, sizeof traceBuf);
  svc.setTrace(&tracer);
  MemFs fs;
  store::Store st(fs);
  st.begin();
  store::Recorder rec(st, hb, sizeof hb, tb, sizeof tb);
  rec.setVersions("pc-0.4.0", "dec-pc");
  rec.setRecordSim(true);
  rec.setContext(2019, false);
  svc.setChatHook(&store::Recorder::hook, &rec);
  store::StorageApi api(st, &rec);
  api.setMedia("sd");
  t.tracer = &tracer;
  t.api = &api;
  ui::Data d;
  ui::LinkInfo L;
  ProbeConfig pc;
  {  // một phiên đã ghi sẵn trên "thẻ nhớ" để thử liệt kê / tải về
    uint32_t now = 0;
    auto tick = [&]() { svc.latest(d, L); rec.tick(now, L, d, 12800); };
    svc.postConnect(pc); svc.step(); tick();
    for (int i = 0; i < 6; i++) { now += 1000; sim.delayMs(1000); svc.step(); tick(); }
    svc.postDisconnect(); svc.step(); tick(); now += 100; tick();
  }
  svc.postConnect(pc);   // phiên sống để xem vết
  static uint8_t rx[dev::kMaxPayload];
  dev::Session s(t, rx);
  StdoutIo io;
  s.open(&io);
  uint8_t buf[4096], out[1024];
  uint32_t next = 0;
  for (;;) {
    int n = readStdin(buf, sizeof buf, 10);
    if (n < 0 || (n > 0 && !s.receive(buf, (size_t)n))) { s.close(); return 0; }
    if (s.wantsLog()) {
      size_t m;
      while ((m = t.ring.read(s.logCursor(), out, sizeof out)) > 0) s.sendLog(out, m);
    }
    uint32_t now = nowMs();
    if ((int32_t)(now - next) >= 0) {
      next = now + svc.step();
      svc.latest(d, L);
      rec.tick(now, L, d, 12800);
    }
    while (api.run()) {}
    if (s.wantsTrace()) {
      size_t m;
      while ((m = t.traceRead(out, 700)) > 0) s.sendTrace(out, m);
    }
    char line[800];
    int m;
    while ((m = t.stPoll(line, sizeof line)) > 0) s.sendSt(line, (size_t)m);
  }
}

int main(int argc, char** argv) {
  if (argc >= 2 && !strcmp(argv[1], "link")) return runLink(argc > 2 && !strcmp(argv[2], "--trusted"));
  if (argc == 4 && !strcmp(argv[1], "devlink")) return runDevlink(argv[2], argv[3]);
  fprintf(stderr, "dùng: device_native link [--trusted] | devlink <token> <file>\n");
  return 2;
}
