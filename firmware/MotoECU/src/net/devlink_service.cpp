#include "devlink_service.h"
#include <Preferences.h>
#include <esp_ota_ops.h>
#include "console.h"
#include "dev_config.h"
#include "wifi_net.h"
#include "../config/build_flags.h"

#if FEATURE_DEVLINK
#include <Update.h>
#include <WiFi.h>
#include <esp_random.h>
#include <esp_system.h>
#include "../dev/devlink_session.h"
#include "../dev/perf.h"
#endif

namespace moto {

static const char* const kNs = "motoota";
static const uint8_t kMaxBoots = 3;        // bản mới khởi động quá chừng này lần mà chưa "khỏe" → quay về bản cũ
static const uint32_t kHealthyMs = 30000;

void devBootCheck() {
  Preferences p;
  p.begin(kNs, false);
  if (p.getBool("pending", false)) {
    uint8_t n = (uint8_t)(p.getUChar("boots", 0) + 1);
    if (n > kMaxBoots) {
      p.putBool("pending", false);
      p.end();
      const esp_partition_t* other = esp_ota_get_next_update_partition(nullptr);
      if (other && esp_ota_set_boot_partition(other) == ESP_OK) esp_restart();
      return;
    }
    p.putUChar("boots", n);
  }
  p.end();
}

// Cho bộ cập nhật tại chỗ (update/fw_installer): đánh dấu bản mới chưa "khỏe" để devBootCheck quay về bản cũ nếu nó hỏng.
void devMarkUpdatePending() {
  Preferences p;
  p.begin(kNs, false);
  p.putBool("pending", true);
  p.putUChar("boots", 0);
  p.end();
}

void devHealthTick() {
  static bool done = false;
  if (done || millis() < kHealthyMs) return;
  done = true;
  Preferences p;
  p.begin(kNs, false);
  if (p.getBool("pending", false)) p.putBool("pending", false);
  p.end();
}

#if FEATURE_DEVLINK

// Dấu nhận biết: công cụ nạp kiểm tra bản mới có DevLink không, tránh nạp xong rồi mất đường không dây.
static const char kCapable[] = "MOTO-DEVLINK-CAPABLE";
static const uint16_t kPort = 3333;
static const uint32_t kIdleMs = 60000;
static DevHooks g_hooks;
static bool g_hooksSet = false;
static volatile bool g_running = false, g_want = false, g_kick = false;
static TaskHandle_t g_task = nullptr;

struct TcpIo : dev::Io {
  WiFiClient c;
  bool write(const uint8_t* d, size_t n) override {
    uint32_t t0 = millis();
    while (n) {
      size_t w = c.write(d, n);
      d += w;
      n -= w;
      if (n) {
        if (!c.connected() || millis() - t0 > 5000) return false;
        vTaskDelay(2);
      }
    }
    return true;
  }
};

struct EspTarget : dev::Target {
  bool rebootAsked = false;
  String err;
  void random(uint8_t* out, size_t n) override { esp_fill_random(out, n); }
  const char* token() override { return devConfig().devToken; }
  void info(char* out, size_t cap) override {
    const esp_partition_t* run = esp_ota_get_running_partition();
    char ip[20];
    wifiIpText(ip, sizeof ip);
    const ::dev::Perf pf = ::dev::perfTake();
    const uint32_t fr = pf.frames ? pf.frames : 1;
    snprintf(out, cap,
             "{\"marker\":\"%s\",\"name\":\"%s\",\"fw\":\"%s\",\"built\":\"%s %s\",\"partition\":\"%s\",\"slot_bytes\":%u,\"reset_reason\":%d,"
             "\"uptime_s\":%u,\"heap\":%u,\"heap_min\":%u,\"psram\":%u,\"ip\":\"%s\",\"rssi\":%d,"
             "\"perf\":{\"frames\":%u,\"render_us\":%u,\"render_max\":%u,\"push_us\":%u,\"push_max\":%u,\"kb_per_frame\":%u,\"big\":%u,\"loop_gap_max_ms\":%u,\"touch_gap_max_ms\":%u}}",
             kCapable, devConfig().name, g_hooks.fw, __DATE__, __TIME__, run ? run->label : "?", (unsigned)(run ? run->size : 0),
             (int)esp_reset_reason(), (unsigned)(millis() / 1000), (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMinFreeHeap(),
             (unsigned)ESP.getFreePsram(), ip, wifiRssi(),
             (unsigned)pf.frames, (unsigned)(pf.renderUs / fr), (unsigned)pf.renderMax, (unsigned)(pf.pushUs / fr), (unsigned)pf.pushMax,
             (unsigned)(pf.bytes / 1024 / fr), (unsigned)pf.full, (unsigned)pf.loopGapMax, (unsigned)pf.touchGapMax);
  }
  void input(const uint8_t* d, size_t n) override { console().inject(d, n); }
  uint32_t logOldest() override { return console().logOldest(); }
  bool flashBegin(uint32_t size) override {
    if (!esp_ota_get_next_update_partition(nullptr)) {
      err = "Bang phan vung khong co khe OTA (nap bang cap USB mot lan)";
      return false;
    }
    if (g_hooks.flashStart) g_hooks.flashStart();
    console().printf("[DEV] bat dau nap qua mang: %u byte\n", (unsigned)size);
    if (!Update.begin(size, U_FLASH)) { err = Update.errorString(); return false; }
    return true;
  }
  bool flashWrite(const uint8_t* d, size_t n) override {
    if (Update.write(const_cast<uint8_t*>(d), n) != n) { err = Update.errorString(); return false; }
    return true;
  }
  bool flashCommit() override {
    if (!Update.end(true)) { err = Update.errorString(); return false; }
    Preferences p;
    p.begin(kNs, false);
    p.putBool("pending", true);
    p.putUChar("boots", 0);
    p.end();
    console().println("[DEV] nap xong, cho lenh khoi dong lai");
    return true;
  }
  void flashAbort() override {
    Update.abort();
    console().println("[DEV] huy luot nap");
  }
  const char* flashError() override { return err.c_str(); }
  void reboot() override { rebootAsked = true; }
  bool traceSet(bool on) override {
    if (!g_hooks.trace) return false;
    g_hooks.trace->enable(on);
    return true;
  }
  size_t traceRead(uint8_t* out, size_t cap) override { return g_hooks.trace ? g_hooks.trace->read(out, cap) : 0; }
  bool stAvailable() override { return g_hooks.stSubmit && g_hooks.stPoll; }
  bool stSubmit(const char* line) override { return g_hooks.stSubmit && g_hooks.stSubmit(line); }
  int stPoll(char* out, size_t cap) override { return g_hooks.stPoll ? g_hooks.stPoll(out, cap) : 0; }
};

static void devTask(void*) {
  static EspTarget target;
  static uint8_t* rx = (uint8_t*)ps_malloc(dev::kMaxPayload);
  if (!rx) rx = (uint8_t*)malloc(dev::kMaxPayload);
  static dev::Session session(target, rx);
  static uint8_t buf[1460];
  static TcpIo io;
  static WiFiServer server(kPort);
  bool open = false;
  uint32_t lastRx = 0;
  for (;;) {
    // Mở cổng chỉ khi DevLink bật VÀ đã có ngăn xếp mạng (mở khi chưa có sẽ lỗi); WiFi tắt/bật lúc chạy cũng tự theo.
    const bool want = g_want && (wifiRunning() || g_hooks.usbNet);
    if (want != open) {
      open = want;
      if (open) {
        server.begin();
        server.setNoDelay(true);
        g_running = true;
        console().println("[DEV] DevLink mo o cong 3333 (go \":dev\" de xem ma)");
      } else {
        session.close();
        io.c.stop();
        server.end();
        g_running = false;
        console().println("[DEV] DevLink da dong");
      }
    }
    if (g_kick) { g_kick = false; session.close(); io.c.stop(); }
    if (!open) {
      while (target.stPoll((char*)buf, sizeof buf) > 0) {}
      vTaskDelay(pdMS_TO_TICKS(100));
      continue;
    }
    WiFiClient incoming = server.available();
    if (incoming) {
      if (io.c && io.c.connected() && session.authed()) {
        incoming.stop();                       // đang có người dùng: từ chối
      } else {
        session.close();
        io.c.stop();
        io.c = incoming;
        io.c.setNoDelay(true);
        lastRx = millis();
        session.open(&io);
      }
    }
    if (session.isOpen()) {
      int n = io.c.available();
      bool ok = true;
      if (n > 0) {
        n = io.c.read(buf, n > (int)sizeof buf ? sizeof buf : n);
        if (n > 0) {
          lastRx = millis();
          ok = session.receive(buf, (size_t)n);
        }
      }
      if (ok && session.wantsLog()) {
        size_t m = console().logRead(session.logCursor(), buf, sizeof buf);
        if (m) ok = session.sendLog(buf, m);
      }
      if (ok && session.wantsTrace()) {
        size_t m = target.traceRead(buf, 1400);
        if (m) ok = session.sendTrace(buf, m);
      }
      if (ok && session.authed()) {
        int m = target.stPoll((char*)buf, sizeof buf);
        if (m > 0) ok = session.sendSt((const char*)buf, (size_t)m);
      }
      // Phiên đang xem log / vết được giữ lâu; phiên chưa xác thực hoặc bỏ dở bị ngắt.
      bool idle = millis() - lastRx > (session.authed() ? ((session.wantsLog() || session.wantsTrace()) ? 3600000u : kIdleMs) : 5000u);
      if (!ok || idle || !io.c.connected()) {
        session.close();
        io.c.stop();
      }
      if (target.rebootAsked) {
        io.c.flush();
        io.c.stop();
        delay(200);
        esp_restart();
      }
      vTaskDelay(n > 0 ? 1 : pdMS_TO_TICKS(4));
    } else {
      while (target.stPoll((char*)buf, sizeof buf) > 0) {}   // trả lời của phiên đã đóng: bỏ, kẻo chặn hàng đợi thẻ nhớ
      vTaskDelay(pdMS_TO_TICKS(50));
    }
  }
}

void devlinkApply() {
  if (!g_hooksSet) return;
  const bool on = devConfig().devlink;
  g_want = on;
  if (on && !g_task && xTaskCreatePinnedToCore(devTask, "devlink", 8192, nullptr, 2, &g_task, 0) != pdPASS) {
    g_task = nullptr;
    console().println("[DEV] LOI: khong tao duoc tac vu DevLink");
  }
  wifiSetDevlinkAdvert(on);
}
void devlinkKick() { g_kick = true; }
void devlinkStart(const DevHooks& h) {
  g_hooks = h;
  g_hooksSet = true;
  devlinkApply();
}

bool devlinkRunning() { return g_running; }

#else
void devlinkStart(const DevHooks&) {}
bool devlinkRunning() { return false; }
void devlinkApply() {}
void devlinkKick() {}
#endif

}  // namespace moto
