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

  TRẠNG THÁI: M0+M1. Nguồn dữ liệu khi tắt DEMO là ECU MÔ PHỎNG trong chip (SimEcuTransport), chưa phải xe thật:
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

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#include "src/ui/ui.h"
#include "src/core/ecu_manager.h"
#include "src/core/ui_adapter.h"
#include "src/transport/sim_ecu_transport.h"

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

// Đường dữ liệu ECU: transport (hiện là ECU mô phỏng) → EcuManager → SignalRegistry → ui::Data
static moto::SimEcuTransport g_sim;
static moto::EcuManager g_ecu(g_sim);
static bool g_ecuStarted = false;
static uint32_t g_lastPoll = 0;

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
  Serial.begin(115200);
  pinMode(9, OUTPUT);   // SD CS: giữ ở mức cao để thẻ SD không chiếm đường MISO dùng chung với cảm ứng
  digitalWrite(9, HIGH);
  lcd.init();
  lcd.setRotation(1);  // nằm ngang 480x320. Nếu hình bị lộn 180°: đổi 1 → 3 (và hiệu chuẩn lại cảm ứng)
  lcd.setBrightness(0);
  lcd.fillScreen(TFT_BLACK);

  loadConfig();
  applyBrightness();

  if (loadCalibration()) {
    lcd.setTouchCalibrate(calData);
  } else {
    runCalibration();  // lần chạy đầu
  }

  canvas.setColorDepth(16);
  canvas.setPsram(true);
  useCanvas = (canvas.createSprite(ui::SCR_W, ui::SCR_H) != nullptr);
  Serial.printf("[UI] back-buffer PSRAM: %s (PSRAM free %u)\n", useCanvas ? "OK" : "KHONG CO -> ve thang",
                (unsigned)ESP.getFreePsram());
  app.begin(useCanvas ? (lgfx::LovyanGFX*)&canvas : (lgfx::LovyanGFX*)&lcd, millis());
}

void loop() {
  static uint32_t lastFrame = 0;
  static bool down = false;
  static int lx = 0, ly = 0;
  uint32_t now = millis();

  // --- cảm ứng ---
  int32_t tx, ty;
  bool t = lcd.getTouch(&tx, &ty);
  if (t) { lx = tx; ly = ty; }
  down = t;
  app.touch(down, lx, ly, now);

  if (now - lastFrame < 20) return;  // ~50 khung/s tối đa
  lastFrame = now;

  // --- dữ liệu ---
  if (app.cfg.demo) {
    ui::demoFill(data, now / 1000.0f);
  } else {
    if (!g_ecuStarted) {              // kết nối một lần khi bật chế độ không-DEMO
      g_ecuStarted = true;
      moto::ProbeConfig pc;
      bool ok = g_ecu.connect(pc);
      const moto::ProbeReport& r = g_ecu.report();
      Serial.printf("[ECU] connect=%d result=%s verdict=%s layout=%s\n", ok, moto::probeResultName(r.result),
                    moto::verdictName(r.score.verdict), r.score.best ? r.score.best->id : "-");
    }
    if (now - g_lastPoll >= 150) {    // 6-7 lần/giây; K-line 10400 baud không cần nhanh hơn
      g_lastPoll = now;
      g_ecu.poll();
    }
    moto::fillUiData(g_ecu.signals(), data);
  }
  app.feed(data);
  app.tick(now);

  // --- yêu cầu từ giao diện ---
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
