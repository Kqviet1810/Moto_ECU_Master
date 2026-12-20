#include "net_service.h"
#include <Preferences.h>
#include <freertos/queue.h>
#include <atomic>
#include <new>
#include "ble_nus.h"
#include "console.h"
#include "dev_config.h"
#include "devlink_service.h"
#include "usb_gadget.h"
#include "web_server.h"
#include "wifi_net.h"
#include "../config/build_flags.h"

namespace moto {

static const char* const kPublicUrl = "https://kqviet1810.github.io/Moto_ECU_Master/";
static const uint32_t kSerialIdleMs = 10000;   // USB serial không báo lúc đóng: im 10 s thì thôi gửi (trang ping mỗi 2 s)
static const int kWsSlots = 4;

static NetHooks g_hooks;
static TaskHandle_t g_task = nullptr;
static QueueHandle_t g_events = nullptr;       // từ luồng BLE / httpd tới luồng link
static QueueHandle_t g_keys = nullptr;         // từ luồng link tới loop()
static volatile uint32_t g_publishAt = 0;
static bool g_bleOn = false, g_rebootNeeded = false;
static uint32_t g_rebootAt = 0;
static volatile bool g_sweepReq = false;

bool netTakeSweepRequest() {
  bool r = g_sweepReq;
  g_sweepReq = false;
  return r;
}

// Yêu cầu áp dụng cấu hình mạng KHÔNG khởi động lại. Gọi từ luồng nào cũng được; việc thật chỉ chạy trong luồng link
// (cùng luồng với wifiPoll, nên không tranh chấp trạng thái WiFi).
enum : uint8_t { RQ_WIFI = 1, RQ_DEV = 2, RQ_KICK = 4, RQ_BLE = 8 };
static std::atomic<uint8_t> g_req(0);
static void request(uint8_t r) { g_req.fetch_or(r); }

// Chế độ USB mạng/MIDI mà khởi động hỏng 3 lần liền thì tự trả về serial, để luôn nạp code qua cáp được.
static bool g_usbTrying = false;
static void usbTry(uint8_t count) {
  Preferences p;
  p.begin("motousb", false);
  p.putUChar("tries", count);
  p.end();
}

enum EvType : uint8_t { EV_WS_OPEN, EV_WS_DATA, EV_WS_CLOSE, EV_BLE_OPEN, EV_BLE_DATA, EV_BLE_CLOSE };
struct Event {
  uint8_t type, trusted;
  uint16_t len;
  int fd;
  uint8_t data[200];
};

static void post(uint8_t type, int fd, bool trusted, const uint8_t* d, size_t n) {
  if (!g_events) return;
  do {
    Event e;
    e.type = type;
    e.trusted = trusted;
    e.fd = fd;
    e.len = (uint16_t)(n > sizeof e.data ? sizeof e.data : n);
    if (e.len) memcpy(e.data, d, e.len);
    if (xQueueSend(g_events, &e, pdMS_TO_TICKS(20)) != pdTRUE) return;
    d += e.len;
    n -= e.len;
  } while (n);
  if (g_task) xTaskNotifyGive(g_task);
}

// ---------------------------------------------------------------- phía thiết bị của giao thức ----------
struct EspHost : link::Host {
  uint32_t lastSeq = 0, seenAt = 0;
  uint32_t nowMs() override { return millis(); }
  uint32_t snapshot(ui::Data& d, ui::LinkInfo& l, uint32_t& age) override {
    uint32_t s = g_hooks.svc->latest(d, l);
    if (s != lastSeq) { lastSeq = s; seenAt = g_publishAt; }
    age = millis() - seenAt;
    return s;
  }
  void ecuCommand(link::EcuCmd c) override { g_hooks.ecuCommand(c); }
  const char* deviceName() override { return devConfig().name; }
  const char* pairKey() override { return devConfig().key; }
  const char* fwVersion() override { return g_hooks.fw; }
  void stats(link::DeviceStats& s) override {
    s.heapFree = ESP.getFreeHeap();
    s.heapMin = ESP.getMinFreeHeap();
    s.heapLargest = ESP.getMaxAllocHeap();
    s.psramFree = ESP.getFreePsram();
    s.psramTotal = ESP.getPsramSize();
    s.uptimeS = millis() / 1000;
  }
  bool hasConfig() override { return true; }
  bool hasStorage() override { return g_hooks.storageSubmit && g_hooks.storagePoll; }
  bool storageSubmit(int client, const char* line) override { return g_hooks.storageSubmit(client, line); }
  int storagePoll(int* client, char* out, size_t cap) override { return g_hooks.storagePoll(client, out, cap); }
  void getConfig(link::NetConfig& n) override {
    const DevConfig& c = devConfig();
    n.ble = c.ble;
    n.wifi = c.wifi;
    n.usb = c.usb;
    strlcpy(n.ssid, c.ssid, sizeof n.ssid);
    n.passSet = c.pass[0] != 0;
    strlcpy(n.apSsid, c.name, sizeof n.apSsid);
    strlcpy(n.apPass, c.apPass, sizeof n.apPass);
    snprintf(n.host, sizeof n.host, "%s.local", c.name);
    for (char* p = n.host; *p; p++) *p = (char)tolower(*p);
    wifiIpText(n.ip, sizeof n.ip);
    n.rebootNeeded = g_rebootNeeded;
  }
  bool setConfig(const link::NetConfigSet& s) override {
    DevConfig& c = devConfig();
    const bool wifiChg = (s.wifi >= 0 && (uint8_t)s.wifi != c.wifi) || (s.hasSsid && strcmp(s.ssid, c.ssid)) || (s.hasPass && strcmp(s.pass, c.pass));
    const bool bleChg = s.ble >= 0 && (s.ble != 0) != c.ble;
    const bool rebootChg = s.usb >= 0 && (uint8_t)s.usb != c.usb;
    if (s.ble >= 0) c.ble = s.ble != 0;
    if (s.wifi >= 0) c.wifi = (uint8_t)s.wifi;
    if (s.usb >= 0) c.usb = (uint8_t)s.usb;
    if (s.hasSsid) strlcpy(c.ssid, s.ssid, sizeof c.ssid);
    if (s.hasPass) strlcpy(c.pass, s.pass, sizeof c.pass);
    devConfigSave();
    if (rebootChg) g_rebootNeeded = true;   // cổng USB vẫn cần khởi động lại; WiFi và Bluetooth áp dụng ngay
    if (bleChg) request(RQ_BLE);
    if (wifiChg && !rebootChg) request(RQ_WIFI);
    if (s.reboot) g_rebootAt = millis() + 800;   // để câu trả lời kịp đi
    return true;
  }
};

// ---------------------------------------------------------------- các đường truyền ----------
struct SerialSink : link::Sink {
  bool send(const uint8_t* d, size_t n, bool droppable) override {
    Stream* p = console().port();
    if (!p) return false;
    // Máy tính không đọc kịp: bỏ khung số thay vì chờ.
    if (droppable && p == (Stream*)&Serial && (size_t)Serial.availableForWrite() < n) return false;
    return p->write(d, n) == n;
  }
};
struct BleSink : link::Sink {
  bool send(const uint8_t* d, size_t n, bool) override { return bleSend(d, n); }
};
struct MidiSink : link::Sink {
  bool send(const uint8_t* d, size_t n, bool) override { return usbMidiSend(d, n); }
};
struct WsSink : link::Sink {
  int fd = -1, slot = -1;
  bool send(const uint8_t* d, size_t n, bool droppable) override { return webSend(fd, d, n, droppable); }
};

static EspHost g_host;
static link::Server* g_server = nullptr;
static SerialSink g_serialSink;
static BleSink g_bleSink;
static MidiSink g_midiSink;
static WsSink g_ws[kWsSlots];
static int g_serialSlot = -1, g_bleSlot = -1, g_midiSlot = -1;

// ---------------------------------------------------------------- console ----------
static void printPair() {
  char url[220];
  netPairUrl(url, sizeof url);
  console().printf("[PAIR] %s\n", url);
}

static void printInfo() {
  const DevConfig& c = devConfig();
  static const char* const wm[] = {"tat", "tu phat", "vao WiFi nha/hotspot"};
  static const char* const um[] = {"serial", "mang", "midi"};
  char ip[20];
  wifiIpText(ip, sizeof ip);
  console().printf("[NET] %s | BLE %s | WiFi %s%s%s | USB %s | DevLink %s\n", c.name, c.ble ? "bat" : "tat", wm[c.wifi % 3],
                   ip[0] ? " " : "", ip, um[c.usb % 3], c.devlink ? "bat" : "tat");
  console().printf("[NET] RAM trong: %u (thap nhat %u, khoi lon nhat %u) | PSRAM trong: %u\n", (unsigned)ESP.getFreeHeap(),
                   (unsigned)ESP.getMinFreeHeap(), (unsigned)ESP.getMaxAllocHeap(), (unsigned)ESP.getFreePsram());
}

static void rebootSoon() {
  console().println("[NET] da luu, khoi dong lai...");
  g_rebootAt = millis() + 500;
}

// Đọc một từ, chấp nhận "có dấu cách" trong ngoặc kép. Sửa chuỗi tại chỗ.
static char* word(char*& s) {
  while (*s == ' ') s++;
  if (!*s) return nullptr;
  char end = ' ';
  if (*s == '"') { end = '"'; s++; }
  char* w = s;
  while (*s && *s != end) s++;
  if (*s) *s++ = 0;
  return w;
}

static void command(char* line) {
  DevConfig& c = devConfig();
  char* s = line;
  char* cmd = word(s);
  char* a = word(s);
  if (!cmd || !strcmp(cmd, "help")) {
    console().println("[NET] :info | :pair | :ble on|off | :wifi off|ap|sta \"ten\" \"matkhau\" | :usb serial|net|midi | "
                      ":dev [on|off] | :sweep | :newkey | :reboot");
  } else if (!strcmp(cmd, "info")) {
    printInfo();
  } else if (!strcmp(cmd, "pair")) {
    printPair();
  } else if (!strcmp(cmd, "ble") && a && (!strcmp(a, "on") || !strcmp(a, "off"))) {
    c.ble = !strcmp(a, "on");
    devConfigSave();
    request(RQ_BLE);
  } else if (!strcmp(cmd, "wifi") && a) {
    if (!strcmp(a, "off")) c.wifi = link::NW_OFF;
    else if (!strcmp(a, "ap")) c.wifi = link::NW_AP;
    else if (!strcmp(a, "sta")) {
      char* ssid = word(s);
      char* pass = word(s);
      if (ssid) {
        if (pass && strlen(pass) < 8) { console().println("[NET] mat khau phai tu 8 ky tu"); return; }
        strlcpy(c.ssid, ssid, sizeof c.ssid);
        strlcpy(c.pass, pass ? pass : "", sizeof c.pass);
      }
      if (!c.ssid[0]) { console().println("[NET] thieu ten WiFi"); return; }
      c.wifi = link::NW_STA;
    } else return;
    devConfigSave();
    request(RQ_WIFI);
  } else if (!strcmp(cmd, "usb") && a) {
    if (!strcmp(a, "serial")) c.usb = link::NU_SERIAL;
    else if (!strcmp(a, "net")) c.usb = link::NU_NET;
    else if (!strcmp(a, "midi")) c.usb = link::NU_MIDI;
    else return;
    devConfigSave();
    rebootSoon();
  } else if (!strcmp(cmd, "dev")) {
    if (a && (!strcmp(a, "on") || !strcmp(a, "off"))) {
      c.devlink = !strcmp(a, "on");
      devConfigSave();
      request(RQ_DEV);
    } else {
      // Mã DevLink cho phép nạp firmware: chỉ in khi người dùng tự hỏi trên console.
      char host[24];
      strlcpy(host, c.name, sizeof host);
      for (char* p = host; *p; p++) *p = (char)tolower(*p);
      console().printf("[DEV] %s | host %s.local | token %s\n", c.devlink ? "bat" : "tat (go :dev on)", host, c.devToken);
    }
  } else if (!strcmp(cmd, "sweep")) {
    // Chỉ phát lệnh ĐỌC bảng 0x00..0xFF (xem Prober::inventory); mất vài chục giây, chỉ làm khi xe đứng yên, khóa điện bật.
    g_sweepReq = true;
    console().println("[NET] se quet toan bo bang 0x00..0xFF o lan ket noi ke tiep (chi doc)");
  } else if (!strcmp(cmd, "newkey")) {
    devConfigNewKey();
    console().println("[NET] da doi ma ghep noi, mat khau WiFi thiet bi va ma DevLink");
    request(RQ_KICK | RQ_WIFI);
  } else if (!strcmp(cmd, "reboot")) {
    g_rebootAt = millis() + 100;
  } else {
    console().println("[NET] lenh la, go :help");
  }
}

// Phân dòng console: '{' → giao thức web, ':' → lệnh cấu hình, còn lại là phím lệnh một ký tự.
static void serialPoll() {
  enum Mode : uint8_t { M_START, M_JSON, M_CMD };
  static Mode mode = M_START;
  static char line[160];
  static size_t len = 0;
  for (int budget = 256; budget > 0 && console().available(); budget--) {
    int ch = console().read();
    if (ch < 0) break;
    uint8_t b = (uint8_t)ch;
    if (mode == M_START) {
      if (b == '{') {
        mode = M_JSON;
        if (g_serialSlot < 0) g_serialSlot = g_server->attach(&g_serialSink, true, kSerialIdleMs);
      } else if (b == ':') {
        mode = M_CMD;
        len = 0;
        continue;
      } else {
        if (b != '\r' && b != '\n') xQueueSend(g_keys, &b, 0);
        continue;
      }
    }
    if (mode == M_JSON) {
      g_server->receive(g_serialSlot, &b, 1);
      if (b == '\n') mode = M_START;
    } else if (b == '\n' || b == '\r') {
      line[len] = 0;
      mode = M_START;
      command(line);
    } else if (len + 1 < sizeof line) {
      line[len++] = (char)b;
    }
  }
}

static void handle(const Event& e) {
  if (e.type == EV_WS_OPEN) {
    for (WsSink& w : g_ws) {   // số socket được dùng lại: bỏ phiên cũ (nếu lỡ mất thông báo đóng)
      if (w.fd == e.fd) { g_server->detach(w.slot); w.fd = w.slot = -1; }
    }
    for (WsSink& w : g_ws) {
      if (w.fd >= 0) continue;
      w.fd = e.fd;
      w.slot = g_server->attach(&w, e.trusted != 0);
      return;
    }
    return;
  }
  if (e.type == EV_WS_DATA || e.type == EV_WS_CLOSE) {
    for (WsSink& w : g_ws) {
      if (w.fd != e.fd) continue;
      if (e.type == EV_WS_DATA) g_server->receive(w.slot, e.data, e.len);
      else { g_server->detach(w.slot); w.fd = w.slot = -1; }
    }
    return;
  }
  if (e.type == EV_BLE_OPEN) {
    g_server->detach(g_bleSlot);
    g_bleSlot = g_server->attach(&g_bleSink, false);   // không dây, không mật khẩu: phải có mã ghép nối
  } else if (e.type == EV_BLE_DATA) {
    g_server->receive(g_bleSlot, e.data, e.len);
  } else {
    g_server->detach(g_bleSlot);
    g_bleSlot = -1;
  }
}

static WsEvents wsEvents() {
  return {[](int fd, bool trusted) { post(EV_WS_OPEN, fd, trusted, nullptr, 0); },
          [](int fd, const uint8_t* d, size_t n) { post(EV_WS_DATA, fd, false, d, n); },
          [](int fd) { post(EV_WS_CLOSE, fd, false, nullptr, 0); }};
}

// Máy chủ web chỉ chạy khi có đường mạng (WiFi đang bật hoặc USB mạng): bật/tắt theo WiFi lúc chạy.
static void ensureWeb() {
  const bool want = wifiRunning() || usbNetIp();
  if (want && !webRunning()) {
    if (!webStart(wsEvents(), usbNetIp())) console().println("[NET] LOI: khong mo duoc may chu web");
  } else if (!want && webRunning()) {
    webStop();
  }
}

static BleEvents bleEvents() {
  return {[]() { post(EV_BLE_OPEN, 0, false, nullptr, 0); },
          [](const uint8_t* d, size_t n) { post(EV_BLE_DATA, 0, false, d, n); },
          []() { post(EV_BLE_CLOSE, 0, false, nullptr, 0); }};
}

static void servicePending() {
  const uint8_t r = g_req.exchange(0);
  if (!r) return;
  if (r & RQ_KICK) {   // mã ghép nối mới: các máy đang nối bằng mã cũ phải nối lại
    for (WsSink& w : g_ws)
      if (w.fd >= 0) webClose(w.fd);
    devlinkKick();
    bleDisconnectAll();
  }
  if (r & RQ_BLE) {   // Bluetooth bật/tắt không khởi động lại: tắt = ngừng quảng bá + ngắt máy đang nối (ngăn xếp BLE giữ nguyên)
    if (devConfig().ble) g_bleOn = bleStart(devConfig().name, bleEvents());
    else { bleStop(); g_bleOn = false; }
    wifiSetBleActive(g_bleOn);   // chung sóng với BLE thì WiFi phải ngủ giữa các nhịp
  }
  if (r & RQ_WIFI) {
    wifiApply(devConfig(), g_bleOn);
    ensureWeb();
    devlinkApply();   // DevLink theo WiFi: tắt WiFi thì đóng cổng, bật lại thì mở lại
  } else if (r & RQ_DEV) {
    devlinkApply();
  }
  printInfo();
}

static void linkTask(void*) {
  static Event e;
  static uint8_t midi[320];
  uint8_t lastHz = 0;
  for (;;) {
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(5));   // dậy ngay khi ECU có số mới
    while (xQueueReceive(g_events, &e, 0) == pdTRUE) handle(e);
    serialPoll();
    if (usbMidiConnected()) {
      if (g_midiSlot < 0) g_midiSlot = g_server->attach(&g_midiSink, true, kSerialIdleMs);
      int n;
      while ((n = usbMidiRead(midi, sizeof midi)) > 0) g_server->receive(g_midiSlot, midi, (size_t)n);
    }
    g_server->tick();
    wifiPoll();
    servicePending();
    if (g_usbTrying && millis() > 15000) { g_usbTrying = false; usbTry(0); }
    // Đọc ECU nhanh theo nhu cầu người xem; không ai xem thì như cũ.
    uint8_t hz = g_server->maxHz();
    if (hz != lastHz) {
      lastHz = hz;
      g_hooks.svc->setPollMs(link::pollMsFor(hz));
    }
    if (g_rebootAt && (int32_t)(millis() - g_rebootAt) >= 0) {
      console().flush();
      delay(100);
      ESP.restart();
    }
  }
}

static void onPublish(void*) {
  g_publishAt = millis();
  if (g_task) xTaskNotifyGive(g_task);
}

void netConsoleBegin() {
  console().begin(115200);
  Serial.setTxTimeoutMs(5);            // không có máy nào đọc thì không được làm khựng firmware
  DevConfig& c = devConfig();
  if (c.usb == link::NU_SERIAL) return;
  Preferences p;
  p.begin("motousb", true);
  uint8_t tries = p.getUChar("tries", 0);
  p.end();
  if (tries >= 3) {
    c.usb = link::NU_SERIAL;
    devConfigSave();
    usbTry(0);
    console().println("[USB] che do USB truoc khoi dong loi 3 lan, quay ve serial");
    return;
  }
  usbTry((uint8_t)(tries + 1));
  g_usbTrying = true;
  Stream* usb = usbGadgetStart(c.usb);
  if (usb) console().use(usb);
}

void netBegin(const NetHooks& h) {
  g_hooks = h;
  const DevConfig& c = devConfig();
  for (WsSink& w : g_ws) w.fd = w.slot = -1;
  void* mem = ps_malloc(sizeof(link::Server));
  if (!mem) mem = malloc(sizeof(link::Server));
  g_server = new (mem) link::Server(g_host);
  g_events = xQueueCreate(12, sizeof(Event));
  g_keys = xQueueCreate(8, 1);

  if (c.ble) g_bleOn = bleStart(c.name, bleEvents());
  wifiStart(c, g_bleOn);
  ensureWeb();
  xTaskCreatePinnedToCore(linkTask, "link", 8192, nullptr, 3, &g_task, 0);
  h.svc->setOnPublish(onPublish, nullptr);
  printInfo();
  printPair();
}

int netReadKey() {
  uint8_t c;
  return (g_keys && xQueueReceive(g_keys, &c, 0) == pdTRUE) ? c : -1;
}

void netPairUrl(char* out, size_t n) {
  const DevConfig& c = devConfig();
  if (c.wifi == link::NW_OFF) snprintf(out, n, "%s#/pair/n=%s&k=%s", kPublicUrl, c.name, c.key);
  else snprintf(out, n, "%s#/pair/n=%s&k=%s&s=%s&p=%s", kPublicUrl, c.name, c.key, c.name, c.apPass);
}

void netLocalUrl(char* out, size_t n) {
  const DevConfig& c = devConfig();
  char ip[20];
  wifiIpText(ip, sizeof ip);
  if (!ip[0]) { if (n) out[0] = 0; return; }
  snprintf(out, n, "http://%s/#/pair/n=%s&k=%s", ip, c.name, c.key);
}

void netWifiQr(char* out, size_t n) {
  const DevConfig& c = devConfig();
  if (!wifiApActive()) { if (n) out[0] = 0; return; }
  snprintf(out, n, "WIFI:T:WPA;S:%s;P:%s;;", c.name, c.apPass);
}

const char* netIdentText() {
  static char t[48];
  snprintf(t, sizeof t, "%s  ma %s", devConfig().name, devConfig().key);
  return t;
}

void netStatus(NetStatus& s) {
  const DevConfig& c = devConfig();
  memset(&s, 0, sizeof s);
  s.ble = c.ble;
  s.devlink = c.devlink;
  s.wifi = c.wifi;
  s.usb = c.usb;
  s.passSet = c.pass[0] != 0;
  s.wifiState = wifiState();
  strlcpy(s.name, c.name, sizeof s.name);
  strlcpy(s.key, c.key, sizeof s.key);
  strlcpy(s.ssid, c.ssid, sizeof s.ssid);
  wifiIpText(s.ip, sizeof s.ip);
  uint8_t n = (g_serialSlot >= 0) + (g_bleSlot >= 0) + (g_midiSlot >= 0);
  for (const WsSink& w : g_ws) n += w.fd >= 0;
  s.clients = n;
}

NetApplyResult netApply(const NetChange& n) {
  DevConfig& c = devConfig();
  const char* ssid = n.hasSsid ? n.ssid : c.ssid;
  const char* pass = n.hasPass ? n.pass : c.pass;
  uint8_t wifi = n.wifi >= 0 ? (uint8_t)n.wifi : c.wifi;
  if (wifi == link::NW_STA && (!ssid[0] || strlen(pass) < 8)) return NA_INVALID;
  const bool wifiChg = (n.wifi >= 0 && (uint8_t)n.wifi != c.wifi) || (n.hasSsid && strcmp(n.ssid, c.ssid)) || (n.hasPass && strcmp(n.pass, c.pass));
  const bool devChg = n.devlink >= 0 && (n.devlink != 0) != c.devlink;
  const bool bleChg = n.ble >= 0 && (n.ble != 0) != c.ble;
  const bool needReboot = n.usb >= 0 && (uint8_t)n.usb != c.usb;
  if (n.ble >= 0) c.ble = n.ble != 0;
  if (n.wifi >= 0) c.wifi = (uint8_t)n.wifi;
  if (n.usb >= 0) c.usb = (uint8_t)n.usb;
  if (n.devlink >= 0) c.devlink = n.devlink != 0;
  if (n.hasSsid) strlcpy(c.ssid, n.ssid, sizeof c.ssid);
  if (n.hasPass) strlcpy(c.pass, n.pass, sizeof c.pass);
  devConfigSave();
  if (needReboot) {   // cổng USB: chưa áp dụng ngay được
    rebootSoon();
    return NA_REBOOT;
  }
  if (bleChg) request(RQ_BLE);
  if (wifiChg) request(RQ_WIFI);
  else if (devChg) request(RQ_DEV);
  return NA_LIVE;
}

void netNewKey() {
  devConfigNewKey();
  console().println("[NET] da doi ma ghep noi, mat khau WiFi thiet bi va ma DevLink");
  request(RQ_KICK | RQ_WIFI);
}

void netFactoryReset() {
  // motonet: cấu hình mạng + mã ghép nối; motoota: mã DevLink; motousb: chế độ cổng USB
  static const char* const kNs[] = {"motonet", "motoota", "motousb"};
  for (const char* ns : kNs) {
    Preferences p;
    if (p.begin(ns, false)) {
      p.clear();
      p.end();
    }
  }
  console().println("[NET] dat ve cai dat goc: da xoa WiFi, ma ghep noi, ma DevLink, che do USB");
  rebootSoon();
}

void netToggleAp() {
  DevConfig& c = devConfig();
  c.wifi = c.wifi == link::NW_OFF ? link::NW_AP : link::NW_OFF;
  devConfigSave();
  console().printf("[NET] WiFi %s\n", c.wifi == link::NW_OFF ? "tat" : "tu phat");
  request(RQ_WIFI);
}

}  // namespace moto
