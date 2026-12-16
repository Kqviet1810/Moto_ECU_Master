// link_tests.cpp - kiểm thử giao thức web và DevLink phía firmware (vector chuẩn + hành vi an toàn).
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "dev/devlink_session.h"
#include "dev/log_ring.h"
#include "link/json_min.h"
#include "link/link_server.h"
#include "services/power_button.h"

using namespace moto;

static int g_pass = 0, g_fail = 0;
#define CHECK(c) do { if (c) g_pass++; else { g_fail++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

static std::string hex(const uint8_t* d, size_t n) {
  std::string s;
  char b[3];
  for (size_t i = 0; i < n; i++) { snprintf(b, sizeof b, "%02x", d[i]); s += b; }
  return s;
}

static void t_sha() {
  uint8_t o[32];
  Sha256 s;
  s.update("abc", 3);
  s.final(o);
  CHECK(hex(o, 32) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  Sha256 m;   // hơn một khối, nạp từng byte
  for (int i = 0; i < 1000000; i++) m.update("a", 1);
  m.final(o);
  CHECK(hex(o, 32) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
  Hmac256 h;   // RFC 4231, trường hợp 2
  h.init("Jefe", 4);
  h.update("what do ya want ", 16);
  h.update("for nothing?", 12);
  h.final(o);
  CHECK(hex(o, 32) == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
}

static void t_json() {
  char s[32];
  long n = 0;
  bool b = false;
  const char* j = "{\"a\":{\"t\":\"x\"},\"l\":[1,{\"t\":2}],\"t\":\"hi\",\"n\":-42,\"b\":true,\"s\":\"q\\\"\\u00e1\\n\"}";
  CHECK(link::jsonStr(j, "t", s, sizeof s) && !strcmp(s, "hi"));   // không nhầm khóa lồng bên trong
  CHECK(link::jsonInt(j, "n", &n) && n == -42);
  CHECK(link::jsonBool(j, "b", &b) && b);
  CHECK(link::jsonStr(j, "s", s, sizeof s) && !strcmp(s, "q\"\xc3\xa1\n"));
  CHECK(!link::jsonStr(j, "zz", s, sizeof s) && !link::jsonInt(j, "t", &n));
  char tiny[2];
  CHECK(!link::jsonStr(j, "t", tiny, sizeof tiny) && tiny[0] == 0);   // không cắt cụt âm thầm
  const char* bad[] = {"", "{", "{\"t\"", "{\"t\":\"a", "[1]", "{\"t\":}", "{\"a\":1,,\"t\":\"x\"}", "{\"t\":\"\\q\"}"};
  for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) CHECK(!link::jsonStr(bad[i], "t", s, sizeof s));
  char out[16];
  link::JsonBuf w(out, sizeof out);
  w.raw("123456789012345678");
  CHECK(!w.ok() && strlen(out) < sizeof out);
}

struct Cap : link::Sink {
  std::string all;
  bool fail;
  Cap() : fail(false) {}
  bool send(const uint8_t* d, size_t n, bool droppable) {
    if (fail && droppable) return false;
    all.append((const char*)d, n);
    return true;
  }
  bool has(const char* s) const { return all.find(s) != std::string::npos; }
};

struct Fake : link::Host {
  uint32_t t, seq;
  ui::Data d;
  ui::LinkInfo l;
  std::vector<int> cmds;
  link::NetConfigSet last;
  bool cfgCalled;
  Fake() : t(1000), seq(1), cfgCalled(false) {}
  uint32_t nowMs() { return t; }
  uint32_t snapshot(ui::Data& dd, ui::LinkInfo& ll, uint32_t& age) { dd = d; ll = l; age = 3; return seq; }
  void ecuCommand(link::EcuCmd c) { cmds.push_back(c); }
  const char* deviceName() { return "MotoECU-T"; }
  const char* pairKey() { return "ABCD2345"; }
  const char* fwVersion() { return "t"; }
  void stats(link::DeviceStats& s) { memset(&s, 0, sizeof s); }
  bool hasConfig() { return true; }
  void getConfig(link::NetConfig& c) { memset(&c, 0, sizeof c); strcpy(c.apPass, "secretpw99"); }
  bool setConfig(const link::NetConfigSet& s) { last = s; cfgCalled = true; return true; }
};

static void say(link::Server& s, int id, const char* line) {
  std::string l = std::string(line) + "\n";
  s.receive(id, (const uint8_t*)l.data(), l.size());
}

static void t_link_auth() {
  Fake h;
  link::Server s(h);
  Cap w;
  int id = s.attach(&w, false);
  say(s, id, "{\"t\":\"cmd\",\"c\":\"ecu_disconnect\"}");
  CHECK(h.cmds.empty() && w.all.empty());                     // chưa "hi" thì không làm gì
  say(s, id, "{\"t\":\"hi\",\"proto\":1}");
  CHECK(w.has("\"t\":\"hello\"") && w.has("\"auth\":false") && !w.has("ABCD2345"));
  say(s, id, "{\"t\":\"cmd\",\"c\":\"ecu_disconnect\"}");
  say(s, id, "{\"t\":\"cfg_get\"}");
  CHECK(h.cmds.empty() && w.has("need_key") && !w.has("secretpw99"));
  say(s, id, "{\"t\":\"hi\",\"key\":\"abcd2345\"}");           // không phân biệt hoa thường
  CHECK(w.has("\"auth\":true") && w.has("\"key\":\"ABCD2345\""));
  say(s, id, "{\"t\":\"cmd\",\"c\":\"ecu_connect\",\"backend\":\"kline\"}");
  say(s, id, "{\"t\":\"cmd\",\"c\":\"dtc_read\"}");
  CHECK(h.cmds.size() == 2 && h.cmds[0] == link::ECU_CONNECT_KLINE && h.cmds[1] == link::ECU_DTC);
  const char* evil[] = {"dtc_clear", "ecu_write", "ecu_flash", ""};
  for (int i = 0; i < 4; i++) {
    std::string m = std::string("{\"t\":\"cmd\",\"c\":\"") + evil[i] + "\"}";
    say(s, id, m.c_str());
  }
  say(s, id, "{\"t\":\"cmd\",\"c\":\"ecu_connect\"}");          // thiếu nguồn: từ chối, không tự chọn K-line
  CHECK(h.cmds.size() == 2 && w.has("cmd_denied") && w.has("cmd_bad"));
}

static void t_link_lockout() {
  Fake h;
  link::Server s(h);
  Cap w;
  int id = s.attach(&w, false);
  for (int i = 0; i < 8; i++) say(s, id, "{\"t\":\"hi\",\"key\":\"WRONG999\"}");
  w.all.clear();
  say(s, id, "{\"t\":\"hi\",\"key\":\"ABCD2345\"}");
  CHECK(w.has("\"auth\":false"));                              // đang khóa: đúng mã cũng không nhận
  h.t += 30001;
  w.all.clear();
  say(s, id, "{\"t\":\"hi\",\"key\":\"ABCD2345\"}");
  CHECK(w.has("\"auth\":true"));
}

static void t_link_stream() {
  Fake h;
  link::Server s(h);
  Cap w;
  int id = s.attach(&w, true, 10000);
  std::string longLine(600, 'x');
  say(s, id, ("{" + longLine).c_str());                        // dòng quá dài bị bỏ, dòng sau vẫn chạy
  say(s, id, "{\"t\":\"hi\"}");
  CHECK(w.has("\"t\":\"hello\"") && s.activeClients() == 1 && s.maxHz() == 10);
  say(s, id, "{\"t\":\"sub\",\"hz\":99,\"codec\":\"bin1\"}");
  CHECK(s.maxHz() == 20);
  h.l.state = ui::LS_CONNECTED;
  h.d.valid[ui::M_RPM] = true; h.d.v[ui::M_RPM] = 1650;
  h.d.valid[ui::M_BATT] = true; h.d.v[ui::M_BATT] = 13.72f;
  w.all.clear();
  s.tick();
  size_t p = w.all.find('\xff');
  CHECK(p != std::string::npos);
  if (p != std::string::npos) {
    const uint8_t* f = (const uint8_t*)w.all.data() + p;
    CHECK(f[1] == link::kBinLive && f[2] == 16 + 4 && w.all.size() - p == (size_t)f[2] + 5);
    CHECK(link::crc16(f + 1, f[2] + 2) == (uint16_t)(f[3 + f[2]] | (f[4 + f[2]] << 8)));
    CHECK((int16_t)(f[19] | f[20] << 8) == 1650 && (int16_t)(f[21] | f[22] << 8) == 1372);
  }
  w.all.clear();
  s.tick();
  CHECK(w.all.empty());                                        // không có số mới thì không gửi lại
  h.t += 60; h.seq++; w.fail = true;
  s.tick();
  CHECK(w.all.empty());                                        // đường nghẽn: bỏ khung
  h.t += 60; w.fail = false;
  s.tick();
  CHECK(w.all.find('\xff') != std::string::npos);              // hết nghẽn: gửi số mới nhất
  h.t += 11000;
  s.tick();
  CHECK(s.activeClients() == 0);                               // USB im lặng quá lâu → quên
}

static void t_button() {
  typedef PowerButton PB;
  PB b(1500);
  uint32_t t = 500;
  for (; t < 700; t += 10) b.update(false, t);
  int shortN = 0, other = 0;
  for (uint32_t u = t; u < t + 300; u += 10) other += b.update(true, u) != PB::NONE;
  for (uint32_t u = t + 300; u < t + 600; u += 10) {
    PB::Event e = b.update(false, u);
    shortN += e == PB::SHORT_PRESS;
    other += e != PB::NONE && e != PB::SHORT_PRESS;
  }
  CHECK(shortN == 1 && other == 0);
}

// ---------------------------------------------------------------- DevLink ----------
struct FakeDev : dev::Target {
  std::string tok, data, in;
  int commits, aborts, boots;
  FakeDev() : tok("s3cret"), commits(0), aborts(0), boots(0) {}
  void random(uint8_t* o, size_t n) { memset(o, 0x5a, n); }
  const char* token() { return tok.c_str(); }
  void info(char* o, size_t c) { snprintf(o, c, "{}"); }
  void input(const uint8_t* d, size_t n) { in.append((const char*)d, n); }
  uint32_t logOldest() { return 0; }
  bool flashBegin(uint32_t s) { data.clear(); return s < 100000; }
  bool flashWrite(const uint8_t* d, size_t n) { data.append((const char*)d, n); return true; }
  bool flashCommit() { commits++; return true; }
  void flashAbort() { aborts++; }
  const char* flashError() { return "loi"; }
  void reboot() { boots++; }
};
struct Buf : dev::Io {
  std::string out;
  bool write(const uint8_t* d, size_t n) { out.append((const char*)d, n); return true; }
  int lastType() const {
    int t = -1;
    for (size_t i = 0; i + 5 <= out.size();) {
      t = (uint8_t)out[i];
      uint32_t n = 0;
      memcpy(&n, out.data() + i + 1, 4);
      i += 5 + n;
    }
    return t;
  }
};
static std::string frameOf(uint8_t type, const std::string& p) {
  std::string f(1, (char)type);
  uint32_t n = (uint32_t)p.size();
  f.append((const char*)&n, 4);
  return f + p;
}
static bool feed(dev::Session& s, const std::string& f) { return s.receive((const uint8_t*)f.data(), f.size()); }
static std::string macOf(const char* key, const std::string& msg) {
  Hmac256 h;
  h.init(key, strlen(key));
  h.update(msg.data(), msg.size());
  uint8_t o[32];
  h.final(o);
  return std::string((const char*)o, 32);
}

static void t_devlink() {
  static uint8_t rx[dev::kMaxPayload];
  const std::string nonce(16, '\x5a'), cn(16, '\x11');
  {
    FakeDev d;
    dev::Session s(d, rx);
    Buf io;
    s.open(&io);
    CHECK(io.lastType() == dev::M_HELLO);
    CHECK(!feed(s, frameOf(dev::M_INPUT, "x")) && d.in.empty());   // chưa xác thực thì đóng
  }
  {
    FakeDev d;
    dev::Session s(d, rx);
    Buf io;
    s.open(&io);
    CHECK(!feed(s, frameOf(dev::M_AUTH, cn + macOf("wrong", "devlink-auth" + nonce + cn))));
    CHECK(!s.authed());
  }
  {
    FakeDev d;
    d.tok = "";
    dev::Session s(d, rx);
    Buf io;
    s.open(&io);
    CHECK(!feed(s, frameOf(dev::M_AUTH, cn + macOf("", "devlink-auth" + nonce + cn))));   // chưa cấp mã → từ chối
  }
  FakeDev d;
  dev::Session s(d, rx);
  Buf io;
  s.open(&io);
  CHECK(feed(s, frameOf(dev::M_AUTH, cn + macOf("s3cret", "devlink-auth" + nonce + cn))) && s.authed());
  CHECK(io.lastType() == dev::M_AUTH_OK);
  CHECK(feed(s, frameOf(dev::M_INPUT, "help\n")) && d.in == "help\n");

  std::string img(5000, 'F'), head;
  uint32_t n = (uint32_t)img.size();
  head.append((const char*)&n, 4);
  Sha256 sh;
  sh.update(img.data(), img.size());
  uint8_t dg[32];
  sh.final(dg);
  head.append((const char*)dg, 32);
  const std::string sig = macOf("s3cret", "devlink-fw" + nonce + cn + head);

  CHECK(feed(s, frameOf(dev::M_FLASH_BEGIN, head + std::string(32, '\0'))) && !s.flashing());   // chữ ký sai
  CHECK(feed(s, frameOf(dev::M_FLASH_BEGIN, head + sig)) && s.flashing());
  CHECK(feed(s, frameOf(dev::M_FLASH_DATA, std::string(4000, 'F'))));
  CHECK(feed(s, frameOf(dev::M_FLASH_END, "")) && d.commits == 0 && d.aborts == 1);             // thiếu byte
  CHECK(feed(s, frameOf(dev::M_FLASH_BEGIN, head + sig)));
  CHECK(feed(s, frameOf(dev::M_FLASH_DATA, std::string(4000, 'F'))));
  CHECK(feed(s, frameOf(dev::M_FLASH_DATA, std::string(1000, 'X'))));
  CHECK(feed(s, frameOf(dev::M_FLASH_END, "")) && d.commits == 0 && d.aborts == 2);             // sai nội dung
  CHECK(feed(s, frameOf(dev::M_FLASH_BEGIN, head + sig)));
  std::string all = frameOf(dev::M_FLASH_DATA, img.substr(0, 4096)) + frameOf(dev::M_FLASH_DATA, img.substr(4096)) + frameOf(dev::M_FLASH_END, "");
  for (size_t i = 0; i < all.size(); i += 7) CHECK(feed(s, all.substr(i, 7)) || !"mảnh nhỏ");
  CHECK(d.commits == 1 && d.data == img && io.lastType() == dev::M_FLASH_OK);
  CHECK(feed(s, frameOf(dev::M_FLASH_BEGIN, head + sig)) && s.flashing());
  s.close();
  CHECK(d.aborts == 3);                                                                          // đứt giữa chừng → hủy
  std::string huge = frameOf(dev::M_AUTH, "");
  uint32_t big = 1u << 20;
  memcpy(&huge[1], &big, 4);
  s.open(&io);
  CHECK(!feed(s, huge));
}

static void t_ring() {
  dev::LogRing r;
  uint8_t b[8], o[16];
  r.begin(b, sizeof b);
  r.write((const uint8_t*)"abcde", 5);
  r.write((const uint8_t*)"fghij", 5);
  uint32_t c = 0;
  size_t n = r.read(c, o, sizeof o);
  CHECK(n == 8 && !memcmp(o, "cdefghij", 8) && c == 10);
  CHECK(r.read(c, o, sizeof o) == 0);
}

int main() {
  t_sha(); t_json(); t_link_auth(); t_link_lockout(); t_link_stream(); t_button(); t_devlink(); t_ring();
  printf("link_tests: %d đạt, %d trượt\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
