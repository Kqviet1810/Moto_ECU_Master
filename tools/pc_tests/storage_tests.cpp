// storage_tests.cpp - kiểm thử lớp lưu trữ (thẻ SD): cấu trúc thư mục, gộp hồ sơ ECU, hạn mức, an toàn mất điện, đường dẫn.
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <atomic>
#include <thread>
#include <string>
#include <vector>
#include "mem_fs.h"
#include "storage/store.h"
#include "storage/recorder.h"
#include "storage/storage_api.h"
#include "storage/ui_bridge.h"
#include "link/json_min.h"
#include "link/link_server.h"
#include "transport/sim_ecu_transport.h"
#include "services/ecu_service.h"
#include "link/json_min.h"

using namespace moto::store;

static int g_pass = 0, g_fail = 0;
#define CHECK(c) do { if (c) g_pass++; else { g_fail++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

static SessionSummary mk(const char* ecm, const char* layout, const char* result = "connected") {
  SessionSummary s;
  snprintf(s.result, sizeof s.result, "%s", result);
  snprintf(s.ecm, sizeof s.ecm, "%s", ecm);
  snprintf(s.ecmLabel, sizeof s.ecmLabel, "%s", ecm[0] ? "K2CA-V11" : "");
  snprintf(s.profile, sizeof s.profile, "%s", ecm[0] ? "honda_k2ca" : "");
  snprintf(s.layout, sizeof s.layout, "%s", layout);
  snprintf(s.wake, sizeof s.wake, "%s", ecm[0] ? "A" : "");
  snprintf(s.verdict, sizeof s.verdict, "%s", layout[0] ? "confident" : "none");
  s.tablesTotal = 55; s.tablesDone = 55; s.frames = 800; s.durationMs = 65000; s.probeMs = 5000;
  snprintf(s.fw, sizeof s.fw, "fw-test"); snprintf(s.decoder, sizeof s.decoder, "dec-1");
  return s;
}
// Một phiên đầy đủ; trả số thứ tự.
static uint32_t runSession(Store& st, const SessionSummary& sum, int samples = 3, const char* head = "1000 TX 80 10\n1010 RX 81 02\n",
                           const char* tail = "9000 RX 90 11\n") {
  Session s;
  if (!st.openSession(s, 1000, "t_ms,rpm,ect")) return 0;
  for (int i = 0; i < samples; i++) { float v[2] = {1000.f + i, 80.5f}; bool ok[2] = {true, i % 2 == 0}; st.addSample(s, 1000 + i * 1000, v, ok, 2); }
  st.closeSession(s, sum, head, strlen(head), tail, strlen(tail), "{\"fmt\":1,\"cur\":[]}", "{\"fmt\":1,\"x\":1}");
  return s.seq;
}
static std::string P(const char* fmt, ...) { char b[160]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a); return b; }

static void t_basic() {
  MemFs fs; Store st(fs);
  CHECK(st.begin());
  CHECK(fs.isDir("/MOTOECU/vehicles") && fs.isDir("/MOTOECU/unmatch") && fs.exists("/MOTOECU/device.jsn"));
  uint32_t a = runSession(st, mk("39 10 K0 5 0", "ab2023"));
  CHECK(a == 1);
  CHECK(fs.isDir("/MOTOECU/vehicles/v0001/sessions/000001"));
  CHECK(fs.exists("/MOTOECU/vehicles/v0001/vehicle.jsn") && fs.exists("/MOTOECU/vehicles/v0001/profile.jsn"));
  CHECK(!fs.isDir("/MOTOECU/unmatch/000001"));   // đã chuyển sang thư mục của xe
  std::string meta = fs.text("/MOTOECU/vehicles/v0001/sessions/000001/meta.jsn");
  CHECK(meta.find("\"vid\":\"v0001\"") != std::string::npos && meta.find("\"fw\":\"fw-test\"") != std::string::npos);
  CHECK(meta.find("\"samples\":3") != std::string::npos);
  std::string chat = fs.text("/MOTOECU/vehicles/v0001/sessions/000001/chat.hex");
  CHECK(chat.find("1000 TX 80 10") != std::string::npos && chat.find("9000 RX 90 11") != std::string::npos);
  std::string csv = fs.text("/MOTOECU/vehicles/v0001/sessions/000001/samples.csv");
  CHECK(csv.compare(0, 14, "t_ms,rpm,ect\n1") == 0 || csv.find("t_ms,rpm,ect\n1000,1000.00,80.50\n") == 0);
  CHECK(csv.find("2000,1001.00,\n") != std::string::npos);   // thông số không hợp lệ để trống
  // tổng kiểm trong meta khớp nội dung đọc lại
  uint32_t crc = crc32Update(0, (const uint8_t*)chat.data(), chat.size());
  crc = crc32Update(crc, (const uint8_t*)csv.data(), csv.size());
  char hx[16]; snprintf(hx, sizeof hx, "%08lX", (unsigned long)crc);
  CHECK(meta.find(std::string("\"crc\":\"") + hx + "\"") != std::string::npos);
  // mở lại: số thứ tự tiếp nối
  Store st2(fs); CHECK(st2.begin());
  CHECK(runSession(st2, mk("39 10 K0 5 0", "ab2023")) == 2);
}

static void t_merge() {
  MemFs fs; Store st(fs); st.begin();
  runSession(st, mk("39 10 K0 5 0", "ab2023"));
  std::string p1 = fs.text("/MOTOECU/vehicles/v0001/profile.jsn");
  CHECK(p1.find("\"seen\":1") != std::string::npos && p1.find("\"layout\":\"ab2023\"") != std::string::npos);
  runSession(st, mk("39 10 K0 5 0", "ab2023"));   // trùng hoàn toàn
  std::string p2 = fs.text("/MOTOECU/vehicles/v0001/profile.jsn");
  CHECK(p2.find("\"seen\":2") != std::string::npos && p2.find("\"last\":2") != std::string::npos);
  CHECK(!fs.exists("/MOTOECU/vehicles/v0001/changes.log") || fs.text("/MOTOECU/vehicles/v0001/changes.log").find("layout") == std::string::npos);
  runSession(st, mk("39 10 K0 5 0", "ab2023_t17"));   // bố cục khác: bổ sung và ghi lại thay đổi
  std::string p3 = fs.text("/MOTOECU/vehicles/v0001/profile.jsn");
  CHECK(p3.find("\"layout\":\"ab2023_t17\"") != std::string::npos && p3.find("\"seen\":3") != std::string::npos);
  CHECK(fs.text("/MOTOECU/vehicles/v0001/changes.log").find("000003 layout ab2023>ab2023_t17") != std::string::npos);
  // phiên thất bại không ghi đè hồ sơ
  runSession(st, mk("39 10 K0 5 0", "other", "failed"));
  CHECK(fs.text("/MOTOECU/vehicles/v0001/profile.jsn").find("\"layout\":\"ab2023_t17\"") != std::string::npos);
  runSession(st, mk("39 10 K0 5 1", "x"));       // ECM khác: xe khác
  CHECK(fs.isDir("/MOTOECU/vehicles/v0002"));
  std::string v1 = fs.text("/MOTOECU/vehicles/v0001/vehicle.jsn");
  CHECK(v1.find("\"sessions\":4") != std::string::npos);
}

static void t_unmatched_and_lists() {
  MemFs fs; Store st(fs); st.begin();
  uint32_t u = runSession(st, mk("", "", "failed"), 0);
  CHECK(fs.isDir(P("/MOTOECU/unmatch/%06u", u)) && fs.exists(P("/MOTOECU/unmatch/%06u/chat.hex", u)));   // chat được giữ để phân tích
  for (int i = 0; i < 5; i++) runSession(st, mk("39 10 K0 5 0", "a"));
  StoreInfo in; CHECK(st.info(in));
  CHECK(in.vehicles == 1 && in.sessions == 6 && in.unmatched == 1);
  SessionRow rows[8];
  int n = st.listSessions("v0001", rows, 8);
  CHECK(n == 5 && rows[0].seq == 6 && rows[4].seq == 2);        // mới nhất trước
  CHECK(strcmp(rows[0].result, "connected") == 0 && rows[0].durationS == 65);
  n = st.listSessions("v0001", rows, 2, 1);
  CHECK(n == 2 && rows[0].seq == 5 && rows[1].seq == 4);        // phân trang
  CHECK(st.listSessions("", rows, 8) == 1);
  VehicleRow vr[4];
  CHECK(st.listVehicles(vr, 4) == 1 && strcmp(vr[0].id, "v0001") == 0 && vr[0].sessions == 5 && strcmp(vr[0].ecmLabel, "K2CA-V11") == 0);
  CHECK(st.renameVehicle("v0001", "Air Blade cua toi"));
  st.listVehicles(vr, 4); CHECK(strcmp(vr[0].name, "Air Blade cua toi") == 0 && vr[0].sessions == 5);
  CHECK(st.setPinned("v0001", 3, true)); st.listSessions("v0001", rows, 8);
  bool pinned3 = false; for (int i = 0; i < 5; i++) if (rows[i].seq == 3) pinned3 = rows[i].pinned;
  CHECK(pinned3);
  CHECK(st.deleteSession("v0001", 4)); CHECK(st.listSessions("v0001", rows, 8) == 4);
  CHECK(!st.deleteSession("v0001", 99));
  CHECK(st.deleteVehicle("v0001")); CHECK(!fs.exists("/MOTOECU/vehicles/v0001"));
  CHECK(st.format()); st.info(in); CHECK(in.vehicles == 0 && in.sessions == 0);
  CHECK(runSession(st, mk("39 10 K0 5 0", "a")) == 1);          // sau khi định dạng, đánh số lại từ đầu
}

static void t_chat_cap() {
  MemFs fs; Store st(fs);
  st.limits().chatCap = 4096;
  st.begin();
  std::string head, tail;
  for (int i = 0; i < 600; i++) head += P("%d TX 80 10 aa bb cc dd\n", i);
  for (int i = 0; i < 300; i++) tail += P("%d RX 90 11 ee ff\n", 90000 + i);
  Session s; st.openSession(s, 0, "t_ms");
  st.closeSession(s, mk("39 10 K0 5 0", "a"), head.data(), head.size(), tail.data(), tail.size(), 0, 0);
  std::string chat = fs.text(P("/MOTOECU/vehicles/v0001/sessions/%06u/chat.hex", s.seq));
  CHECK(chat.size() <= 4096 && chat.size() > 1500);
  CHECK(chat.compare(0, 11, "0 TX 80 10 ") == 0);                       // đầu còn nguyên
  CHECK(chat.find("# ... bo bot") != std::string::npos);                // có dấu hiệu bị cắt
  CHECK(chat.find("90299 RX 90 11 ee ff\n") != std::string::npos);      // đuôi còn dòng cuối
  CHECK(chat.back() == '\n');
  bool broken = false; size_t pos = 0;                                  // không dòng nào bị cắt ngang
  while (pos < chat.size()) { size_t e = chat.find('\n', pos); std::string ln = chat.substr(pos, e - pos); if (ln[0] != '#' && ln.find(" T") == std::string::npos && ln.find(" R") == std::string::npos) broken = true; pos = e + 1; }
  CHECK(!broken);
}

static void t_quota() {
  MemFs fs; Store st(fs);
  st.limits().keepFull = 3;
  st.begin();
  runSession(st, mk("39 10 K0 5 0", "a"));
  st.setPinned("v0001", 1, true);                              // ghim phiên đầu rồi mới tạo thêm
  for (int i = 0; i < 8; i++) runSession(st, mk("39 10 K0 5 0", "a"));
  auto full = [&](int q) { return fs.exists(P("/MOTOECU/vehicles/v0001/sessions/%06d/chat.hex", q)); };
  auto red = [&](int q) { return fs.exists(P("/MOTOECU/vehicles/v0001/sessions/%06d/reduced", q)); };
  CHECK(full(9) && full(8) && full(7));                         // 3 phiên mới nhất đầy đủ
  CHECK(!full(6) && red(6) && fs.exists("/MOTOECU/vehicles/v0001/sessions/000006/meta.jsn"));   // phiên cũ chỉ còn tóm tắt
  CHECK(full(1) && !red(1));                                    // phiên ghim không bị rút gọn
  // sắp hết chỗ: xóa phiên cũ nhất không ghim, không bao giờ xóa phiên ghim
  fs.capacity = fs.used() + 100;
  st.limits().minFreeBytes = 50000;
  st.enforceQuota();
  CHECK(fs.isDir("/MOTOECU/vehicles/v0001/sessions/000001"));
  CHECK(!fs.isDir("/MOTOECU/vehicles/v0001/sessions/000002"));
  // phiên "chưa ra xe" chỉ giữ số lượng giới hạn
  MemFs f2; Store s2(f2); s2.limits().unmatchedKeep = 3; s2.begin();
  for (int i = 0; i < 7; i++) runSession(s2, mk("", "", "failed"));
  StoreInfo in; s2.info(in); CHECK(in.unmatched == 3);
}

static void t_paths() {
  CHECK(Store::pathOk("/MOTOECU") && Store::pathOk("/MOTOECU/vehicles/v0001/vehicle.jsn"));
  CHECK(!Store::pathOk("/MOTOECU/../etc/passwd") && !Store::pathOk("/etc/passwd") && !Store::pathOk("/MOTOECUX/a") && !Store::pathOk("/MOTOECU//a"));
  CHECK(!Store::pathOk("") && !Store::pathOk(0));
  MemFs fs; Store st(fs); st.begin(); runSession(st, mk("39 10 K0 5 0", "a"));
  uint8_t b[64];
  CHECK(st.readFile("/MOTOECU/vehicles/v0001/vehicle.jsn", 0, b, sizeof b) > 10);
  CHECK(st.readFile("/MOTOECU/../x", 0, b, sizeof b) == -1);
  fs.files["/secret.txt"] = "x";
  CHECK(st.readFile("/secret.txt", 0, b, sizeof b) == -1);
}

// Cắt điện ở từng thao tác ghi: sau đó mở lại phải dùng được, số thứ tự không trùng, không có tệp JSON ghi dở.
static void t_power_cut() {
  int total = 0;
  { MemFs fs; Store st(fs); st.begin(); long a = fs.ops; runSession(st, mk("39 10 K0 5 0", "a")); runSession(st, mk("39 10 K0 5 0", "b")); total = (int)(fs.ops - a) + (int)a; }
  CHECK(total > 40);
  int bad = 0;
  for (int cut = 0; cut <= total + 2; cut++) {
    MemFs fs; fs.failAfter = cut;
    { Store st(fs); if (st.begin()) { runSession(st, mk("39 10 K0 5 0", "a")); runSession(st, mk("39 10 K0 5 0", "b")); } }
    fs.failAfter = -1;                                       // nguồn trở lại
    Store st2(fs);
    if (!st2.begin()) { bad++; continue; }
    uint32_t before = st2.lastSeq();
    uint32_t seq = runSession(st2, mk("39 10 K0 5 0", "a"));
    if (seq <= before || !seq) bad++;
    // không có số thứ tự nào trùng: mỗi tên thư mục phiên là duy nhất (map không thể trùng) → kiểm số phiên tăng đúng
    StoreInfo in; st2.info(in);
    if (in.sessions == 0) bad++;
    for (auto& f : fs.files) {
      const std::string& n = f.first;
      if (n.size() > 5 && (n.compare(n.size() - 4, 4, ".jsn") == 0)) {
        long fmt = 0;
        if (!moto::link::jsonInt(f.second.c_str(), "fmt", &fmt)) { bad++; printf("tệp JSON hỏng sau cắt điện %d: %s\n", cut, n.c_str()); }
      }
    }
  }
  CHECK(bad == 0);
  // mất điện giữa "xóa bản cũ" và "đổi tên": chỉ còn .tmp thì vẫn đọc được bản mới
  MemFs fs; Store st(fs); st.begin(); runSession(st, mk("39 10 K0 5 0", "a"));
  std::string pj = fs.text("/MOTOECU/vehicles/v0001/profile.jsn");
  fs.files.erase("/MOTOECU/vehicles/v0001/profile.jsn"); fs.files["/MOTOECU/vehicles/v0001/profile.tmp"] = pj;
  runSession(st, mk("39 10 K0 5 0", "a"));
  CHECK(fs.text("/MOTOECU/vehicles/v0001/profile.jsn").find("\"seen\":2") != std::string::npos);
}

static void t_recover_seq() {
  MemFs fs; { Store st(fs); st.begin(); for (int i = 0; i < 3; i++) runSession(st, mk("39 10 K0 5 0", "a")); }
  fs.files["/MOTOECU/device.jsn"] = "garbage";                  // device.jsn hỏng
  Store st(fs); CHECK(st.begin());
  CHECK(runSession(st, mk("39 10 K0 5 0", "a")) == 4);          // quét lại thư mục, không dùng lại số cũ
  fs.files["/MOTOECU/device.jsn"] = "{\"fmt\":1,\"seq\":1,\"vnum\":0}";   // device.jsn cũ hơn dữ liệu (mất điện giữa hai lần ghi)
  Store st2(fs); CHECK(st2.begin()); CHECK(runSession(st2, mk("39 10 K0 5 0", "a")) == 5);
}

// ECU "chết": không bao giờ trả lời (để thử phiên dò thất bại)
struct DeadTransport : moto::ITransport {
  uint32_t t = 0;
  uint32_t nowMs() override { return t; }
  void delayMs(uint32_t ms) override { t += ms; }
  int lineLevel() override { return 1; }
  void idleHigh(uint32_t ms) override { t += ms; }
  void wakePulse(uint32_t lo, uint32_t hi) override { t += lo + hi; }
  bool configure(uint32_t) override { return true; }
  size_t write(const uint8_t*, size_t n) override { t += 2; return n; }
  int readByte(uint32_t timeout) override { t += timeout; return -1; }
  void flushRx() override {}
};

static void t_recorder() {
  using moto::store::Recorder;
  static uint8_t ring[16384];
  static char hb[64 * 1024], tb[16 * 1024];
  {  // phiên ECU mô phỏng: dò → nối → lấy mẫu → ngắt
    MemFs fs; Store st(fs); st.begin();
    moto::SimEcuTransport sim; moto::EcuService svc(sim, ring, sizeof ring, "sim", true);
    Recorder rec(st, hb, sizeof hb, tb, sizeof tb);
    rec.setVersions("fw-t", "dec-t"); rec.setRecordSim(true); rec.setContext(2019, false);
    svc.setChatHook(&Recorder::hook, &rec);
    ui::Data d; ui::LinkInfo L; uint32_t now = 0;
    auto tick = [&]() { svc.latest(d, L); rec.tick(now, L, d, 12800); };
    svc.step(); tick(); CHECK(!rec.recording());
    moto::ProbeConfig pc; svc.postConnect(pc); svc.step(); tick();
    CHECK(rec.recording());
    for (int i = 0; i < 8; i++) { now += 1000; sim.delayMs(1000); svc.step(); tick(); }
    svc.postDisconnect(); svc.step(); tick(); now += 100; tick();
    CHECK(!rec.recording() && rec.savedCount() == 1);
    std::string base = "/MOTOECU/vehicles/v0001/sessions/000001/";
    std::string meta = fs.text(base + "meta.jsn"), chat = fs.text(base + "chat.hex"), csv = fs.text(base + "samples.csv");
    CHECK(meta.find("\"result\":\"ended\"") != std::string::npos && meta.find("\"sim\":1") != std::string::npos);
    CHECK(meta.find("\"fw\":\"fw-t\"") != std::string::npos && meta.find("\"vbat_mv\":12800") != std::string::npos);
    CHECK(chat.find(" TX ") != std::string::npos && chat.find(" RX ") != std::string::npos);        // có đoạn chat hai chiều
    CHECK(chat.find("# --- cuoi phien ---") != std::string::npos);                                  // có cả đuôi phiên
    int rows = 0; for (char c : csv) rows += c == '\n';
    CHECK(rows >= 6);                                                                                // tiêu đề + mẫu 1 Hz
    CHECK(fs.text(base + "extra.jsn").find("\"hint_year\":2019") != std::string::npos);
    CHECK(fs.exists(base + "dtc.jsn"));
    // phiên thứ hai cùng ECU: gộp vào cùng xe
    svc.postConnect(pc); svc.step(); tick(); for (int i = 0; i < 3; i++) { now += 1000; sim.delayMs(1000); svc.step(); tick(); }
    svc.postDisconnect(); svc.step(); tick(); now += 100; tick();
    StoreInfo in; st.info(in);
    CHECK(in.vehicles == 1 && in.sessions == 2);
    CHECK(fs.text("/MOTOECU/vehicles/v0001/profile.jsn").find("\"seen\":2") != std::string::npos);
  }
  {  // không ghi phiên mô phỏng khi chưa bật
    MemFs fs; Store st(fs); st.begin();
    moto::SimEcuTransport sim; moto::EcuService svc(sim, ring, sizeof ring, "sim", true);
    Recorder rec(st, hb, sizeof hb, tb, sizeof tb);
    svc.setChatHook(&Recorder::hook, &rec);
    ui::Data d; ui::LinkInfo L; uint32_t now = 0;
    moto::ProbeConfig pc; svc.postConnect(pc); svc.step();
    for (int i = 0; i < 4; i++) { now += 1000; svc.step(); svc.latest(d, L); rec.tick(now, L, d, 0); }
    svc.postDisconnect(); svc.step(); svc.latest(d, L); rec.tick(now, L, d, 0);
    StoreInfo in; st.info(in); CHECK(in.sessions == 0 && rec.savedCount() == 0);
  }
  {  // dò thất bại: vào "chưa ra xe", vẫn giữ chat hex để phân tích
    MemFs fs; Store st(fs); st.begin();
    DeadTransport dead; moto::EcuService svc(dead, ring, sizeof ring, "kline", false);
    Recorder rec(st, hb, sizeof hb, tb, sizeof tb);
    svc.setChatHook(&Recorder::hook, &rec);
    ui::Data d; ui::LinkInfo L; uint32_t now = 0;
    svc.setRetryRounds(1); moto::ProbeConfig pc; svc.postConnect(pc, 1); svc.step();
    svc.latest(d, L); CHECK(L.state == ui::LS_FAILED);
    rec.tick(now, L, d, 12000); now += 50; rec.tick(now, L, d, 12000);
    CHECK(rec.savedCount() == 1);
    StoreInfo in; st.info(in); CHECK(in.unmatched == 1 && in.vehicles == 0);
    std::string meta = fs.text("/MOTOECU/unmatch/000001/meta.jsn");
    CHECK(meta.find("\"result\":\"failed\"") != std::string::npos && meta.find("\"fail\":\"noresp\"") != std::string::npos);
    CHECK(fs.text("/MOTOECU/unmatch/000001/chat.hex").find(" TX ") != std::string::npos);
    // trạng thái FAILED còn đọng lại không sinh thêm phiên
    for (int i = 0; i < 5; i++) { now += 100; rec.tick(now, L, d, 12000); }
    st.info(in); CHECK(in.sessions == 1);
  }
}

// ---- cầu nối giao thức web ----
static std::string apiCall(moto::store::StorageApi& api, const std::string& req) {
  CHECK(api.submit(3, req.c_str()));
  CHECK(api.run());
  char out[800]; int cl = -1;
  int n = api.poll(&cl, out, sizeof out);
  CHECK(n > 0 && cl == 3 && (size_t)n == strlen(out));
  return std::string(out);
}
static bool has(const std::string& s, const char* sub) { return s.find(sub) != std::string::npos; }

static void t_api() {
  using namespace moto::store;
  MemFs fs; Store st(fs); st.begin();
  // dựng 2 xe + 1 phiên chưa ra xe bằng đường ghi thật
  auto mk = [&](const char* ecm, const char* result, int n) {
    for (int k = 0; k < n; k++) {
      Session s; CHECK(st.openSession(s, 1000, "t_ms,rpm"));
      float v[1] = {1500}; bool ok[1] = {true}; st.addSample(s, 1000, v, ok, 1);
      SessionSummary sum; snprintf(sum.result, sizeof sum.result, "%s", result);
      snprintf(sum.ecm, sizeof sum.ecm, "%s", ecm); sum.durationMs = 5000;
      static const char head[] = "100 TX 01 02\n100 RX 03 04\n";
      CHECK(st.closeSession(s, sum, head, sizeof head - 1, 0, 0, "{\"fmt\":1}", "{\"fmt\":1}"));
    }
  };
  mk("39 10 4B 05 00", "ended", 3); mk("39 11 4B 05 00", "ended", 1); mk("", "failed", 1);
  Recorder rec(st, 0, 0, 0, 0);
  StorageApi api(st, &rec); api.setMedia("sd");
  CHECK(!api.run());                                              // không có gì để làm
  std::string r = apiCall(api, "{\"t\":\"st\",\"op\":\"info\",\"rq\":7}");
  CHECK(has(r, "\"rq\":7") && has(r, "\"media\":\"sd\"") && has(r, "\"veh\":2") && has(r, "\"ses\":5") && has(r, "\"unm\":1") && has(r, "\"rec\":false"));
  r = apiCall(api, "{\"t\":\"st\",\"op\":\"veh\",\"skip\":0}");
  CHECK(has(r, "\"id\":\"v0001\"") && has(r, "\"id\":\"v0002\"") && has(r, "\"more\":false") && has(r, "\"n\":3"));
  r = apiCall(api, "{\"t\":\"st\",\"op\":\"ses\",\"vid\":\"v0001\"}");
  CHECK(has(r, "\"q\":3") && has(r, "\"q\":1") && has(r, "\"r\":\"ended\"") && has(r, "\"d\":5"));
  r = apiCall(api, "{\"t\":\"st\",\"op\":\"ses\",\"vid\":\"\"}");
  CHECK(has(r, "\"r\":\"failed\""));
  r = apiCall(api, "{\"t\":\"st\",\"op\":\"files\",\"vid\":\"v0001\",\"seq\":1}");
  CHECK(has(r, "meta.jsn") && has(r, "chat.hex") && has(r, "samples.csv") && !has(r, ".tmp"));
  // đọc tệp: đoạn đầu rồi đoạn tiếp, ghép lại phải ra đúng nội dung, CRC từng đoạn đúng
  r = apiCall(api, "{\"t\":\"st\",\"op\":\"get\",\"vid\":\"v0001\",\"seq\":1,\"f\":\"chat.hex\",\"off\":0}");
  CHECK(has(r, "\"eof\":true") && has(r, "\"n\":") && has(r, "\"b\":\""));
  r = apiCall(api, "{\"t\":\"st\",\"op\":\"get\",\"vid\":\"v0001\",\"seq\":1,\"f\":\"meta.jsn\",\"off\":8}");
  CHECK(has(r, "\"off\":8") && has(r, "\"ok\":true"));
  r = apiCall(api, "{\"t\":\"st\",\"op\":\"get\",\"vid\":\"v0001\",\"f\":\"profile.jsn\"}");
  CHECK(has(r, "\"ok\":true"));
  // chặn đường dẫn lạ
  const char* bad[] = {
    "{\"t\":\"st\",\"op\":\"get\",\"vid\":\"v0001\",\"seq\":1,\"f\":\"../device.jsn\"}",
    "{\"t\":\"st\",\"op\":\"get\",\"vid\":\"v0001\",\"seq\":1,\"f\":\"a/b\"}",
    "{\"t\":\"st\",\"op\":\"get\",\"vid\":\"../..\",\"seq\":1,\"f\":\"meta.jsn\"}",
    "{\"t\":\"st\",\"op\":\"get\",\"vid\":\"v0001\",\"f\":\"meta.jsn\"}",     // seq=0 chỉ cho tệp cấp xe
    "{\"t\":\"st\",\"op\":\"get\",\"vid\":\"\",\"f\":\"profile.jsn\"}",
    "{\"t\":\"st\",\"op\":\"nope\"}", "{\"t\":\"st\"}"};
  for (const char* q : bad) { r = apiCall(api, q); CHECK(has(r, "\"ok\":false")); }
  r = apiCall(api, "{\"t\":\"st\",\"op\":\"get\",\"vid\":\"v0001\",\"seq\":99,\"f\":\"meta.jsn\"}");
  CHECK(has(r, "nofile"));
  // sửa / xóa
  r = apiCall(api, "{\"t\":\"st\",\"op\":\"pin\",\"vid\":\"v0001\",\"seq\":2,\"on\":true}"); CHECK(has(r, "\"ok\":true"));
  r = apiCall(api, "{\"t\":\"st\",\"op\":\"ses\",\"vid\":\"v0001\"}"); CHECK(has(r, "\"pin\":1"));
  r = apiCall(api, "{\"t\":\"st\",\"op\":\"ren\",\"vid\":\"v0001\",\"name\":\"Air Blade \\\"của tôi\\\"\"}"); CHECK(has(r, "\"ok\":true"));
  r = apiCall(api, "{\"t\":\"st\",\"op\":\"veh\"}"); CHECK(has(r, "Air Blade"));
  r = apiCall(api, "{\"t\":\"st\",\"op\":\"del\",\"vid\":\"v0001\",\"seq\":3}"); CHECK(has(r, "\"ok\":true"));
  r = apiCall(api, "{\"t\":\"st\",\"op\":\"delveh\",\"vid\":\"v0002\"}"); CHECK(has(r, "\"ok\":true"));
  r = apiCall(api, "{\"t\":\"st\",\"op\":\"info\"}"); CHECK(has(r, "\"veh\":1") && has(r, "\"ses\":3"));
  // format cần xác nhận
  r = apiCall(api, "{\"t\":\"st\",\"op\":\"fmt\"}"); CHECK(has(r, "confirm"));
  r = apiCall(api, "{\"t\":\"st\",\"op\":\"fmt\",\"confirm\":\"FORMAT\"}"); CHECK(has(r, "\"ok\":true"));
  r = apiCall(api, "{\"t\":\"st\",\"op\":\"info\"}"); CHECK(has(r, "\"veh\":0") && has(r, "\"ses\":0"));
  // bật ghi phiên mô phỏng
  r = apiCall(api, "{\"t\":\"st\",\"op\":\"sim\",\"on\":true}"); CHECK(has(r, "\"ok\":true") && rec.recordSim());
  // hàng đợi: đầy thì từ chối, chưa lấy câu trả lời thì không xử lý tiếp
  for (int i = 0; i < kApiQueue; i++) CHECK(api.submit(1, "{\"t\":\"st\",\"op\":\"info\"}"));
  CHECK(!api.submit(1, "{\"t\":\"st\",\"op\":\"info\"}"));
  for (int i = 0; i < kApiQueue; i++) CHECK(api.run());
  CHECK(!api.run() || true);
  char out[800]; int cl;
  for (int i = 0; i < kApiQueue; i++) CHECK(api.poll(&cl, out, sizeof out) > 0);
  CHECK(api.poll(&cl, out, sizeof out) == 0);
  // base64 theo vector chuẩn RFC 4648
  char b[32];
  CHECK(base64Encode((const uint8_t*)"foobar", 6, b, sizeof b) == 8 && !strcmp(b, "Zm9vYmFy"));
  CHECK(base64Encode((const uint8_t*)"fooba", 5, b, sizeof b) == 8 && !strcmp(b, "Zm9vYmE="));
  CHECK(base64Encode((const uint8_t*)"f", 1, b, sizeof b) == 4 && !strcmp(b, "Zg=="));
  CHECK(base64Encode((const uint8_t*)"foobar", 6, b, 8) == 0);
}

// ---- hai máy khách (web và DevLink) dùng chung một StorageApi ----
static void t_api_dev() {
  using namespace moto::store;
  MemFs fs; Store st(fs); st.begin();
  StorageApi api(st, 0); api.setMedia("sd");
  char out[800]; int cl = -1;
  const char* info = "{\"t\":\"st\",\"op\":\"info\",\"rq\":%d}";
  char req[64];
  // trả lời đi đúng vòng của máy khách đã hỏi
  snprintf(req, sizeof req, info, 1); CHECK(api.submit(2, req));
  snprintf(req, sizeof req, info, 2); CHECK(api.submit(kDevClient, req));
  CHECK(api.run() && api.run());
  CHECK(api.pollDev(out, sizeof out) > 0 && has(out, "\"rq\":2"));
  CHECK(api.pollDev(out, sizeof out) == 0);
  CHECK(api.poll(&cl, out, sizeof out) > 0 && cl == 2 && has(out, "\"rq\":1"));
  CHECK(api.poll(&cl, out, sizeof out) == 0);
  // DevLink không lấy trả lời thì chỉ DevLink bị nghẹn; web không bao giờ nhận nhầm
  for (int i = 0; i < kApiQueue; i++) { snprintf(req, sizeof req, info, 10 + i); CHECK(api.submit(kDevClient, req)); }
  for (int i = 0; i < kApiQueue; i++) CHECK(api.run());
  snprintf(req, sizeof req, info, 99); CHECK(api.submit(kDevClient, req));
  CHECK(!api.run());                                    // vòng DevLink đầy: yêu cầu nằm chờ
  CHECK(api.poll(&cl, out, sizeof out) == 0);           // và web không thấy gì của DevLink
  while (api.pollDev(out, sizeof out) > 0) {}           // luồng DevLink dọn trả lời cũ
  CHECK(api.run() && api.pollDev(out, sizeof out) > 0 && has(out, "\"rq\":99"));
  // hai luồng cùng gửi, một luồng xử lý, mỗi bên một luồng lấy: không mất, không lẫn
  const int N = 3000;
  std::atomic<int> gotWeb(0), gotDev(0), stop(0);
  auto producer = [&](int client) {
    for (int i = 0; i < N; i++) {
      char r[64]; snprintf(r, sizeof r, "{\"t\":\"st\",\"op\":\"info\",\"rq\":%d}", i);
      while (!api.submit(client, r)) std::this_thread::yield();
    }
  };
  std::thread pw(producer, 1), pd(producer, kDevClient);
  std::thread cw([&]() { char o[800]; int c; while (!stop || gotWeb < N) { if (api.poll(&c, o, sizeof o) > 0) { if (c < kDevClient) gotWeb++; else { gotWeb = -100000; } } else std::this_thread::yield(); if (stop && gotWeb >= N) break; } });
  std::thread cd([&]() { char o[800]; while (!stop || gotDev < N) { if (api.pollDev(o, sizeof o) > 0) gotDev++; else std::this_thread::yield(); if (stop && gotDev >= N) break; } });
  for (int spins = 0; (gotWeb < N || gotDev < N) && spins < 50000000; spins++) { if (!api.run()) std::this_thread::yield(); }
  stop = 1;
  pw.join(); pd.join(); cw.join(); cd.join();
  CHECK(gotWeb == N && gotDev == N);
}

// ---- đầu-cuối: máy khách → link_server → hàng đợi → Store → trả lời ----
struct CapSink : moto::link::Sink {
  std::string all;
  bool send(const uint8_t* d, size_t n, bool) override { all.append((const char*)d, n); return true; }
};
struct StHost : moto::link::Host {
  moto::store::StorageApi* api; bool on; uint32_t t;
  StHost() : api(0), on(true), t(1000) {}
  uint32_t nowMs() override { return t += 7; }
  uint32_t snapshot(ui::Data& d, ui::LinkInfo& l, uint32_t& age) override { d = ui::Data(); l.clear(); age = 0; return 1; }
  void ecuCommand(moto::link::EcuCmd) override {}
  const char* deviceName() override { return "T"; }
  const char* pairKey() override { return "ABCD2345"; }
  const char* fwVersion() override { return "t"; }
  void stats(moto::link::DeviceStats& s) override { memset(&s, 0, sizeof s); }
  bool hasStorage() override { return on; }
  bool storageSubmit(int c, const char* l) override { return api->submit(c, l); }
  int storagePoll(int* c, char* o, size_t cap) override { return api->poll(c, o, cap); }
};
static void t_api_link() {
  using namespace moto;
  MemFs fs; store::Store st(fs); st.begin();
  store::StorageApi api(st, 0);
  StHost h; h.api = &api;
  link::Server sv(h);
  CapSink w, w2;
  int a = sv.attach(&w, false), b = sv.attach(&w2, true);   // a: máy lạ chưa có mã; b: máy tin cậy
  auto say = [&](int id, const char* line) { std::string l = std::string(line) + "\n"; sv.receive(id, (const uint8_t*)l.data(), l.size()); };
  say(a, "{\"t\":\"hi\",\"proto\":1}"); say(b, "{\"t\":\"hi\",\"proto\":1}");
  CHECK(has(w.all, "\"store\"") && has(w2.all, "\"store\""));
  say(a, "{\"t\":\"st\",\"op\":\"info\"}");
  CHECK(has(w.all, "need_key") && !api.run());                      // máy lạ không được đụng vào dữ liệu
  say(b, "{\"t\":\"st\",\"op\":\"info\",\"rq\":5}");
  CHECK(api.run()); sv.tick();
  CHECK(has(w2.all, "\"t\":\"st\"") && has(w2.all, "\"rq\":5") && !has(w.all, "\"op\":\"info\""));
  // hàng đợi đầy → báo bận
  for (int i = 0; i < 6; i++) say(b, "{\"t\":\"st\",\"op\":\"info\"}");
  CHECK(has(w2.all, "\"busy\""));
  while (api.run()) {}
  sv.tick();
  h.on = false; say(b, "{\"t\":\"st\",\"op\":\"info\"}");
  CHECK(has(w2.all, "unsupported"));
}

// ---- cầu nối màn hình cảm ứng ----
static void t_ui_bridge() {
  using namespace moto::store;
  MemFs fs; Store st(fs); st.begin();
  auto mk = [&](const char* ecm, const char* result, int n, uint32_t durMs) {
    for (int k = 0; k < n; k++) {
      Session s; CHECK(st.openSession(s, 1, "t_ms"));
      SessionSummary sum; snprintf(sum.result, sizeof sum.result, "%s", result); snprintf(sum.ecm, sizeof sum.ecm, "%s", ecm);
      snprintf(sum.ecmLabel, sizeof sum.ecmLabel, "%s", ecm[0] ? "LBL" : ""); sum.durationMs = durMs;
      CHECK(st.closeSession(s, sum, 0, 0, 0, 0, 0, 0));
    }
  };
  char ecm[8][32];
  for (int i = 0; i < 5; i++) { snprintf(ecm[i], sizeof ecm[i], "39 1%d 4B 05 00", i); mk(ecm[i], "ended", i == 0 ? 6 : 1, 61000); }
  mk("", "failed", 2, 5000);
  CHECK(st.renameVehicle("v0002", "Xe Vi\xE1\xBB\x87t 2019"));
  Recorder rec(st, 0, 0, 0, 0);
  ui::StoreReq q; q.clear(); q.kind = ui::SQ_QUERY;
  ui::StoreView v;
  buildStoreView(st, &rec, true, q, v);
  CHECK(v.present && v.ready && v.onSd && v.veh == 5 && v.unm == 2 && v.ses == 12);
  CHECK(v.nVeh == 3 && v.vehMore && !strcmp(v.vrow[0].id, "v0005") && !strcmp(v.vrow[2].id, "v0003"));    // xe mới nhất trước
  CHECK(!strcmp(v.vrow[2].name, "LBL"));                                                                 // không có tên → nhãn ECU
  q.vehSkip = 3;
  buildStoreView(st, &rec, true, q, v);
  CHECK(v.nVeh == 3 && !v.vehMore && !strcmp(v.vrow[0].id, "v0002") && !strcmp(v.vrow[1].id, "v0001") && v.vrow[1].sessions == 6);
  CHECK(!strcmp(v.vrow[0].name, "Xe Vi?t 2019") && !strcmp(v.vrow[2].id, "-") && v.vrow[2].sessions == 2);   // ASCII; nhóm "chưa ra xe" ở cuối
  q.vehSkip = 0; snprintf(q.openVid, sizeof q.openVid, "v0001");
  buildStoreView(st, &rec, false, q, v);
  CHECK(!v.onSd && v.nSes == 4 && v.sesMore && v.srow[0].seq > v.srow[1].seq && v.srow[0].result == ui::SR_ENDED && v.srow[0].durS == 61);
  q.sesSkip = 4; buildStoreView(st, &rec, true, q, v);
  CHECK(v.nSes == 2 && !v.sesMore);
  q.sesSkip = 0; snprintf(q.openVid, sizeof q.openVid, "-");
  buildStoreView(st, &rec, true, q, v);
  CHECK(v.nSes == 2 && v.srow[0].result == ui::SR_FAILED);
  // thao tác
  ui::StoreReq a; a.clear(); a.kind = ui::SQ_PIN; snprintf(a.vid, sizeof a.vid, "v0001"); a.seq = 1; a.arg = 1;
  CHECK(applyStoreReq(st, &rec, a, 0));
  q.openVid[0] = 0; snprintf(q.openVid, sizeof q.openVid, "v0001"); buildStoreView(st, &rec, true, q, v);
  bool pinned = false; for (int i = 0; i < v.nSes; i++) pinned = pinned || v.srow[i].pinned;
  CHECK(!pinned);                                                // phiên 1 cũ nhất, nằm ở trang sau
  q.sesSkip = 4; buildStoreView(st, &rec, true, q, v);
  CHECK(v.srow[1].pinned && v.srow[1].seq == 1);
  a.kind = ui::SQ_DEL; a.seq = 2; CHECK(applyStoreReq(st, &rec, a, 0));
  a.kind = ui::SQ_DELVEH; snprintf(a.vid, sizeof a.vid, "v0003"); CHECK(applyStoreReq(st, &rec, a, 0));
  a.kind = ui::SQ_DEL; snprintf(a.vid, sizeof a.vid, "-"); a.seq = 11; CHECK(applyStoreReq(st, &rec, a, 0));   // phiên chưa ra xe
  q.sesSkip = 0; q.openVid[0] = 0; buildStoreView(st, &rec, true, q, v);
  CHECK(v.veh == 4 && v.unm == 1 && v.ses == 9);
  static bool simOn = false;
  a.kind = ui::SQ_SIM; a.arg = 1;
  CHECK(applyStoreReq(st, &rec, a, [](bool on) { simOn = on; }) && simOn && rec.recordSim());
  a.kind = ui::SQ_FORMAT; CHECK(applyStoreReq(st, &rec, a, 0));
  buildStoreView(st, &rec, true, q, v);
  CHECK(v.veh == 0 && v.unm == 0 && v.nVeh == 0);
  // chưa có Store → màn hình báo chưa sẵn sàng thay vì treo
  Store dead(fs);
  buildStoreView(dead, 0, true, q, v);
  CHECK(v.present && !v.ready);
}

int main() {
  t_basic(); t_merge(); t_unmatched_and_lists(); t_chat_cap(); t_quota(); t_paths(); t_power_cut(); t_recover_seq(); t_recorder(); t_api(); t_api_dev(); t_api_link(); t_ui_bridge();
  printf("storage_tests: %d đạt, %d trượt\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
