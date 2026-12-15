/*
  MotoECU - firmware chính: đọc ECU xe máy Honda qua K-line, hiển thị ECU MONITOR trên TFT 3.5" cảm ứng.

  Kiến trúc (một chiều, xem docs/04_kien_truc_firmware.md):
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
#include <Arduino.h>
#include <Preferences.h>
#include <LittleFS.h>

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#include "src/config/board_pins.h"
#include "src/ui/ui.h"
#include "src/services/ecu_service.h"
#include "src/transport/sim_ecu_transport.h"
#include "src/transport/kline_transport.h"
#include "src/transport/switch_transport.h"
#include "src/transport/kline_bench.h"
#include "src/services/power_button.h"
#include "src/services/power_monitor.h"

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
static ui::App app;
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
static SemaphoreHandle_t g_mtx = nullptr;
static bool g_fsOk = false;
static bool g_ecuWanted = false;   // UI đã yêu cầu kết nối (và chưa tắt)
static PowerButton g_pwrBtn(1500);   // giữ SW1 1,5 s rồi nhả → tắt nguồn
static PowerMonitor g_pm;
static PowerStatus g_ps;
static uint8_t g_lowBatCount = 0;

static void mtxLock(void*) { xSemaphoreTake(g_mtx, portMAX_DELAY); }
static void mtxUnlock(void*) { xSemaphoreGive(g_mtx); }
static void ecuPace(void*) {
  // ECU mô phỏng chạy theo đồng hồ ảo (không ngủ thật) → ngủ chút mỗi khi có tiến độ để thấy được màn hình dò.
  if (g_sw.selected() == 0 && g_svc->manager().state() == moto::ES_PROBING) vTaskDelay(pdMS_TO_TICKS(45));
}

// ---- ghi nhật ký thô: LittleFS (/rawlog.txt, giữ thêm bản trước) hoặc Serial ----
static File g_logFile;
static bool g_logToFile = false, g_logErr = false;
static bool logBegin(void*, bool toFile) {
  g_logToFile = toFile;
  g_logErr = false;
  if (!toFile) { Serial.println("----- BEGIN MOTOECU RAWLOG -----"); return true; }
  if (!g_fsOk) return false;
  if (LittleFS.exists("/rawlog.txt")) {
    LittleFS.remove("/rawlog_prev.txt");
    LittleFS.rename("/rawlog.txt", "/rawlog_prev.txt");
  }
  g_logFile = LittleFS.open("/rawlog.txt", "w");
  return (bool)g_logFile;
}
static void logLine(void*, const char* text) {
  if (g_logToFile) { if (g_logFile.println(text) == 0) g_logErr = true; }
  else Serial.println(text);
}
static bool logEnd(void*) {
  if (!g_logToFile) { Serial.println("----- END MOTOECU RAWLOG -----"); return true; }
  g_logFile.close();
  return !g_logErr;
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
  g_svc->setPace(ecuPace, nullptr);
  moto::LogIo io;
  io.begin = logBegin; io.line = logLine; io.end = logEnd;
  g_svc->setLogIo(io);
  xTaskCreatePinnedToCore(ecuTask, "ecu", 8192, nullptr, 2, nullptr, 0);   // lõi 0; UI chạy ở lõi 1
}

#ifdef HEADLESS
static void headlessKey(int c);   // định nghĩa phía dưới
#endif

#if FEATURE_KLINE_BENCH
// Tự kiểm bàn KLineTransport (docs/06 mục 4). Hai bước để tránh chạy nhầm khi K đang nối xe: gõ 'b' → đọc cảnh báo → gõ 'y' trong 15 s.
static uint32_t g_benchArmedAt = 0;
static void pollSerialCommands(const ui::LinkInfo& link) {
  while (Serial.available()) {
    int c = Serial.read();
    if (c == 'b') {
      g_benchArmedAt = millis() ? millis() : 1;
      Serial.println("[BENCH] CANH BAO: chi chay khi day K KHONG noi vao xe, L9637D co 12 V. Go 'y' trong 15 s de chay, ky tu khac de huy.");
    } else if (c == 'y' && g_benchArmedAt && millis() - g_benchArmedAt < 15000) {
      g_benchArmedAt = 0;
      bool busy = link.present && !link.simulated &&
                  (link.state == ui::LS_PROBING || link.state == ui::LS_CONNECTED || link.state == ui::LS_LOST);
      if (busy) { Serial.println("[BENCH] tu choi: dang co phien ECU that. Bam Huy / bat DEMO truoc."); continue; }
      g_benchBusy = true;
      g_svc->postCancel();
      moto::klineBench(g_kline, Serial);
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

static void requestConnect() {
  moto::ProbeConfig pc;
  pc.hintYear = app.cfg.hintYear;
  pc.sweepAll = app.cfg.techMode != 0;
  uint8_t backend = app.cfg.realKline ? 1 : 0;
  if (backend == 1 && g_benchBusy) return;   // đang tự kiểm bàn trên cùng UART
  g_svc->postConnect(pc, backend);
  g_ecuWanted = true;
}

#ifdef HEADLESS
// Chế độ không màn hình (env "headless"): điều khiển và xem trạng thái qua Serial thay cho cảm ứng.
static void headlessKey(int c) {
  if (c == 'd') app.cfg.demo = 1;
  else if (c == 'm' || c == 'k') {
    if (g_ecuWanted) { g_svc->postDisconnect(); g_ecuWanted = false; }   // loop() sẽ tự kết nối lại với nguồn mới
    app.cfg.demo = 0;
    app.cfg.realKline = (c == 'k') ? 1 : 0;
  } else {
    Serial.println("[HEADLESS] d = DEMO | m = ECU mo phong | k = K-line that | b roi y = tu kiem K-line");
    return;
  }
  Serial.printf("[HEADLESS] nguon: %s\n", app.cfg.demo ? "DEMO" : app.cfg.realKline ? "K-LINE THAT" : "ECU MO PHONG");
}
static void headlessReport(const ui::LinkInfo& link, uint32_t now) {
  static uint32_t last = 0;
  if (now - last < 2000) return;
  last = now;
  Serial.printf("[HEADLESS] vbat=%.2f ext=%d demo=%d kline=%d state=%u stage=%u fail=%u rpm=%.0f ect=%.0f batt=%.1f layout=%s\n",
                g_ps.vbat, g_ps.inputPresent, app.cfg.demo, app.cfg.realKline, link.state, link.stage, link.fail,
                data.valid[ui::M_RPM] ? data.v[ui::M_RPM] : -1.0f, data.valid[ui::M_ECT] ? data.v[ui::M_ECT] : -1.0f,
                data.valid[ui::M_BATT] ? data.v[ui::M_BATT] : -1.0f, link.layoutId[0] ? link.layoutId : "-");
}
#endif

// ------------------------------------------------------------------------------------------------
// Tắt nguồn bằng nút SW1 (hoặc pin yếu)
// ------------------------------------------------------------------------------------------------
static void saveConfig();   // định nghĩa phía dưới
static void powerOff(const char* why) {
  Serial.printf("[PWR] tat nguon (%s)\n", why);
  if (g_svc) g_svc->postDisconnect();
  saveConfig();
  lcd.setBrightness(0);
  Serial.flush();
  delay(100);
  digitalWrite(PIN_PWR_HOLD, LOW);   // nhả G37: Q14 tắt → Q4 tắt → bộ hạ áp 3,3 V mất EN
  delay(4000);                        // C13/R19 xả EN trong ~1 s; còn sống sau 4 s = có đường giữ nguồn khác
  digitalWrite(PIN_PWR_HOLD, HIGH);
  g_pwrBtn.reset();
  g_lowBatCount = 0;
  Serial.println("[PWR] VAN CON NGUON sau 4 s: kiem tra nut SW1 co bi ket, hoac nguon vao giu bo han ha ap");
}
static void powerTick(uint32_t now) {
  PowerButton::Event e = g_pwrBtn.update(digitalRead(PIN_PWR_BTN) == LOW, now);
  if (e == PowerButton::LONG_PRESS) Serial.println("[PWR] da giu du lau: nha nut SW1 de tat nguon");
  else if (e == PowerButton::SHUTDOWN) powerOff("nut SW1");
  static uint32_t lastPm = 0;
  if (now - lastPm < 2000) return;
  lastPm = now;
  g_ps = g_pm.read();
  g_lowBatCount = g_ps.shutdownNow ? (uint8_t)(g_lowBatCount + 1) : 0;
  if (g_lowBatCount >= 5) powerOff("pin yeu");   // ~10 s liên tục ≤ 3,20 V khi không có nguồn ngoài
}

// ------------------------------------------------------------------------------------------------
// Lưu / nạp
// ------------------------------------------------------------------------------------------------
static void loadConfig() {
  app.cfg.defaults();
  prefs.begin("motoecu_ui", true);
  if (prefs.getBytesLength("cfg") == sizeof(ui::Config)) prefs.getBytes("cfg", &app.cfg, sizeof(ui::Config));
  prefs.end();
  app.sanitize();
}
static void saveConfig() {
  prefs.begin("motoecu_ui", false);
  prefs.putBytes("cfg", &app.cfg, sizeof(ui::Config));
  prefs.end();
}
static bool loadCalibration() {
  prefs.begin("motoecu_ui", true);
  bool ok = prefs.getBytesLength("cal") == sizeof(calData);
  if (ok) prefs.getBytes("cal", calData, sizeof(calData));
  prefs.end();
  return ok;
}
static void saveCalibration() {
  prefs.begin("motoecu_ui", false);
  prefs.putBytes("cal", calData, sizeof(calData));
  prefs.end();
}

static void applyBrightness() {
  // 10..100 % → 25..255. Q7 là MOSFET đóng/ngắt nên PWM 12 kHz điều chỉnh độ sáng bình thường.
  lcd.setBrightness((uint8_t)(25 + (app.cfg.brightness - 10) * 230 / 90));
}

static void runCalibration() {
  lcd.fillScreen(TFT_BLACK);
  lcd.setTextSize(1);
  lcd.setTextColor(TFT_WHITE, TFT_BLACK);
  lcd.setCursor(60, 150);
  lcd.print("Cham vao tam chu thap tren man hinh");
  lcd.calibrateTouch(calData, (uint32_t)TFT_WHITE, (uint32_t)TFT_BLACK, 15);
  saveCalibration();
  lcd.setTouchCalibrate(calData);
}

// ------------------------------------------------------------------------------------------------
// Đẩy khung hình ra màn hình
// ------------------------------------------------------------------------------------------------
static void pushDirty() {
  if (!useCanvas) return;  // vẽ thẳng ra panel rồi, không cần đẩy
  lcd.startWrite();
  for (int i = 0; i < app.dirtyCount(); i++) {
    ui::Rect r = app.dirty(i);
    lcd.setClipRect(r.x, r.y, r.w, r.h);
    canvas.pushSprite(&lcd, 0, 0);
  }
  lcd.clearClipRect();
  lcd.endWrite();
}

// ------------------------------------------------------------------------------------------------
void setup() {
  // Giữ nguồn 3,3 V: G37 → Q14 kéo G-P xuống (chốt nguồn mềm, theo sơ đồ 12/12). Phải là việc ĐẦU TIÊN, trước khi người dùng nhả SW1,
  // nếu không nhả nút là mất 3,3 V và ESP32 reset. [CẦN KIỂM trên board: mức cao = giữ nguồn]
  pinMode(PIN_PWR_HOLD, OUTPUT);
  digitalWrite(PIN_PWR_HOLD, HIGH);
  Serial.begin(115200);
  pinMode(PIN_PWR_BTN, INPUT);   // SW1 (R30 10k lên 3V3 ngoài): LOW = đang nhấn
  g_pm.begin();
  pinMode(9, OUTPUT);   // SD CS: giữ ở mức cao để thẻ SD không chiếm đường MISO dùng chung với cảm ứng
  digitalWrite(9, HIGH);
  lcd.init();
  lcd.setRotation(1);  // nằm ngang 480x320. Nếu hình bị lộn 180°: đổi 1 → 3 (và hiệu chuẩn lại cảm ứng)
  lcd.setBrightness(0);
  lcd.fillScreen(TFT_BLACK);

  loadConfig();
  applyBrightness();

#ifndef HEADLESS
  if (loadCalibration()) {
    lcd.setTouchCalibrate(calData);
  } else {
    runCalibration();  // lần chạy đầu
  }
#endif

  canvas.setColorDepth(16);
  canvas.setPsram(true);
  useCanvas = (canvas.createSprite(ui::SCR_W, ui::SCR_H) != nullptr);
  Serial.printf("[UI] back-buffer PSRAM: %s (PSRAM free %u)\n", useCanvas ? "OK" : "KHONG CO -> ve thang",
                (unsigned)ESP.getFreePsram());
  app.begin(useCanvas ? (lgfx::LovyanGFX*)&canvas : (lgfx::LovyanGFX*)&lcd, millis());

  g_fsOk = LittleFS.begin(true);   // true = tự định dạng lần đầu; dùng cho nhật ký thô
  Serial.printf("[FS] LittleFS: %s\n", g_fsOk ? "OK" : "LOI (khong luu duoc log vao flash)");
  startEcuService();
}

void loop() {
  static uint32_t lastFrame = 0;
  static bool down = false;
  static int lx = 0, ly = 0;
  uint32_t now = millis();

  // --- cảm ứng ---
  int32_t tx = 0, ty = 0;
#ifdef HEADLESS
  bool t = false;   // không có tấm cảm ứng: chân hở có thể tạo chạm giả
#else
  bool t = lcd.getTouch(&tx, &ty);
#endif
  if (t) { lx = tx; ly = ty; }
  down = t;
  app.touch(down, lx, ly, now);
  powerTick(now);

  if (now - lastFrame < 20) return;  // ~50 khung/s tối đa
  lastFrame = now;

  // --- dữ liệu ---
  static ui::LinkInfo link;
  if (app.cfg.demo) {
    if (g_ecuWanted) { g_svc->postDisconnect(); g_ecuWanted = false; }   // bật DEMO → bỏ phiên ECU
    ui::demoFill(data, now / 1000.0f);
    link.clear();                                                       // present=false: trang Kết nối hiện "chưa kết nối"
  } else {
    if (!g_ecuWanted) requestConnect();                                 // tắt DEMO → tự dò ECU một lần
    g_svc->latest(data, link);
  }
#if FEATURE_KLINE_BENCH
  pollSerialCommands(link);
#endif
#ifdef HEADLESS
  headlessReport(link, now);
#endif
  app.feed(data);
  app.feedLink(link);
  app.tick(now);

  // --- yêu cầu từ trang Kết nối ECU ---
  for (ui::App::LinkReq r = app.takeLinkRequest(); r != ui::App::LR_NONE; r = app.takeLinkRequest()) {
    switch (r) {
      case ui::App::LR_CONNECT: requestConnect(); break;
      case ui::App::LR_CANCEL: g_svc->postCancel(); break;
      case ui::App::LR_REFRESH_DTC: g_svc->postRefreshDtc(); break;
      case ui::App::LR_CAL_START: g_svc->postCalibration(true); break;
      case ui::App::LR_CAL_STOP: g_svc->postCalibration(false); break;
      case ui::App::LR_LOG_SAVE: g_svc->postLog(true); break;
      case ui::App::LR_LOG_DUMP: g_svc->postLog(false); break;
      default: break;
    }
  }
  switch (g_svc->takeLogResult()) {
    case moto::LOGR_SAVED: app.setLinkToast(ui::App::TOAST_LOG_SAVED); break;
    case moto::LOGR_FAILED: app.setLinkToast(ui::App::TOAST_LOG_FAIL); break;
    case moto::LOGR_DUMPED: app.setLinkToast(ui::App::TOAST_LOG_SENT); break;
    default: break;
  }

  // --- yêu cầu khác từ giao diện ---
  if (app.takeBrightnessChanged()) applyBrightness();
  if (app.takeCalibrateRequest()) {
    runCalibration();
    app.forceFull();
  }
  if (app.takeSaveRequest(now)) saveConfig();

  // --- vẽ ---
  app.render();
  pushDirty();
}
