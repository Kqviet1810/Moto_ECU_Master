/*
  MotoECU - firmware chính: đọc ECU xe máy Honda qua K-line, hiển thị ECU MONITOR trên TFT 3.5" cảm ứng.

  Kiến trúc (một chiều):
      src/ui/        giao diện (LovyanGFX) - chỉ biết ui::Data
      src/core/      EcuManager (kết nối/poll/nối lại), SafetyPolicy (chỉ đọc), SignalRegistry, ui_adapter
      src/discovery/ bộ dò thông minh (đánh thức → nhận diện → kiểm kê bảng → đoán bố cục)
      src/decode/    giải mã + chấm điểm bố cục theo luật vật lý
      src/profiles/  dữ liệu họ ECU (profile + bố cục byte→tín hiệu)
      src/protocol/  khung Honda K-line (codec + phiên)
      src/transport/ ITransport: KLineTransport (M2, phần cứng thật) / SimEcuTransport (mô phỏng, đang dùng)
      src/config/    chân + cờ biên dịch

  TRẠNG THÁI: M0+M1+UI "Kết nối ECU". Nguồn dữ liệu khi tắt DEMO là ECU MÔ PHỎNG trong chip (SimEcuTransport), chưa phải xe thật:
  driver K-line thật (UART1 + L9637D) làm ở M2. Toàn bộ lệnh phát ra đều đi qua SafetyPolicy (chỉ đọc, KHÓA ghi/xóa DTC).

  Arduino IDE (xem README.md cùng thư mục):
    Board        : ESP32S3 Dev Module
    USB CDC On Boot : Enabled          (để Serial in ra qua cổng USB-C)
    Flash Size   : 4MB (32Mb)
    PSRAM        : QSPI PSRAM          (module N4R2 có 2 MB PSRAM Quad)
    Thư viện     : LovyanGFX (Library Manager)

  Chân theo sơ đồ 12/12 (src/config/board_pins.h): TFT CS=10 DC=16 RST=18 SCK=12 MOSI=11 MISO=13 · touch CS=14 IRQ=8 ·
  đèn nền=15 (mức CAO = sáng, qua Q7 AO3402).
*/
// Cấu hình Tools sai thì báo ngay lúc biên dịch (nạp lên rồi mới hỏng rất khó tìm). Xem README.md / HUONG_DAN_NAP.txt.
#ifndef BOARD_HAS_PSRAM
#error "Tools -> PSRAM phai chon 'QSPI PSRAM' (module ESP32-S3 N4R2)"
#endif
#if !defined(ARDUINO_USB_CDC_ON_BOOT) || !ARDUINO_USB_CDC_ON_BOOT
#error "Tools -> USB CDC On Boot phai chon 'Enabled'"
#endif

#include <Arduino.h>
#include <new>
#include <Preferences.h>
#include <time.h>
#include <math.h>
#include "driver/gpio.h"

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#include "src/config/board_pins.h"
#include "src/ui/ui.h"
#include "src/ui/diff_push.h"
#include "src/dev/perf.h"
#include "src/services/ecu_service.h"
#include "src/transport/sim_ecu_transport.h"
#include "src/transport/kline_transport.h"
#include "src/transport/switch_transport.h"
#include "src/transport/kline_bench.h"
#include "src/services/power_button.h"
#include "src/services/power_monitor.h"
#include "src/net/console.h"
#include "src/net/net_service.h"
#include "src/net/devlink_service.h"
#include "src/net/usb_gadget.h"
#include "src/storage_hw/storage_service.h"
#include "src/update/updater.h"
#include "src/storage/ui_bridge.h"

using moto::console;   // in ra USB-C, đồng thời giữ lại cho DevLink đọc qua WiFi
static constexpr const char* kFwVersion = "fw-1.1.4";   // khớp số phiên bản màn chào (ui::App::FW_VER); update/sign_fw.py đọc dòng này
static constexpr bool fwVerMatches(const char* fw, const char* ui) { return *fw == 0 ? *ui == 0 : (*ui != 0 && *fw == *ui && fwVerMatches(fw + 1, ui + 1)); }
static_assert(fwVerMatches(kFwVersion + 3, ui::App::FW_VER), "kFwVersion (fw-X.Y.Z) phai khop ui::App::FW_VER (X.Y.Z)");
static const char* const kDecoderVer = "dec-1";   // đổi khi thay đổi cách giải mã: phiên đã lưu ghi kèm để giải mã lại đúng bản

// ------------------------------------------------------------------------------------------------
// Cấu hình phần cứng cho LovyanGFX
// ------------------------------------------------------------------------------------------------
class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7796 _panel;
  lgfx::Bus_SPI _bus;
  lgfx::Light_PWM _light;
  lgfx::Touch_XPT2046 _touch;

 public:
  LGFX() {
    {
      auto cfg = _bus.config();
      cfg.spi_host = SPI2_HOST;
      cfg.spi_mode = 0;
      cfg.freq_write = 40000000;  // nếu hình bị nhiễu/sọc: hạ xuống 27000000 hoặc 20000000
      cfg.freq_read = 16000000;
      cfg.spi_3wire = false;
      cfg.use_lock = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk = 12;
      cfg.pin_mosi = 11;
      cfg.pin_miso = 13;  // chỉ XPT2046 dùng (chân SDO của TFT để hở)
      cfg.pin_dc = 16;
      _bus.config(cfg);
      _panel.setBus(&_bus);
    }
    {
      auto cfg = _panel.config();
      cfg.pin_cs = 10;
      cfg.pin_rst = 18;
      cfg.pin_busy = -1;
      cfg.panel_width = 320;
      cfg.panel_height = 480;
      cfg.offset_x = 0;
      cfg.offset_y = 0;
      cfg.offset_rotation = 0;
      cfg.dummy_read_pixel = 8;
      cfg.dummy_read_bits = 1;
      cfg.readable = false;   // SDO của TFT không nối → không đọc ngược được từ panel
      cfg.invert = false;     // màu bị âm bản (nền đen thành trắng)  → đổi true
      cfg.rgb_order = false;  // đỏ ↔ xanh dương bị đảo                → đổi true
      cfg.dlen_16bit = false;
      cfg.bus_shared = true;  // XPT2046 dùng chung SPI với TFT
      _panel.config(cfg);
    }
    {
      auto cfg = _light.config();
      cfg.pin_bl = 15;      // HIGH = sáng (cổng Q7 có R31 10k kéo xuống)
      cfg.invert = false;
      cfg.freq = 12000;
      cfg.pwm_channel = 7;
      _light.config(cfg);
      _panel.setLight(&_light);
    }
    {
      auto cfg = _touch.config();
      cfg.x_min = 300;  // giá trị thô gần đúng; sẽ được hiệu chuẩn ở lần chạy đầu
      cfg.x_max = 3900;
      cfg.y_min = 400;
      cfg.y_max = 3900;
      cfg.pin_int = 8;
      cfg.bus_shared = true;
      cfg.offset_rotation = 0;
      cfg.spi_host = SPI2_HOST;
      cfg.freq = 1000000;
      cfg.pin_sclk = 12;
      cfg.pin_mosi = 11;
      cfg.pin_miso = 13;
      cfg.pin_cs = 14;
      _touch.config(cfg);
      _panel.setTouch(&_touch);
    }
    setPanel(&_panel);
  }
};

static LGFX lcd;
static lgfx::LGFX_Sprite canvas(&lcd);  // bộ đệm 480x320 trong PSRAM
static bool useCanvas = false;
// Đối tượng giao diện (~43 KB, chủ yếu là lịch sử đồ thị) nằm ở PSRAM để chừa RAM trong cho WiFi/Bluetooth.
static ui::App* app = nullptr;
static ui::Data data;
static Preferences prefs;
static uint16_t calData[8];

// Đường dữ liệu ECU: transport (hiện là ECU mô phỏng) → [LoggingTransport] → SafetyTransport → EcuManager → EcuService.
// EcuService chạy trong MỘT luồng FreeRTOS riêng (g_ecuTask) để dò/đọc ECU không làm khựng giao diện; giao diện chỉ
// gọi post*() và latest() (có mutex).
// Nguồn ECU chọn được lúc chạy (trang "Kết nối ECU" → "Nguồn ECU"): 0 = mô phỏng, 1 = K-line thật (M2, chưa chạy trên xe).
static const size_t kLogBytes = 48 * 1024;           // bộ đệm vòng nhật ký thô (PSRAM nếu có)
static moto::SimEcuTransport g_sim;
static moto::KLineTransport g_kline;
static moto::SwitchTransport g_sw(g_sim, g_kline);
static volatile bool g_benchBusy = false;           // đang chạy tự kiểm bàn → không cho dò ECU thật
static uint8_t* g_logBuf = nullptr;
static moto::EcuService* g_svc = nullptr;
#if FEATURE_DEVLINK
static moto::dev::Tracer* g_trace = nullptr;   // luồng vết ECU cho DevLink (tắt cho tới khi công cụ đăng ký)
#endif
static SemaphoreHandle_t g_mtx = nullptr;
static bool g_ecuWanted = false;   // UI đã yêu cầu kết nối (và chưa tắt)
static volatile bool g_ecuHold = false;   // người dùng (web) hoặc lượt nạp qua mạng đã chủ động ngắt → không tự kết nối lại
static QueueHandle_t g_webCmds = nullptr;
static PowerButton g_pwrBtn(700, 40, false);   // nút chức năng: giữ 0,7 s = nhấn giữ
static PowerMonitor g_pm;
static PowerStatus g_ps;

static void mtxLock(void*) { xSemaphoreTake(g_mtx, portMAX_DELAY); }
static void mtxUnlock(void*) { xSemaphoreGive(g_mtx); }
static void ecuPace(void*) {
  // ECU mô phỏng chạy theo đồng hồ ảo (không ngủ thật) → ngủ chút mỗi khi có tiến độ để thấy được màn hình dò.
  if (g_sw.selected() == 0 && g_svc->manager().state() == moto::ES_PROBING) vTaskDelay(pdMS_TO_TICKS(45));
}

// ---- ghi nhật ký thô: chỉ ra Serial (V1.1: không ghi vào flash trong chip; lưu phiên đo là việc của thẻ SD) ----
static bool logBegin(void*, bool toFile) {
  if (toFile) return false;
  console().println("----- BEGIN MOTOECU RAWLOG -----");
  return true;
}
static void logLine(void*, const char* text) { console().println(text); }
static bool logEnd(void*) {
  console().println("----- END MOTOECU RAWLOG -----");
  return true;
}

// Tải ngầm bản cập nhật chỉ khi ECU không được dùng (không dò, không kết nối, không chạy kiểm bench).
static bool canBackgroundUpdate() { return !g_ecuWanted && !g_ecuHold && !g_benchBusy; }

// Cập nhật phần mềm (Cài đặt → Cập nhật): trạng thái sang giao diện, yêu cầu từ giao diện sang bộ cập nhật.
static void updateUiTick(uint32_t now) {
  for (uint8_t q = app->takeUpdReq(); q != ui::UQ_NONE; q = app->takeUpdReq()) moto::updatePost((moto::UpdReq)q);
  moto::updateTick(now);
  static uint32_t last = 0;
  if (now - last < 100) return;
  last = now;
  moto::UpdStatus st;
  moto::updateGet(st);
  ui::UpdInfo ui_;
  ui_.present = true;
  ui_.state = st.state; ui_.src = st.src; ui_.err = st.err; ui_.pct = st.pct;
  ui_.autoOn = st.autoOn; ui_.notice = st.notice;
  strlcpy(ui_.cur, st.cur, sizeof ui_.cur);
  strlcpy(ui_.next, st.next, sizeof ui_.next);
  app->feedUpd(ui_);
}

static void ecuTask(void*) {
  for (;;) {
    uint32_t ms = g_svc->step();
    vTaskDelay(pdMS_TO_TICKS(ms));
  }
}

static void startEcuService() {
  g_mtx = xSemaphoreCreateMutex();
  g_logBuf = (uint8_t*)ps_malloc(kLogBytes);
  size_t cap = kLogBytes;
  if (!g_logBuf) { cap = 12 * 1024; g_logBuf = (uint8_t*)malloc(cap); }
  g_svc = new moto::EcuService(g_sw, g_logBuf, g_logBuf ? cap : 0, "sim", true);
  g_svc->setBackendHook([](void*, uint8_t b) { g_sw.select(b); }, nullptr);   // chạy trong luồng ECU, ngay trước mỗi phiên
  g_svc->setLock(mtxLock, mtxUnlock, nullptr);
#if FEATURE_DEVLINK
  {
    const size_t tcap = 32 * 1024;
    uint8_t* tb = (uint8_t*)ps_malloc(tcap);
    if (tb) {
      g_trace = new moto::dev::Tracer(tb, tcap);
      g_svc->setTrace(g_trace);
    }
  }
#endif
  g_svc->setPace(ecuPace, nullptr);
  moto::LogIo io;
  io.begin = logBegin; io.line = logLine; io.end = logEnd;
  g_svc->setLogIo(io);
  // Lõi 1, trên loop(): WiFi/Bluetooth chạy ở lõi 0 nên không chen vào nhịp đo của K-line.
  xTaskCreatePinnedToCore(ecuTask, "ecu", 8192, nullptr, 3, nullptr, 1);
}

#ifdef HEADLESS
static void headlessKey(int c);   // định nghĩa phía dưới
#endif

#if FEATURE_KLINE_BENCH
// Tự kiểm bàn KLineTransport. Hai bước để tránh chạy nhầm khi K đang nối xe: gõ 'b' → đọc cảnh báo → gõ 'y' trong 15 s.
static uint32_t g_benchArmedAt = 0;
static bool g_calReq = false;   // phím 'c' trên console: hiệu chỉnh cảm ứng khi chưa chạm trúng nút trong giao diện
static void pollSerialCommands(const ui::LinkInfo& link) {
  for (int c; (c = moto::netReadKey()) >= 0;) {   // dòng web '{...}' và lệnh ':...' đã được lớp liên lạc tách riêng
    if (c == 'c') {
      g_calReq = true;
      console().println("[UI] hieu chinh cam ung: cham vao tam chu thap tren man hinh");
    } else if (c == 'b') {
      g_benchArmedAt = millis() ? millis() : 1;
      console().println("[BENCH] CANH BAO: chi chay khi day K KHONG noi vao xe, L9637D co 12 V. Go 'y' trong 15 s de chay, ky tu khac de huy.");
    } else if (c == 'y' && g_benchArmedAt && millis() - g_benchArmedAt < 15000) {
      g_benchArmedAt = 0;
      bool busy = link.present && !link.simulated &&
                  (link.state == ui::LS_PROBING || link.state == ui::LS_CONNECTED || link.state == ui::LS_LOST);
      if (busy) { console().println("[BENCH] tu choi: dang co phien ECU that. Bam Huy / bat DEMO truoc."); continue; }
      g_benchBusy = true;
      g_svc->postCancel();
      moto::klineBench(g_kline, console());
      g_kline.release();
      g_benchBusy = false;
    } else if (c != '\r' && c != '\n') {
      g_benchArmedAt = 0;
#ifdef HEADLESS
      headlessKey(c);
#endif
    }
  }
}
#endif

static bool g_sweepOnce = false;   // ":sweep" trên console: quét toàn bộ bảng đúng một lần (không lưu cấu hình)

static void requestConnect() {
  moto::ProbeConfig pc;
  pc.hintYear = app->cfg.hintYear;
  pc.sweepAll = app->cfg.techMode != 0 || g_sweepOnce;
  g_sweepOnce = false;
  uint8_t backend = app->cfg.realKline ? 1 : 0;
  if (backend == 1 && g_benchBusy) return;   // đang tự kiểm bàn trên cùng UART
  g_svc->postConnect(pc, backend);
  g_ecuWanted = true;
  g_ecuHold = false;
}

// Lệnh từ trang web: gọi từ luồng liên lạc nên chỉ xếp hàng, loop() mới thực hiện.
static void onWebCommand(moto::link::EcuCmd c) {
  uint8_t v = (uint8_t)c;
  xQueueSend(g_webCmds, &v, 0);
}
static void webCommandTick() {
  uint8_t v;
  while (xQueueReceive(g_webCmds, &v, 0) == pdTRUE) {
    switch ((moto::link::EcuCmd)v) {
      case moto::link::ECU_CONNECT_SIM:
      case moto::link::ECU_CONNECT_KLINE:
        if (g_ecuWanted) { g_svc->postDisconnect(); g_ecuWanted = false; }
        app->cfg.demo = 0;
        app->cfg.realKline = v == moto::link::ECU_CONNECT_KLINE ? 1 : 0;
        requestConnect();
        app->forceFull();
        break;
      case moto::link::ECU_DISCONNECT:
        g_svc->postDisconnect();
        g_ecuWanted = false;
        g_ecuHold = true;
        break;
      case moto::link::ECU_CANCEL: g_svc->postCancel(); break;
      case moto::link::ECU_DTC: g_svc->postRefreshDtc(); break;
    }
  }
}
// Giờ thật từ mạng (SNTP, múi giờ +7): chỉ khi người dùng bật "Hiển thị giờ" và WiFi nhà đã vào mạng (wifiState 3).
// Đã có giờ thật thì giữ (đồng hồ chip tự chạy tiếp), rớt WiFi cũng không mất.
static void syncWallClock(bool wifiUp) {
  static bool started = false;
  if (!app->cfg.showClock) return;
  if (wifiUp && !started) {
    configTime(7 * 3600, 0, "pool.ntp.org", "time.google.com");
    started = true;
  }
  if (!wifiUp) started = false;   // vào mạng lại thì xin giờ lại
  time_t t = time(nullptr);
  if (t > 1700000000) {
    struct tm tmv;
    localtime_r(&t, &tmv);
    app->feedWallClock(tmv.tm_hour * 60 + tmv.tm_min, tmv.tm_sec);
  }
}
// Trang "Thiết bị và kết nối" của màn hình: đọc trạng thái từ lớp liên lạc (nửa giây một lần) và áp dụng thay đổi người dùng bấm.
static void feedNetInfo(uint32_t now) {
  static uint32_t last = 0;
  static ui::NetInfo ni;
  if (last && now - last < 500) return;
  last = now;
  moto::NetStatus s;
  moto::netStatus(s);
  ni.clear();
  ni.present = true;
  ni.ble = s.ble;
  ni.devlink = s.devlink;
  ni.wifi = s.wifi;
  ni.usb = s.usb;
  ni.wifiState = s.wifiState;
  ni.clients = s.clients;
  ni.passSet = s.passSet;
  strlcpy(ni.name, s.name, sizeof ni.name);
  strlcpy(ni.key, s.key, sizeof ni.key);
  strlcpy(ni.ssid, s.ssid, sizeof ni.ssid);
  strlcpy(ni.ip, s.ip, sizeof ni.ip);
  strlcpy(ni.fw, kFwVersion, sizeof ni.fw);
  moto::netPairUrl(ni.pairUrl, sizeof ni.pairUrl);
  moto::netLocalUrl(ni.localUrl, sizeof ni.localUrl);
  moto::netWifiQr(ni.wifiQr, sizeof ni.wifiQr);
  ni.heap = ESP.getFreeHeap();
  ni.heapMin = ESP.getMinFreeHeap();
  ni.psram = ESP.getFreePsram();
  ni.psramTotal = ESP.getPsramSize();
  ni.uptime = now / 1000;
  app->feedNet(ni);
  syncWallClock(s.wifiState == 3);
}
static void netActionsTick() {
  ui::NetEdit e;
  if (app->takeNetApply(e)) {
    moto::NetChange c;
    memset(&c, 0, sizeof c);
    c.ble = e.ble; c.wifi = e.wifi; c.usb = e.usb; c.devlink = e.devlink;
    c.hasSsid = e.hasSsid; c.hasPass = e.hasPass;
    strlcpy(c.ssid, e.ssid, sizeof c.ssid);
    strlcpy(c.pass, e.pass, sizeof c.pass);
    // WiFi và DevLink áp dụng ngay; Bluetooth/USB thì lớp liên lạc tự khởi động lại. Dữ liệu không hợp lệ thì không đổi gì.
    if (moto::netApply(c) == moto::NA_INVALID) app->applyRejected();
  }
  if (app->takeNetNewKey()) moto::netNewKey();
  if (app->takeFactoryReset()) {
    // cấu hình giao diện (điều khoản và cam kết đã đồng ý nằm trong "cfg"); giữ "cal" (hiệu chuẩn cảm ứng là của phần cứng)
    prefs.begin("motoecu_ui", false);
    prefs.remove("cfg");
    prefs.remove("recsim");
    prefs.end();
    moto::netFactoryReset();
  }
}

// Sắp ghi firmware mới qua mạng: ngắt ECU trước.
static void onOtaStart() {
  g_ecuHold = true;
  g_svc->postCancel();
  g_svc->postDisconnect();
  g_ecuWanted = false;
}

// ------------------------------------------------------------------------------------------------
// Màn hình ghép nối: mã QR để điện thoại quét là vào trang (chứa mã ghép nối nên chỉ hiện khi bấm nút)
// ------------------------------------------------------------------------------------------------
static void qrPanel(const char* text, int x, int y, int w, const char* title) {
  lcd.qrcode(text, x, y, w, 1);
  lcd.setTextDatum(lgfx::textdatum_t::top_center);
  lcd.drawString(title, x + w / 2, y + w + 6);
}
// Giữ nút BOOT (SW2) 2 s khi máy đang chạy → bật/tắt WiFi do thiết bị phát.
static void bootButtonTick(uint32_t now) {
  static uint32_t since = 0;
  static bool fired = false;
  if (digitalRead(PIN_BTN_BOOT) != LOW) { since = 0; fired = false; return; }
  if (!since) since = now ? now : 1;
  else if (!fired && now - since >= 2000) { fired = true; moto::netToggleAp(); }
}

#ifdef HEADLESS
// Chế độ không màn hình (env "headless"): điều khiển và xem trạng thái qua Serial thay cho cảm ứng.
static void headlessKey(int c) {
  if (c == 'd') app->cfg.demo = 1;
  else if (c == 'm' || c == 'k') {
    if (g_ecuWanted) { g_svc->postDisconnect(); g_ecuWanted = false; }   // loop() sẽ tự kết nối lại với nguồn mới
    g_ecuHold = false;
    app->cfg.demo = 0;
    app->cfg.realKline = (c == 'k') ? 1 : 0;
  } else {
    console().println("[HEADLESS] d = DEMO | m = ECU mo phong | k = K-line that | b roi y = tu kiem K-line | :help = lenh ket noi");
    return;
  }
  console().printf("[HEADLESS] nguon: %s\n", app->cfg.demo ? "DEMO" : app->cfg.realKline ? "K-LINE THAT" : "ECU MO PHONG");
}
static void headlessReport(const ui::LinkInfo& link, uint32_t now) {
  // Mỗi lần bộ dò bắt đầu một lần thử mới (một xung đánh thức) thì in ngay một dòng có mốc thời gian: đếm xung và đo khoảng cách (T5).
  static uint8_t lastAttempt = 0xFF, lastStage = 0xFF;
  if (link.present && (link.attempt != lastAttempt || link.stage != lastStage)) {
    console().printf("[PROBE] t=%lu ms lan %u/%u giai doan=%u variant=%u timing=%u echo=%u\n", (unsigned long)now, link.attempt,
                  link.attemptMax, link.stage, link.wakeVariant, link.timing, link.echo);
    lastAttempt = link.attempt; lastStage = link.stage;
  }
  static uint32_t last = 0;
  if (now - last < 2000) return;
  last = now;
  console().printf("[HEADLESS] vbat=%.2f ext=%d demo=%d kline=%d state=%u stage=%u fail=%u rpm=%.0f ect=%.0f batt=%.1f layout=%s\n",
                g_ps.vbat, g_ps.inputPresent, app->cfg.demo, app->cfg.realKline, link.state, link.stage, link.fail,
                data.valid[ui::M_RPM] ? data.v[ui::M_RPM] : -1.0f, data.valid[ui::M_ECT] ? data.v[ui::M_ECT] : -1.0f,
                data.valid[ui::M_BATT] ? data.v[ui::M_BATT] : -1.0f, link.layoutId[0] ? link.layoutId : "-");
}
#endif

// ------------------------------------------------------------------------------------------------
// Tắt nguồn bằng nút SW1 (hoặc pin yếu)
// ------------------------------------------------------------------------------------------------
static void saveConfig();   // định nghĩa phía dưới
static void powerTick(uint32_t now) {
  // Bản này không bật/tắt bằng nút (cắm điện là chạy): SW1 là nút chức năng. Bấm nhanh / giữ 0,7 s → giao diện xử lý theo trang.
  PowerButton::Event e = g_pwrBtn.update(digitalRead(PIN_PWR_BTN) == LOW, now);
  if (e == PowerButton::SHORT_PRESS) app->buttonPress(false, now);
  else if (e == PowerButton::LONG_PRESS) app->buttonPress(true, now);
  static uint32_t lastPm = 0;
  if (now - lastPm < 2000) return;
  lastPm = now;
  g_ps = g_pm.read();
}

// ------------------------------------------------------------------------------------------------
// Lưu / nạp
// ------------------------------------------------------------------------------------------------
// ---- thẻ nhớ: mượn bus SPI (chung với màn hình và cảm ứng) rồi trả lại ----
// Chưa thử trên board thật. Mỗi khung hình chỉ mượn / trả một lần (storageFrameEnd ở cuối loop()).
static void sdBusEnter() {
  lcd.releaseBus();
  SPI.end();
  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI);
}
static void sdBusLeave() {
  SPI.end();
  lcd.initBus();
}
static bool loadRecSim() {
  prefs.begin("motoecu_ui", true);
  bool v = prefs.getBool("recsim", false);
  prefs.end();
  return v;
}
static void saveRecSim(bool on) {
  prefs.begin("motoecu_ui", false);
  prefs.putBool("recsim", on);
  prefs.end();
}

// Trang Lưu trữ trên màn hình: bản chụp gửi cho giao diện, và thao tác người dùng yêu cầu (chạy ở loop(), cùng luồng với màn hình).
static ui::StoreView g_stv;
static void storageUiTick() {
  if (!moto::storageStore()) return;
  ui::StoreReq sr;
  if (app->takeStoreReq(sr)) {
    if (sr.kind != ui::SQ_QUERY) moto::store::applyStoreReq(*moto::storageStore(), moto::storageRecorder(), sr, saveRecSim);
    moto::store::buildStoreView(*moto::storageStore(), moto::storageRecorder(), moto::storageOnSd(), sr, g_stv);
  }
  app->feedStore(g_stv);
}

static void loadConfig() {
  app->cfg.defaults();
  prefs.begin("motoecu_ui", true);
  if (prefs.getBytesLength("cfg") == sizeof(ui::Config)) prefs.getBytes("cfg", &app->cfg, sizeof(ui::Config));
  prefs.end();
  app->sanitize();
#ifdef HEADLESS
  app->cfg.demo = 1;   // không màn hình để nhấn BẮT ĐẦU: khởi động ở DEMO, đổi nguồn bằng phím d / m / k
#endif
}
static void saveConfig() {
  prefs.begin("motoecu_ui", false);
  prefs.putBytes("cfg", &app->cfg, sizeof(ui::Config));
  prefs.end();
}
// Hiệu chuẩn cảm ứng: khóa "cal2" (cách hiệu chuẩn mới, chấm cách mép). Khóa "cal" cũ (chấm đúng góc) bị bỏ vì lệch ở mép/góc.
// Hiệu chuẩn tính theo hướng gốc của tấm cảm ứng nên dùng chung cho cả hai chiều màn hình (thường / lật 180°).
static bool loadCalibration() {
  prefs.begin("motoecu_ui", true);
  bool ok = prefs.getBytesLength("cal2") == sizeof(calData);
  if (ok) prefs.getBytes("cal2", calData, sizeof(calData));
  prefs.end();
  return ok;
}
static void saveCalibration() {
  prefs.begin("motoecu_ui", false);
  prefs.putBytes("cal2", calData, sizeof(calData));
  prefs.end();
}

// Độ sáng 10..100 % → độ rộng xung PWM 6..255, theo đường cong gamma 2,2: mắt người cảm nhận độ sáng theo lôgarit nên PWM tuyến tính
// (cũ: 25..255) khiến thanh trượt gần như không có tác dụng (10 % xung vẫn trông ~40 % sáng). Q7 là MOSFET đóng/ngắt nên PWM 12 kHz dùng tốt.
static uint8_t brightnessDuty() {
  int b = app->cfg.brightness;
  if (b < 10) b = 10;
  if (b > 100) b = 100;
  float x = (float)(b - 10) / 90.0f;
  return (uint8_t)(6.5f + powf(x, 2.2f) * (255.0f - 6.5f));
}
static void applyBrightness() { lcd.setBrightness(brightnessDuty()); }
static bool g_blOn = false;   // đèn nền chỉ bật sau khi khung hình đầu tiên (màn chào) đã lên màn hình
// Bật đèn nền từ từ (khoảng 0,25 s) tới độ sáng đã chọn.
static void backlightFadeIn() {
  const uint8_t target = brightnessDuty();
  for (int i = 1; i <= 10; i++) {
    lcd.setBrightness((uint8_t)((int)target * i / 10));
    delay(25);
  }
  g_blOn = true;
}

// Hiệu chuẩn 4 điểm CÁCH MÉP kCalInset px rồi ngoại suy ra bốn góc. Thư viện chạm đúng góc màn hình: tấm điện trở kém chính xác
// ở sát mép và góc nên cả vùng gần mép bị lệch; chấm nằm trong vùng chạm đáng tin sẽ cho đường chuyển đổi chính xác hơn ở mọi nơi.
// Mỗi điểm đo 8 cặp mẫu ổn định (như thư viện). Làm trong hướng gốc của cảm ứng (rotation 0, dọc 320×480), nên màn hình hiện ngang tạm thời.
static const int kCalInset = 36;
static bool calibrateInset(uint16_t out[8]) {
  const uint32_t FG = TFT_WHITE, BG = TFT_BLACK;
  const int rot = lcd.getRotation();
  lcd.setRotation(0);
  const int w = lcd.width(), h = lcd.height();
  const int sx = w - 1 - 2 * kCalInset, sy = h - 1 - 2 * kCalInset;
  int32_t raw[4][2];
  bool ok = true;
  for (int i = 0; i < 4 && ok; i++) {
    int px = kCalInset + sx * ((i >> 1) & 1), py = kCalInset + sy * (i & 1);
    lcd.fillScreen(BG);
    lcd.setTextColor(FG, BG);
    lcd.setTextSize(1);
    lcd.setCursor(20, h / 2 - 8);
    lcd.print("Cham vao tam dau thap");
    lcd.drawCircle(px, py, 14, FG);
    lcd.drawFastHLine(px - 20, py, 41, FG);
    lcd.drawFastVLine(px, py - 20, 41, FG);
    delay(512);
    int32_t xs = 0, ys = 0;
    for (int j = 0; j < 8; j++) {
      lgfx::touch_point_t a, b;
      uint32_t t0 = millis();
      for (;;) {
        while (!lcd.getTouchRaw(&a)) delay(2);
        delay(10);
        if (lcd.getTouchRaw(&b) && abs(a.x - b.x) <= 20 && abs(a.y - b.y) <= 20) break;
        if (millis() - t0 > 60000) { ok = false; break; }   // 60 s không chạm: bỏ
      }
      if (!ok) break;
      xs += a.x + b.x;
      ys += a.y + b.y;
    }
    raw[i][0] = xs / 16;
    raw[i][1] = ys / 16;
    lgfx::touch_point_t tp;
    while (lcd.getTouchRaw(&tp)) delay(1);   // đợi nhấc tay
  }
  if (ok) {
    // ngoại suy song tuyến từ 4 điểm trong ra 4 góc: u,v ∈ {-a, 1+a}
    const float ax = (float)kCalInset / sx, ay = (float)kCalInset / sy;
    for (int i = 0; i < 4; i++) {
      float u = (i & 2) ? 1.0f + ax : -ax, v = (i & 1) ? 1.0f + ay : -ay;
      for (int k = 0; k < 2; k++) {
        float r = (1 - u) * (1 - v) * raw[0][k] + (1 - u) * v * raw[1][k] + u * (1 - v) * raw[2][k] + u * v * raw[3][k];
        out[i * 2 + k] = (uint16_t)(r < 0 ? 0 : (r > 65535 ? 65535 : r));
      }
    }
    // kiểm tra: hai cạnh phải cách nhau đủ xa theo ít nhất một trục thô (tránh chạm cùng một chỗ bốn lần)
    int dx = abs((int)out[4] - (int)out[0]) + abs((int)out[6] - (int)out[2]);
    int dy = abs((int)out[1] - (int)out[3]) + abs((int)out[5] - (int)out[7]);
    if (dx < 1000 && dy < 1000) ok = false;
  }
  lcd.setRotation(rot);
  return ok;
}
// "Bóng" = bản sao đúng nội dung đang hiện trên panel (PSRAM). Mỗi lần đẩy chỉ gửi những ô điểm ảnh khác bóng (diff_push.h),
// nên đổi một công tắc hay kéo thanh độ sáng chỉ tốn vài ms thay vì ~60 ms đẩy cả màn. Hết PSRAM thì tự về cách đẩy cả vùng như cũ.
static uint16_t* g_shadow = nullptr;
static bool g_shadowOk = false;   // false: nội dung panel không còn khớp bóng (vừa đổi chiều, hiệu chuẩn, khởi động) → đẩy trọn rồi chép lại
static int g_shadowW = 0, g_shadowH = 0;
static int g_syncRow = 0;          // bóng đang được chép lại lúc rảnh: đã xong tới hàng này
static void shadowInvalidate() { g_shadowOk = false; g_syncRow = 0; }
static bool shadowEnsure(int w, int h) {
  if (g_shadow && g_shadowW == w && g_shadowH == h) return true;
  if (g_shadow) { free(g_shadow); g_shadow = nullptr; }
  g_shadow = (uint16_t*)ps_malloc((size_t)w * h * 2);
  g_shadowW = w;
  g_shadowH = h;
  g_shadowOk = false;
  return g_shadow != nullptr;
}
// Đặt lại rotation theo giao diện; bộ đệm hình đổi kích thước 480x320 <-> 320x480
static void applyOrientation() {
  lcd.setRotation(app->lcdRotation());
  lcd.fillScreen(TFT_BLACK);
  shadowInvalidate();
  if (useCanvas) {
    if (canvas.width() != app->curW() || canvas.height() != app->curH()) {
      canvas.deleteSprite();
      canvas.setColorDepth(16);
      canvas.setPsram(true);
      useCanvas = (canvas.createSprite(app->curW(), app->curH()) != nullptr);
    }
    app->setTarget(useCanvas ? (lgfx::LovyanGFX*)&canvas : (lgfx::LovyanGFX*)&lcd);
  }
  app->forceFull();
}
static void runCalibration() {
  uint16_t cal[8];
  shadowInvalidate();   // màn hiệu chuẩn vẽ thẳng ra panel
  if (calibrateInset(cal)) {
    memcpy(calData, cal, sizeof(calData));
    saveCalibration();
    lcd.setTouchCalibrate(calData);
    console().println("[UI] hieu chinh cam ung: xong");
  } else {
    console().println("[UI] hieu chinh cam ung: that bai, giu gia tri cu");
  }
}

// ------------------------------------------------------------------------------------------------
// Đẩy khung hình ra màn hình
// ------------------------------------------------------------------------------------------------
// Bóng hết khớp sau khi đẩy thẳng cả trang (chuyển trang): chép lại lúc rảnh, mỗi khung rảnh một khúc nhỏ (~4 ms) để không chặn cảm ứng.
// Có khung vẽ mới chen vào lúc đang chép thì làm lại từ đầu (panel đã đổi).
static void shadowIdleSync() {
  if (g_shadowOk || !useCanvas) return;
  const int W = canvas.width(), H = canvas.height();
  const uint16_t* cur = (const uint16_t*)canvas.getBuffer();
  if (!cur || !shadowEnsure(W, H)) return;
  constexpr int kRows = 40;
  const int n = (H - g_syncRow < kRows) ? (H - g_syncRow) : kRows;
  memcpy(g_shadow + (size_t)g_syncRow * W, cur + (size_t)g_syncRow * W, (size_t)n * W * 2);
  g_syncRow += n;
  if (g_syncRow >= H) { g_shadowOk = true; g_syncRow = 0; }
}

static void pushDirty() {
  if (!useCanvas) return;  // vẽ thẳng ra panel rồi, không cần đẩy
  if (app->dirtyCount() == 0) { shadowIdleSync(); return; }   // không có gì đổi: khỏi khóa bus SPI, tranh thủ chép lại bóng
  const int W = canvas.width(), H = canvas.height();
  const uint16_t* cur = (const uint16_t*)canvas.getBuffer();
  const bool haveShadow = cur && shadowEnsure(W, H);
  const uint32_t pt0 = micros();
  uint32_t pushedPx = 0;
  bool bigPush = false;
  lcd.startWrite();
  for (int i = 0; i < app->dirtyCount(); i++) {
    ui::Rect r = app->dirty(i);
    if (r.x < 0) { r.w += r.x; r.x = 0; }
    if (r.y < 0) { r.h += r.y; r.y = 0; }
    if (r.x + r.w > W) r.w = W - r.x;
    if (r.y + r.h > H) r.h = H - r.y;
    if (r.w <= 0 || r.h <= 0) continue;
    ui::DPRect parts[24];
    int n = 1;
    parts[0] = {r.x, r.y, r.w, r.h};
    if (haveShadow && !g_shadowOk) g_syncRow = 0;   // panel sắp đổi trong lúc bóng chưa chép xong → chép lại từ đầu
    if (haveShadow && g_shadowOk && (long)r.w * r.h * 4 >= (long)W * H) {   // vùng lớn (vẽ lại cả trang)
      if (ui::dpChangedPercent(cur, g_shadow, W, parts[0]) >= 60) {
        g_shadowOk = false;   // gần như đổi hết (chuyển trang): đẩy thẳng, khỏi so và chép bóng; bóng chép lại lúc rảnh
        g_syncRow = 0;
      } else {
        n = ui::dpDiff(cur, g_shadow, W, parts[0], parts, 24);   // chỉ đẩy phần thật sự đổi
      }
    }
    for (int k = 0; k < n; k++) {
      lcd.setClipRect(parts[k].x, parts[k].y, parts[k].w, parts[k].h);
      canvas.pushSprite(&lcd, 0, 0);
      pushedPx += (uint32_t)parts[k].w * parts[k].h;
      if (haveShadow && g_shadowOk) ui::dpCommit(cur, g_shadow, W, parts[k]);
    }
  }
  lcd.clearClipRect();
  lcd.endWrite();
  bigPush = pushedPx * 4 >= (uint32_t)W * H;
  const uint32_t pdt = micros() - pt0;
  dev::Perf& pf = dev::perf();
  pf.pushUs += pdt;
  if (pdt > pf.pushMax) pf.pushMax = pdt;
  pf.bytes += pushedPx * 2;
  if (bigPush) pf.full++;
}

// Đèn nền tắt ngay khi mã chương trình bắt đầu chạy (trước cả khởi tạo PSRAM và Arduino): chân G15 lúc mới cấp điện để hở.
__attribute__((constructor)) static void earlyBacklightOff() {
  gpio_set_direction((gpio_num_t)PIN_TFT_BL, GPIO_MODE_OUTPUT);
  gpio_set_level((gpio_num_t)PIN_TFT_BL, 0);
}

// ------------------------------------------------------------------------------------------------
void setup() {
  // Giữ nguồn 3,3 V: G37 → Q14 kéo G-P xuống (chốt nguồn mềm, theo sơ đồ 12/12). Phải là việc ĐẦU TIÊN, trước khi người dùng nhả SW1,
  // nếu không nhả nút là mất 3,3 V và ESP32 reset. [CẦN KIỂM trên board: mức cao = giữ nguồn]
  pinMode(PIN_PWR_HOLD, OUTPUT);
  digitalWrite(PIN_PWR_HOLD, HIGH);
  pinMode(PIN_TFT_BL, OUTPUT);   // đèn nền TẮT ngay từ đầu (màn hình chưa khởi tạo thì chỉ hiện trắng); bật sau khung hình đầu tiên
  digitalWrite(PIN_TFT_BL, LOW);
  moto::devBootCheck();          // firmware nạp qua mạng mà khởi động lỗi liên tục → tự quay về bản trước
  moto::netConsoleBegin();
  pinMode(PIN_BTN_BOOT, INPUT_PULLUP);
  pinMode(PIN_PWR_BTN, INPUT);   // SW1 (R30 10k lên 3V3 ngoài): LOW = đang nhấn
  g_pm.begin();
  pinMode(9, OUTPUT);   // SD CS: giữ ở mức cao để thẻ SD không chiếm đường MISO dùng chung với cảm ứng
  digitalWrite(9, HIGH);
  lcd.init();
  lcd.setRotation(1);  // nằm ngang 480x320. Nếu hình bị lộn 180°: đổi 1 → 3 (và hiệu chuẩn lại cảm ứng)
  lcd.setBrightness(0);
  lcd.fillScreen(TFT_BLACK);

  void* mem = ps_malloc(sizeof(ui::App));
  if (!mem) mem = malloc(sizeof(ui::App));
  memset(mem, 0, sizeof(ui::App));   // như biến tĩnh: mọi trường bắt đầu từ 0 trước khi khởi tạo
  app = new (mem) ui::App();
  loadConfig();
  app->initOrient();
  lcd.setRotation(app->lcdRotation());   // hướng đã chọn ở Cài đặt → Màn hình (ngang/dọc, lật 180°)
  // đèn nền vẫn tắt: bật trong loop() sau khi màn chào đã vẽ (không còn cảnh màn đen sáng lên rất lâu trước khi có hình)

  {
    moto::StorageInit si = {sdBusEnter, sdBusLeave, saveRecSim, kFwVersion, kDecoderVer, loadRecSim()};
    moto::storageBegin(si);
  }
  {
    moto::UpdHooks uh = {onOtaStart, sdBusEnter, sdBusLeave, kFwVersion, canBackgroundUpdate};
    moto::updateInit(uh);
  }
  g_stv.present = moto::storageStore() != nullptr;   // chưa đọc lần nào: giao diện hiện "đang đọc"
  startEcuService();
  if (moto::storageRecorder()) g_svc->setChatHook(&moto::store::Recorder::hook, moto::storageRecorder());
  // Liên lạc khởi động TRƯỚC hiệu chuẩn cảm ứng: kể cả khi giao diện kẹt, vẫn nạp lại được qua mạng.
  g_webCmds = xQueueCreate(6, 1);
  moto::NetHooks nh = {g_svc, onWebCommand, kFwVersion, moto::storageSubmit, moto::storagePoll};
  moto::netBegin(nh);
#if FEATURE_DEVLINK
  moto::DevHooks dh = {onOtaStart, kFwVersion, moto::usbNetIp() != 0, g_trace, moto::storageRecorder() ? moto::storageDevSubmit : nullptr, moto::storageDevPoll};
#else
  moto::DevHooks dh = {onOtaStart, kFwVersion, moto::usbNetIp() != 0};
#endif
  moto::devlinkStart(dh);

#ifndef HEADLESS
  if (loadCalibration()) {
    lcd.setTouchCalibrate(calData);
  } else {
    // Chưa có hiệu chỉnh: KHÔNG chờ chạm ở đây. Chờ ở đây từng treo cả board (web, DevLink, K-line) khi màn hình không cắm/hỏng.
    // Cảm ứng dùng giá trị mặc định của driver; hiệu chỉnh lại bằng mục hiệu chỉnh trong giao diện (runCalibration, gọi từ loop()).
    console().println("[UI] chua co hieu chinh cam ung: bo qua, dung gia tri mac dinh");
  }
#endif

  canvas.setColorDepth(16);
  canvas.setPsram(true);
  useCanvas = (canvas.createSprite(app->curW(), app->curH()) != nullptr);
  console().printf("[UI] back-buffer PSRAM: %s (PSRAM free %u)\n", useCanvas ? "OK" : "KHONG CO -> ve thang",
                (unsigned)ESP.getFreePsram());
  app->begin(useCanvas ? (lgfx::LovyanGFX*)&canvas : (lgfx::LovyanGFX*)&lcd, millis());
}

void loop() {
  static uint32_t lastFrame = 0;
  static bool down = false;
  static int lx = 0, ly = 0;
  uint32_t now = millis();
  {
    static uint32_t lastLoop = 0;
    if (lastLoop) {
      const uint32_t gap = now - lastLoop;
      dev::Perf& pf = dev::perf();
      if (gap > pf.loopGapMax) pf.loopGapMax = gap;
      if (down && gap > pf.touchGapMax) pf.touchGapMax = gap;
    }
    lastLoop = now;
  }

  // --- cảm ứng ---
  int32_t tx = 0, ty = 0;
#ifdef HEADLESS
  bool t = false;   // không có tấm cảm ứng: chân hở có thể tạo chạm giả
#else
  bool t = lcd.getTouch(&tx, &ty);
  {
    // Lọc chạm: tấm điện trở trả tọa độ chưa ổn ở vài mẫu đầu lúc đặt tay (vọt ra khỏi nút) và có thể mất mẫu giữa chừng.
    // Chỉ coi là chạm khi 3 mẫu liên tiếp gần nhau (vị trí = trung vị), và chỉ coi là nhả khi mất 3 mẫu liên tiếp.
    static int hx[3], hy[3], hn = 0, miss = 0;
    static bool held = false;
    static int fx = 0, fy = 0;
    if (t) {
      miss = 0;
      if (hn < 3) { hx[hn] = tx; hy[hn] = ty; hn++; }
      else { hx[0] = hx[1]; hx[1] = hx[2]; hx[2] = tx; hy[0] = hy[1]; hy[1] = hy[2]; hy[2] = ty; }
      if (hn >= 3) {
        auto med = [](int a, int b, int c) { return a > b ? (b > c ? b : (a > c ? c : a)) : (a > c ? a : (b > c ? c : b)); };
        auto spread = [](int a, int b, int c) { int lo = a < b ? (a < c ? a : c) : (b < c ? b : c); int hi = a > b ? (a > c ? a : c) : (b > c ? b : c); return hi - lo; };
        if (held || (spread(hx[0], hx[1], hx[2]) <= 24 && spread(hy[0], hy[1], hy[2]) <= 24)) {
          held = true;
          fx = med(hx[0], hx[1], hx[2]);
          fy = med(hy[0], hy[1], hy[2]);
        }
      }
    } else if (++miss >= 3) {
      miss = 3;
      hn = 0;
      held = false;
    }
    t = held;
    tx = fx;
    ty = fy;
  }
#endif
  if (t) { lx = tx; ly = ty; }
  down = t;
  app->touch(down, lx, ly, now);
  powerTick(now);
  bootButtonTick(now);
  webCommandTick();
  if (moto::netTakeSweepRequest()) {
    g_sweepOnce = true;
    if (g_ecuWanted) { g_svc->postDisconnect(); g_ecuWanted = false; }
    requestConnect();
  }
  moto::devHealthTick();

  if (now - lastFrame < 20) { delay(1); return; }  // ~50 khung/s tối đa
  lastFrame = now;

  // --- dữ liệu ---
  static ui::LinkInfo link;
  if (app->cfg.demo) {
    if (g_ecuWanted) { g_svc->postDisconnect(); g_ecuWanted = false; }   // bật DEMO → bỏ phiên ECU
    g_ecuHold = false;
    ui::demoFill(data, now / 1000.0f);
    link.clear();                                                       // present=false: trang Kết nối hiện "chưa kết nối"
  } else {
#ifdef HEADLESS
    if (!g_ecuWanted && !g_ecuHold) requestConnect();                   // không có nút BẮT ĐẦU: phím m / k tự dò
#endif
    // Có màn hình: chỉ dò khi người dùng nhấn BẮT ĐẦU (LR_CONNECT) hoặc ra lệnh từ trang web.
    g_svc->latest(data, link);
  }
#if FEATURE_KLINE_BENCH
  pollSerialCommands(link);
#endif
#ifdef HEADLESS
  headlessReport(link, now);
#endif
  if (moto::storageRecorder()) {
    moto::storageRecorder()->setContext(app->cfg.hintYear, app->cfg.realKline != 0);
    moto::storageRecorder()->tick(now, link, data, 0);   // 0 = không biết (g_ps.vbat là pin trong máy, không phải ắc quy xe)
  }
  moto::storageLoopTick();
  storageUiTick();
  app->feed(data);
  app->feedLink(link);
  feedNetInfo(now);
  app->tick(now);

  // --- yêu cầu từ trang Kết nối ECU ---
  for (ui::App::LinkReq r = app->takeLinkRequest(); r != ui::App::LR_NONE; r = app->takeLinkRequest()) {
    switch (r) {
      case ui::App::LR_CONNECT: requestConnect(); break;
      case ui::App::LR_CANCEL: g_svc->postCancel(); break;
      case ui::App::LR_DISCONNECT:
        g_svc->postDisconnect();
        g_ecuWanted = false;
        g_ecuHold = true;
        break;
      case ui::App::LR_REFRESH_DTC: g_svc->postRefreshDtc(); break;
      case ui::App::LR_CAL_START: g_svc->postCalibration(true); break;
      case ui::App::LR_CAL_STOP: g_svc->postCalibration(false); break;
      case ui::App::LR_LOG_SAVE: g_svc->postLog(true); break;
      case ui::App::LR_LOG_DUMP: g_svc->postLog(false); break;
      default: break;
    }
  }
  netActionsTick();
  switch (g_svc->takeLogResult()) {
    case moto::LOGR_SAVED: app->setLinkToast(ui::App::TOAST_LOG_SAVED); break;
    case moto::LOGR_FAILED: app->setLinkToast(ui::App::TOAST_LOG_FAIL); break;
    case moto::LOGR_DUMPED: app->setLinkToast(ui::App::TOAST_LOG_SENT); break;
    default: break;
  }

  // --- yêu cầu khác từ giao diện ---
  if (app->takeBrightnessChanged()) applyBrightness();
  if (app->takeCalibrateRequest() || g_calReq) {
    g_calReq = false;
    runCalibration();
    app->forceFull();
  }
  // đổi chiều màn hình (Cài đặt → Màn hình → Xoay / Hướng, hoặc sang trang chỉ có bản ngang): đặt lại rotation + bộ đệm hình;
  // cảm ứng tự theo vì hiệu chuẩn tính ở hướng gốc
  if (app->takeRotChanged() | app->syncOrient()) applyOrientation();
  if (app->takeSaveRequest(now)) saveConfig();

  moto::storageFrameEnd();        // trả bus SPI cho màn hình trước khi vẽ
  updateUiTick(now);              // cập nhật phần mềm: đưa trạng thái cho giao diện, nhận yêu cầu, chạy bước SD

  // --- vẽ ---
  const uint32_t rt0 = micros();
  app->render();
  const uint32_t rdt = micros() - rt0;
  if (app->dirtyCount() > 0) {
    dev::Perf& pf = dev::perf();
    pf.frames++;
    pf.renderUs += rdt;
    if (rdt > pf.renderMax) pf.renderMax = rdt;
  }
  pushDirty();
  if (!g_blOn && app->dirtyCount() > 0) backlightFadeIn();
}
