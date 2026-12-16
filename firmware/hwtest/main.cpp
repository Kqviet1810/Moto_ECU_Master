// hwtest - firmware kiểm tra board Moto ECU Master qua Serial (không cần màn hình).
// Build: pio run -e hwtest    |    Hướng dẫn: docs/09_test_board.md    |    Gõ "help" trên Serial 115200.
//
// Nguyên tắc: khi khởi động chỉ bật G37 (giữ nguồn). Mọi ngõ ra ra cổng J1 để hở (INPUT) cho tới khi gõ lệnh,
// và tự tắt sau kOutputMs. Không bao giờ lái G35 (là điểm chia áp, chỉ đọc).
#include <Arduino.h>
#include <SD.h>
#include <SPI.h>
#include <Wire.h>
#include "driver/twai.h"

#include "config/board_pins.h"
#include "net/console.h"
#include "net/dev_config.h"
#include "net/devlink_service.h"
#include "net/wifi_net.h"
#include "services/power_button.h"
#include "transport/kline_bench.h"
#include "transport/kline_transport.h"

static const uint32_t kOutputMs = 10000;  // ngõ ra bật bằng lệnh sẽ tự tắt sau chừng này
static int g_pass = 0, g_fail = 0;
using moto::console;   // in ra USB-C, đồng thời giữ lại cho DevLink đọc qua WiFi

static void verdict(bool ok, const char* what) {
  console().printf("  [%s] %s\n", ok ? "ĐẠT" : "TRƯỢT", what);
  if (ok) g_pass++; else g_fail++;
}
static void release(int pin) { pinMode(pin, INPUT); }
static void drive(int pin, int level) {
  digitalWrite(pin, level);
  pinMode(pin, OUTPUT);
  digitalWrite(pin, level);
}
// Chờ ms; trả true nếu người dùng gõ phím để dừng sớm.
static bool waitOrKey(uint32_t ms) {
  uint32_t t0 = millis();
  while (millis() - t0 < ms) {
    if (console().available()) {
      while (console().available()) console().read();
      return true;
    }
    delay(10);
  }
  return false;
}

// Trạng thái an toàn của mọi ngõ ra (gọi lúc khởi động và bằng lệnh "off").
static void safeState() {
  release(PIN_ECU_BOOT);    // Q10/Q12: theo sơ đồ 15/12, mức THẤP mới kéo tín hiệu xuống → để hở là trạng thái nghỉ
  release(PIN_ECU_RST);
  release(PIN_ECU_TX_LVL);  // R60 kéo lên → ECU_TX mức nghỉ cao
  release(PIN_VREF_EN);     // R54 kéo xuống → MT3608 tắt
  release(PIN_CHG_CE);      // R8 kéo xuống → sạc được phép (mặc định phần cứng)
  release(PIN_BAT_PATH);    // chỉ đọc
  drive(PIN_ECU_PWR_EN, LOW);
  drive(PIN_TFT_BL, LOW);
}

// ---------------------------------------------------------------- thông tin chip, ngõ vào, ADC
static void tInfo() {
  uint8_t mac[6] = {0};
  esp_efuse_mac_get_default(mac);
  console().printf("  Chip %s rev %u, flash %u MB, PSRAM %u byte, MAC %02x:%02x:%02x:%02x:%02x:%02x\n", ESP.getChipModel(),
                ESP.getChipRevision(), (unsigned)(ESP.getFlashChipSize() >> 20), (unsigned)ESP.getPsramSize(),
                mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  verdict(ESP.getFlashChipSize() == 4u * 1024 * 1024, "flash 4 MB");
  verdict(ESP.getPsramSize() > 1900000u, "PSRAM 2 MB");
}
static void tPins() {
  console().printf("  G0  (SW2 BOOT)        = %d   (0 = đang nhấn)\n", digitalRead(PIN_BTN_BOOT));
  console().printf("  G47 (SW1 nguồn)       = %d   (0 = đang nhấn)\n", digitalRead(PIN_PWR_BTN));
  console().printf("  G35 (có 5 V/USB)      = %d\n", digitalRead(PIN_BAT_PATH));
  console().printf("  G38 (CHRG, 0=đang sạc)= %d\n", digitalRead(PIN_CHRG_N));
  console().printf("  G39 (STDBY, 0=đầy)    = %d\n", digitalRead(PIN_STDBY_N));
  console().printf("  G21 (RX K-line)       = %d   (1 khi có 12 V và K rảnh)\n", digitalRead(PIN_K_RX));
  console().printf("  G3  (ECU_RX)          = %d\n", digitalRead(PIN_ECU_RX_LVL));
  console().printf("  G8  (PENIRQ cảm ứng)  = %d\n", digitalRead(PIN_TOUCH_IRQ));
}
static void tButtons() {
  console().println("  Nhấn SW1 và SW2 (mỗi nút ít nhất một lần) trong 15 s...");
  bool sw1 = false, sw2 = false;
  uint32_t t0 = millis();
  while (millis() - t0 < 15000 && !(sw1 && sw2)) {
    if (!sw1 && digitalRead(PIN_PWR_BTN) == LOW) { sw1 = true; console().println("  thấy SW1 (G47)"); }
    if (!sw2 && digitalRead(PIN_BTN_BOOT) == LOW) { sw2 = true; console().println("  thấy SW2 (G0)"); }
    delay(10);
  }
  verdict(sw1, "SW1 → G47");
  verdict(sw2, "SW2 → G0");
}
static float pinMilliVolts(int pin) {
  uint32_t sum = 0;
  for (int i = 0; i < 32; i++) sum += analogReadMilliVolts(pin);
  return sum / 32.0f;
}
static void tAdc() {
  float bat = pinMilliVolts(PIN_VBAT_SENSE) * VBAT_DIV_RATIO / 1000.0f;
  float car = pinMilliVolts(PIN_VCAR_SENSE) * VCAR_DIV_RATIO / 1000.0f;
  console().printf("  Pin (G1)  = %.2f V\n  12 V (G2) = %.2f V\n  So với đồng hồ vạn năng (chấp nhận lệch < 5%%).\n", bat, car);
}

// ---------------------------------------------------------------- I2C: INA219 + EEPROM
static const uint8_t kEeprom = 0x50;
static bool i2cPresent(uint8_t a) {
  Wire.beginTransmission(a);
  return Wire.endTransmission() == 0;
}
static void tI2c() {
  console().print("  Thiết bị thấy được:");
  for (uint8_t a = 8; a < 0x78; a++)
    if (i2cPresent(a)) console().printf(" 0x%02X", a);
  console().println();
  verdict(i2cPresent(I2C_ADDR_INA219), "INA219 ở 0x40");
  verdict(i2cPresent(kEeprom), "AT24C02 ở 0x50");
  if (i2cPresent(I2C_ADDR_ADS1115)) console().println("  (có ADS1115 ở 0x48)");
  else console().println("  (không có ADS1115 - đúng khi U14 không hàn)");
}
static int eeRead(uint8_t reg) {
  Wire.beginTransmission(kEeprom);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(kEeprom, (uint8_t)1) != 1) return -1;
  return Wire.read();
}
static bool eeWrite(uint8_t reg, uint8_t v) {
  Wire.beginTransmission(kEeprom);
  Wire.write(reg);
  Wire.write(v);
  bool ok = Wire.endTransmission() == 0;
  delay(10);  // chu kỳ ghi của AT24C02
  return ok;
}
static void tEeprom() {
  const uint8_t reg = 0xFF;
  int old = eeRead(reg);
  if (old < 0) { verdict(false, "EEPROM: không đọc được"); return; }
  uint8_t probe = (uint8_t)~old;
  bool ok = eeWrite(reg, probe) && eeRead(reg) == probe;
  bool back = eeWrite(reg, (uint8_t)old) && eeRead(reg) == old;
  verdict(ok, "EEPROM ghi rồi đọc lại đúng");
  verdict(back, "EEPROM trả lại giá trị cũ");
}
static int inaReg(uint8_t reg) {
  Wire.beginTransmission(I2C_ADDR_INA219);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom((uint8_t)I2C_ADDR_INA219, (uint8_t)2) != 2) return -1;
  int hi = Wire.read();
  return (hi << 8) | Wire.read();
}
static void tIna() {
  int bus = inaReg(0x02), shunt = inaReg(0x01);
  if (bus < 0 || shunt < 0) { verdict(false, "INA219 không trả lời"); return; }
  float volts = (bus >> 3) * 0.004f;
  float ma = (int16_t)shunt * 0.01f / 0.05f;  // LSB 10 µV, shunt 0,05 Ω
  console().printf("  INA219: áp %.2f V, dòng %.1f mA\n", volts, ma);
}

// ---------------------------------------------------------------- XPT2046 (không cần tấm cảm ứng) và thẻ SD
static void tXpt() {
  digitalWrite(PIN_SD_CS, HIGH);
  digitalWrite(PIN_TFT_CS, HIGH);
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_TOUCH_CS, LOW);
  SPI.transfer(0x84);  // TEMP0, 12 bit, đơn cực, tham chiếu ngoài 3,3 V
  uint16_t raw = SPI.transfer16(0) >> 3;
  digitalWrite(PIN_TOUCH_CS, HIGH);
  SPI.endTransaction();
  console().printf("  TEMP0 = %u (≈ %.0f mV)\n", raw, raw * 3300.0f / 4096.0f);
  verdict(raw > 550 && raw < 950, "XPT2046 trả cảm biến nhiệt trong dải (≈ 600 mV ở nhiệt độ phòng)");
}
static void tSd() {
  if (!SD.begin(PIN_SD_CS, SPI, 4000000)) {
    console().println("  [BỎ QUA] không mount được thẻ (chưa cắm thẻ, thẻ không phải FAT32, hoặc lỗi nối dây)");
    SD.end();
    return;
  }
  console().printf("  thẻ %llu MB\n", SD.cardSize() >> 20);
  const char* text = "hwtest-motoecu";
  File f = SD.open("/hwtest.txt", FILE_WRITE);
  bool wrote = f && f.print(text) == strlen(text);
  if (f) f.close();
  f = SD.open("/hwtest.txt", FILE_READ);
  bool same = f && f.readString() == text;
  if (f) f.close();
  SD.remove("/hwtest.txt");
  SD.end();
  verdict(wrote && same, "SD ghi và đọc lại đúng");
}

// ---------------------------------------------------------------- CAN tự phát tự nhận qua SN65HVD230
static void tCan() {
  twai_general_config_t g = TWAI_GENERAL_CONFIG_DEFAULT((gpio_num_t)PIN_CAN_TX, (gpio_num_t)PIN_CAN_RX, TWAI_MODE_NO_ACK);
  twai_timing_config_t t = TWAI_TIMING_CONFIG_500KBITS();
  twai_filter_config_t f = TWAI_FILTER_CONFIG_ACCEPT_ALL();
  if (twai_driver_install(&g, &t, &f) != ESP_OK) { verdict(false, "CAN: không cài được driver"); return; }
  bool ok = false;
  if (twai_start() == ESP_OK) {
    twai_message_t tx = {}, rx = {};
    tx.identifier = 0x123;
    tx.data_length_code = 2;
    tx.data[0] = 0xA5;
    tx.data[1] = 0x5A;
    tx.self = 1;
    ok = twai_transmit(&tx, pdMS_TO_TICKS(100)) == ESP_OK && twai_receive(&rx, pdMS_TO_TICKS(200)) == ESP_OK &&
         rx.identifier == 0x123 && rx.data_length_code == 2 && rx.data[0] == 0xA5 && rx.data[1] == 0x5A;
    twai_stop();
  }
  twai_driver_uninstall();
  verdict(ok, "CAN tự phát tự nhận 500 kbit/s (ra CANH/CANL rồi về; không nối xe)");
}

// ---------------------------------------------------------------- cổng J1
static void tEcu12() {
  console().println("  G40 = CAO: J1.5 phải ≈ 12 V. Tự tắt sau 10 s, gõ phím để tắt ngay.");
  drive(PIN_ECU_PWR_EN, HIGH);
  for (int i = 0; i < 10; i++) {
    if (waitOrKey(1000)) break;
    tIna();
  }
  drive(PIN_ECU_PWR_EN, LOW);
  console().println("  G40 = THẤP: J1.5 phải về 0 V.");
}
static void tPullPin(int pin, const char* name, const char* j1) {
  console().printf("  %s để hở (nghỉ): đo %s, kỳ vọng ≈ 3 V\n", name, j1);
  release(pin);
  if (waitOrKey(kOutputMs)) return;
  console().printf("  %s = THẤP: đo %s. Theo sơ đồ 15/12 kỳ vọng ≈ 0,6 V (qua diode thân); 0 V nếu mạch thật khác sơ đồ\n", name, j1);
  drive(pin, LOW);
  bool key = waitOrKey(kOutputMs);
  if (!key) {
    console().printf("  %s = CAO: đo %s, theo sơ đồ kỳ vọng ≈ 3 V\n", name, j1);
    drive(pin, HIGH);
    waitOrKey(kOutputMs);
  }
  release(pin);
  console().println("  đã thả chân.");
}
static void tEcuUart() {
  console().println("  Cần nối tắt J1.8 (ECU_TX) với J1.6 (ECU_RX) và VREF > 2,5 V.");
  int good = 0;
  for (int i = 0; i < 20; i++) {
    int want = i & 1;
    drive(PIN_ECU_TX_LVL, want);
    delay(5);
    if (digitalRead(PIN_ECU_RX_LVL) == want) good++;
  }
  release(PIN_ECU_TX_LVL);
  console().printf("  khớp %d/20\n", good);
  verdict(good == 20, "ECU_TX (G48) → ECU_RX (G3)");
}
static void tCn1() {
  console().println("  Cần nối tắt chân 2 (RX) và 3 (TX) của CN1.");
  Serial0.begin(115200, SERIAL_8N1, PIN_UART0_RX, PIN_UART0_TX);
  delay(20);
  while (Serial0.available()) Serial0.read();
  Serial0.print("cn1-loop");
  Serial0.setTimeout(100);
  char buf[9] = {0};
  size_t n = Serial0.readBytes(buf, 8);
  Serial0.end();
  verdict(n == 8 && strcmp(buf, "cn1-loop") == 0, "CN1 UART0 vòng lại");
}

// ---------------------------------------------------------------- K-line, chân màn hình, nguồn
static bool confirmYes(const char* warning) {
  console().println(warning);
  console().println("  Gõ y trong 15 s để chạy.");
  uint32_t t0 = millis();
  while (millis() - t0 < 15000) {
    if (console().available()) {
      int c = console().read();
      if (c == '\r' || c == '\n') continue;
      return c == 'y';
    }
    delay(10);
  }
  return false;
}
static void tKline() {
  if (!confirmYes("  CẢNH BÁO: chỉ chạy khi dây K KHÔNG nối vào xe, và L9637D đã có 12 V.")) { console().println("  đã hủy."); return; }
  static moto::KLineTransport k;
  int fails = moto::klineBench(k, console());
  k.release();
  drive(PIN_K_TX, HIGH);
  verdict(fails == 0, "K-line B1-B5");
}
static void tLcdPins() {
  struct P { int pin; const char* name; };
  const P list[] = {{10, "G10 TFT_CS (FPC 9)"}, {16, "G16 TFT_DC (FPC 10)"}, {12, "G12 SCK (FPC 11)"},
                    {11, "G11 MOSI (FPC 13)"}, {18, "G18 TFT_RST (FPC 15)"}};
  SPI.end();
  console().println("  Mỗi chân nhấp nháy 1 Hz trong 8 s (đo tại FPC1). Gõ phím để sang chân kế.");
  for (const P& p : list) {
    console().printf("  %s\n", p.name);
    for (int i = 0; i < 16; i++) {
      drive(p.pin, i & 1);
      if (waitOrKey(500)) break;
    }
    drive(p.pin, HIGH);
  }
  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI);
  console().println("  G15 (đèn nền) = CAO trong 5 s: cực D của Q7 phải xuống gần 0 V.");
  drive(PIN_TFT_BL, HIGH);
  waitOrKey(5000);
  drive(PIN_TFT_BL, LOW);
}
// ---------------------------------------------------------------- khởi tạo ST7796 thẳng qua SPI (không dùng LovyanGFX)
// Mục đích: tách lỗi phần cứng (FPC/dây/RST) khỏi lỗi cấu hình thư viện. Chỉ ghi vào panel; SDO màn để hở nên không đọc lại được.
static uint32_t g_lcdHz = 10000000;
static uint8_t g_lcdMode = SPI_MODE0;
static void lcdCmd(uint8_t c, const uint8_t* d = nullptr, size_t n = 0) {
  SPI.beginTransaction(SPISettings(g_lcdHz, MSBFIRST, g_lcdMode));
  digitalWrite(PIN_TFT_CS, LOW);
  digitalWrite(PIN_TFT_DC, LOW);
  SPI.transfer(c);
  if (n) {
    digitalWrite(PIN_TFT_DC, HIGH);
    SPI.writeBytes(d, n);
  }
  digitalWrite(PIN_TFT_CS, HIGH);
  SPI.endTransaction();
}
static void lcdFill(uint16_t rgb565) {
  static const uint8_t ca[] = {0x00, 0x00, 0x01, 0x3F};  // cột 0..319
  static const uint8_t ra[] = {0x00, 0x00, 0x01, 0xDF};  // hàng 0..479
  lcdCmd(0x2A, ca, 4);
  lcdCmd(0x2B, ra, 4);
  static uint8_t buf[960];
  for (size_t i = 0; i < sizeof(buf); i += 2) { buf[i] = rgb565 >> 8; buf[i + 1] = rgb565 & 0xFF; }
  SPI.beginTransaction(SPISettings(g_lcdHz, MSBFIRST, g_lcdMode));
  digitalWrite(PIN_TFT_CS, LOW);
  digitalWrite(PIN_TFT_DC, LOW);
  SPI.transfer(0x2C);
  digitalWrite(PIN_TFT_DC, HIGH);
  for (int i = 0; i < 320 * 480 * 2 / (int)sizeof(buf); i++) SPI.writeBytes(buf, sizeof(buf));
  digitalWrite(PIN_TFT_CS, HIGH);
  SPI.endTransaction();
}
static void tLcdTest(bool invert, uint32_t hz = 10000000, uint8_t mode = SPI_MODE0) {
  g_lcdHz = hz;
  g_lcdMode = mode;
  Serial.printf("  Khởi tạo ST7796 thủ công, SPI %u kHz mode %u, INVERT=%s. Nhìn màn hình: đỏ, xanh lá, xanh dương, trắng, đen (mỗi màu 2 s).\n",
                (unsigned)(hz / 1000), (unsigned)(mode == SPI_MODE0 ? 0 : 3), invert ? "bật" : "tắt");
  drive(PIN_TFT_CS, HIGH);
  drive(PIN_TFT_DC, HIGH);
  drive(PIN_TFT_RST, HIGH);
  drive(PIN_TFT_BL, HIGH);
  delay(10);
  drive(PIN_TFT_RST, LOW);
  delay(20);
  drive(PIN_TFT_RST, HIGH);
  delay(150);
  lcdCmd(0x01); delay(150);                 // SWRESET
  lcdCmd(0x11); delay(150);                 // SLPOUT
  { const uint8_t d[] = {0xC3}; lcdCmd(0xF0, d, 1); }
  { const uint8_t d[] = {0x96}; lcdCmd(0xF0, d, 1); }
  { const uint8_t d[] = {0x48}; lcdCmd(0x36, d, 1); }   // MADCTL
  { const uint8_t d[] = {0x55}; lcdCmd(0x3A, d, 1); }   // 16 bit/pixel
  { const uint8_t d[] = {0x01}; lcdCmd(0xB4, d, 1); }
  { const uint8_t d[] = {0x80, 0x02, 0x3B}; lcdCmd(0xB6, d, 3); }
  { const uint8_t d[] = {0x40, 0x8A, 0x00, 0x00, 0x29, 0x19, 0xA5, 0x33}; lcdCmd(0xE8, d, 8); }
  { const uint8_t d[] = {0x06}; lcdCmd(0xC1, d, 1); }
  { const uint8_t d[] = {0xA7}; lcdCmd(0xC2, d, 1); }
  { const uint8_t d[] = {0x18}; lcdCmd(0xC5, d, 1); }
  { const uint8_t d[] = {0xF0, 0x09, 0x0B, 0x06, 0x04, 0x15, 0x2F, 0x54, 0x42, 0x3C, 0x17, 0x14, 0x18, 0x1B}; lcdCmd(0xE0, d, 14); }
  { const uint8_t d[] = {0xE0, 0x09, 0x0B, 0x06, 0x04, 0x03, 0x2B, 0x43, 0x42, 0x3B, 0x16, 0x14, 0x17, 0x1B}; lcdCmd(0xE1, d, 14); }
  { const uint8_t d[] = {0x3C}; lcdCmd(0xF0, d, 1); }
  { const uint8_t d[] = {0x69}; lcdCmd(0xF0, d, 1); }
  lcdCmd(invert ? 0x21 : 0x20);             // INVON / INVOFF
  lcdCmd(0x13);                             // NORON
  lcdCmd(0x29); delay(50);                  // DISPON
  const struct { uint16_t c; const char* n; } colors[] = {{0xF800, "ĐỎ"}, {0x07E0, "XANH LÁ"}, {0x001F, "XANH DƯƠNG"}, {0xFFFF, "TRẮNG"}, {0x0000, "ĐEN"}};
  for (const auto& col : colors) {
    Serial.printf("  → %s\n", col.n);
    lcdFill(col.c);
    delay(2000);
  }
  Serial.println("  Xong. Báo lại: màn có đổi màu không, đúng thứ tự không, hay trắng/đen cố định?");
  drive(PIN_TFT_BL, LOW);
}
// Đọc tấm cảm ứng điện trở qua XPT2046 trong 10 s. Chạm/miết lên màn hình: X, Y phải đổi và PENIRQ xuống 0.
// Chứng minh FPC chân 1-4 (X-, Y-, X+, Y+) tiếp xúc; không chứng minh gì về chân 9-15 (điều khiển màn).
static uint16_t xptRead(uint8_t ctrl) {
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_TOUCH_CS, LOW);
  SPI.transfer(ctrl);
  uint16_t v = SPI.transfer16(0) >> 3;
  digitalWrite(PIN_TOUCH_CS, HIGH);
  SPI.endTransaction();
  return v;
}
static void tTouch() {
  Serial.println("  10 s: hãy chạm rồi miết ngón tay trên màn hình (rồi thả ra). Cột irq: 0 = đang có chạm.");
  for (int i = 0; i < 20; i++) {
    uint16_t x = xptRead(0xD0), y = xptRead(0x90), z1 = xptRead(0xB0);
    Serial.printf("  x=%4u y=%4u z1=%4u irq=%d\n", x, y, z1, digitalRead(PIN_TOUCH_IRQ));
    delay(500);
  }
}
static void tCharge(bool enable) {
  if (enable) { release(PIN_CHG_CE); console().println("  G36 để hở: cho phép sạc."); }
  else { drive(PIN_CHG_CE, HIGH); console().println("  G36 = CAO: tắt sạc (giữ tới khi gõ 'chg on' hoặc 'off')."); }
  delay(500);
  console().printf("  G38 (CHRG) = %d, G39 (STDBY) = %d\n", digitalRead(PIN_CHRG_N), digitalRead(PIN_STDBY_N));
}
static void tPwrBtn() {
  console().println("  Giữ SW1 từ 2 s trở lên (trong 20 s), không cần nhả. Chỉ thử logic, KHÔNG tắt nguồn thật.");
  PowerButton b(2000, 40, true);
  bool lp = true, sd = false;   // chế độ tắt ngay không có sự kiện LONG_PRESS riêng
  uint32_t t0 = millis();
  while (millis() - t0 < 20000 && !sd) {
    PowerButton::Event e = b.update(digitalRead(PIN_PWR_BTN) == LOW, millis());
    if (e == PowerButton::LONG_PRESS) { lp = true; console().println("  giữ đủ lâu → nhả nút"); }
    if (e == PowerButton::SHUTDOWN) { sd = true; console().println("  giữ đủ 2 s → (firmware chính sẽ tắt nguồn ở đây)"); }
    delay(5);
  }
  verdict(sd, "nhận lần giữ ≥ 2 s");
}
// Ghi từng lần G47 (SW1) đổi mức, lấy mẫu ~1 kHz: cho biết nút có nảy không, mỗi lần nhấn giữ bao lâu.
static void tBtnLog() {
  Serial.println("  25 s: nhấn SW1 vài lần (ngắn, rồi giữ ~2 s, rồi nhả). Mỗi lần đổi mức in một dòng.");
  pinMode(PIN_PWR_BTN, INPUT);
  int last = digitalRead(PIN_PWR_BTN);
  uint32_t t0 = millis(), tEdge = t0;
  int presses = 0, bounces = 0;
  uint32_t maxHold = 0, minHold = 0xFFFFFFFF;
  Serial.printf("  mức ban đầu: %d (1 = thả, 0 = nhấn)\n", last);
  while (millis() - t0 < 25000) {
    int v = digitalRead(PIN_PWR_BTN);
    if (v != last) {
      uint32_t now = millis(), dt = now - tEdge;
      if (dt < 20) bounces++;
      Serial.printf("  t=%6lu ms  G47: %d -> %d  (mức cũ kéo dài %lu ms)\n", (unsigned long)(now - t0), last, v, (unsigned long)dt);
      if (last == 0 && v == 1) {  // vừa nhả
        presses++;
        if (dt > maxHold) maxHold = dt;
        if (dt < minHold) minHold = dt;
      }
      last = v; tEdge = now;
    }
    delayMicroseconds(500);
  }
  Serial.printf("  tổng: %d lần nhấn, %d cạnh nảy (<20 ms), giữ ngắn nhất %lu ms, dài nhất %lu ms\n", presses, bounces,
                presses ? (unsigned long)minHold : 0UL, (unsigned long)maxHold);
}
static void tPowerOff() {
  if (!confirmYes("  Thả G37: nếu đang không giữ SW1, board sẽ TẮT sau khoảng 1 s (kể cả khi cắm USB, theo sơ đồ).")) return;
  drive(PIN_PWR_HOLD, LOW);
  delay(4000);
  console().println("  Board vẫn còn nguồn sau 4 s → G37 không phải đường duy nhất giữ nguồn (ghi lại kết quả này).");
  drive(PIN_PWR_HOLD, HIGH);
}

static void initPins();   // định nghĩa ở cuối file

// ---------------------------------------------------------------- pinscan: kiểm tra chập / hở mức chân
// Chỉ dùng điện trở kéo trong chip và cho chân xuống THẤP; không bao giờ kéo lên CAO chân nào, không đụng G37 (giữ nguồn), G19/G20 (USB).
struct ScanPin {
  uint8_t pin;
  const char* net;
  const char* expect;  // các trạng thái chấp nhận: F = thả nổi, H = bị kéo lên, L = bị kéo xuống; "" = chỉ báo, không chấm
  bool drive;          // true: được phép cho xuống THẤP khi dò chập chéo
};
static const ScanPin kScan[] = {
    {0, "G0  SW2/BOOT (R39 10k lên 3V3)", "H", false},
    {1, "G1  đo áp pin", "", true},
    {2, "G2  đo áp 12 V", "", true},
    {3, "G3  ECU_RX (R64/R69 10k lên 3V3)", "H", true},
    {4, "G4  TX_Can", "FH", true},
    {5, "G5  RX_Can (ngõ ra SN65HVD230)", "H", false},
    {6, "G6  SDA (R40 4,7k lên 3V3)", "H", true},
    {7, "G7  SCL (R41 4,7k lên 3V3)", "H", true},
    {8, "G8  PENIRQ cảm ứng", "FH", true},
    {9, "G9  CS thẻ SD (R35 100k lên 3V3)", "FH", true},
    {10, "G10 TFT_CS (R36 100k lên 3V3)", "FH", true},
    {11, "G11 MOSI", "F", true},
    {12, "G12 SCK", "F", true},
    {13, "G13 MISO", "F", true},
    {14, "G14 CS cảm ứng (R37 100k lên 3V3)", "FH", true},
    {15, "G15 đèn nền (R31 10k xuống GND)", "L", true},
    {16, "G16 TFT_DC", "F", true},
    {17, "G17 TX_KL", "FH", true},
    {18, "G18 TFT_RST", "F", true},
    {21, "G21 RX_KL (ngõ ra L9637D)", "", false},
    {35, "G35 có nguồn ngoài", "", false},
    {36, "G36 CE sạc (R8 10k xuống GND)", "L", true},
    {38, "G38 CHRG", "", true},
    {39, "G39 STDBY", "", true},
    {40, "G40 12V_ECU", "", true},
    {41, "G41 ECU_BOOT", "", true},
    {42, "G42 ECU_RST", "", true},
    {43, "G43 CN1 TX", "FH", false},
    {44, "G44 CN1 RX", "FH", false},
    {45, "G45 VREF_EN", "", true},
    {46, "G46 để trống", "F", true},
    {47, "G47 SW1 (R30 10k lên 3V3)", "H", false},
    {48, "G48 ECU_TX (R60 10k lên 3V3)", "H", true},
};
static const int kScanN = sizeof(kScan) / sizeof(kScan[0]);

// F = thả nổi, H = bị kéo lên mạnh (điện trở ngoài nhỏ hơn ~45k), L = bị kéo xuống mạnh, ? = bất thường
static char classifyPin(int pin) {
  pinMode(pin, INPUT_PULLUP);
  delay(2);
  int up = digitalRead(pin);
  pinMode(pin, INPUT_PULLDOWN);
  delay(2);
  int dn = digitalRead(pin);
  pinMode(pin, INPUT);
  if (up && dn) return 'H';
  if (!up && !dn) return 'L';
  if (up && !dn) return 'F';
  return '?';
}
// Thời gian (µs) để chân thả nổi tự lên mức CAO sau khi bị xả xuống; -1 nếu không lên trong 2 ms (không có điện trở kéo lên).
static int riseUs(int pin) {
  pinMode(pin, OUTPUT);
  digitalWrite(pin, LOW);
  delayMicroseconds(300);
  noInterrupts();
  pinMode(pin, INPUT);
  uint32_t t0 = micros();
  int us = -1;
  while ((uint32_t)(micros() - t0) < 2000) {
    if (digitalRead(pin)) { us = (int)(micros() - t0); break; }
  }
  interrupts();
  return us;
}
static const char* classHint(char got, const char* expect) {
  if (got == 'L') return "bị kéo xuống GND: chập GND, hoặc linh kiện kéo xuống ngoài dự kiến";
  if (got == 'H') return "bị kéo lên mạnh: chập 3,3 V/nguồn khác, hoặc có linh kiện kéo lên ngoài dự kiến";
  if (got == 'F' && strchr(expect, 'H') && !strchr(expect, 'F')) return "không thấy điện trở kéo lên: hở dây/mối hàn hoặc thiếu linh kiện";
  if (got == 'F' && strchr(expect, 'L')) return "không thấy điện trở kéo xuống: hở dây/mối hàn hoặc thiếu linh kiện";
  return "trạng thái bất thường";
}
static bool allowedCoupling(int a, int b) {  // hai chân nối với nhau qua LINH KIỆN thật, không phải chập
  return (a == 4 && b == 5) || (a == 17 && b == 21);
}
static void tPinScan() {
  if (!confirmYes("  CẢNH BÁO: J1, CN1, dây K và CAN KHÔNG được nối vào xe/ECU; không có jumper ở J1. Mỗi chân bị kéo xuống THẤP vài ms,\n"
                  "  nên màn hình (nếu đã cắm) có thể nhấp nháy, ECU_BOOT/ECU_RST tụt ~0,6 V. Không chạm vào G37, G19/G20.")) {
    console().println("  đã hủy.");
    return;
  }
  Wire.end();
  SPI.end();

  console().println("\n  --- 1. Trạng thái từng chân (F thả nổi / H kéo lên / L kéo xuống) ---");
  for (int i = 0; i < kScanN; i++) {
    const ScanPin& p = kScan[i];
    char c = classifyPin(p.pin);
    if (p.expect[0] == 0) { console().printf("  [ghi] %-38s = %c\n", p.net, c); continue; }
    char what[96];
    snprintf(what, sizeof what, "%-38s = %c (cho phép %s)", p.net, c, p.expect);
    bool ok = strchr(p.expect, c) != nullptr;
    verdict(ok, what);
    if (!ok) console().printf("          → %s\n", classHint(c, p.expect));
  }

  console().println("\n  --- 2. Điện trở kéo lên 100k trên đường SPI (đo thời gian chân tự lên cao) ---");
  const uint8_t pull100k[] = {PIN_SD_CS, PIN_TFT_CS, PIN_TOUCH_CS};
  for (uint8_t pin : pull100k) {
    int us = riseUs(pin);
    char what[96];
    snprintf(what, sizeof what, "G%u tự lên cao sau %d µs (cần < 500 µs)", pin, us);
    verdict(us >= 0 && us < 500, what);
  }
  const uint8_t freeLines[] = {PIN_SPI_MOSI, PIN_SPI_SCK, PIN_SPI_MISO, PIN_TFT_DC, PIN_TFT_RST};
  for (uint8_t pin : freeLines) {
    int us = riseUs(pin);
    char what[96];
    snprintf(what, sizeof what, "G%u thả nổi, không có gì kéo lên (đo %d µs, -1 = không lên)", pin, us);
    verdict(us < 0, what);
  }

  console().println("\n  --- 3. Chập chéo giữa các chân (cho từng chân xuống THẤP, xem chân khác có tụt theo không) ---");
  uint8_t base[64] = {0};
  for (int i = 0; i < kScanN; i++) pinMode(kScan[i].pin, INPUT_PULLUP);
  delay(5);
  for (int i = 0; i < kScanN; i++) base[kScan[i].pin] = digitalRead(kScan[i].pin);
  console().print("  không kiểm chập chéo được (đang ở mức thấp sẵn):");
  for (int i = 0; i < kScanN; i++) if (!base[kScan[i].pin]) console().printf(" G%u", kScan[i].pin);
  console().println();
  int bridges = 0, pairs = 0;
  for (int i = 0; i < kScanN; i++) {
    const ScanPin& a = kScan[i];
    if (!a.drive) continue;
    pinMode(a.pin, OUTPUT);
    digitalWrite(a.pin, LOW);
    delay(2);
    for (int j = 0; j < kScanN; j++) {
      const ScanPin& b = kScan[j];
      if (b.pin == a.pin || !base[b.pin]) continue;
      pairs++;
      if (digitalRead(b.pin) == 0) {
        if (allowedCoupling(a.pin, b.pin)) console().printf("  [ghi] G%u xuống thấp kéo G%u theo: bình thường (qua linh kiện)\n", a.pin, b.pin);
        else { bridges++; char what[64]; snprintf(what, sizeof what, "G%u và G%u dính nhau (chập chéo)", a.pin, b.pin); verdict(false, what); }
      }
    }
    pinMode(a.pin, INPUT_PULLUP);
  }
  char sum[80];
  snprintf(sum, sizeof sum, "không có chập chéo (đã thử %d cặp)", pairs);
  if (!bridges) verdict(true, sum);

  initPins();  // trả mọi chân về trạng thái an toàn, dựng lại I2C và SPI
  console().println(
      "\n  Lệnh này KHÔNG kiểm được: đứt dây tới chân màn hình/FPC (cần màn hoặc đồng hồ, xem lcdpins), chân SDO màn (để hở),\n"
      "  chân 19/20 (USB), G37 (giữ nguồn), các chân chỉ biết khi có tải (ECU_BOOT/RST: dùng boot, rst), chập nhẹ qua điện trở lớn (>100k).");
}

// ---------------------------------------------------------------- menu
static void help() {
  console().println(
      "\n=== MotoECU hwtest ===\n"
      "Tự động, an toàn (không bật ngõ ra J1):\n"
      "  all      chạy info, i2c, eeprom, xpt, sd, can, adc, pins\n"
      "  info  i2c  eeprom  ina  xpt  sd  can  adc  pins\n"
      "Cần thao tác tay:\n"
      "  btn      thử SW1, SW2\n"
      "  pinscan  kiểm tra chập/hở mức chân (J1, CN1, K, CAN không nối xe)\n"
      "  lcdpins  nhấp nháy chân màn hình và đèn nền\n"
      "  lcdtest  khởi tạo ST7796 thẳng qua SPI, tô màu  (lcdtest inv = bật INVON)\n"
      "  kline    tự kiểm K-line B1-B5 (cần 12 V, K không nối xe)\n"
      "  ecu12    bật 12V_ECU 10 s\n"
      "  boot     thử ECU_BOOT (J1.12)      rst      thử ECU_RST (J1.10)\n"
      "  uart     vòng lại J1.8 → J1.6      cn1      vòng lại CN1\n"
      "  chg off | chg on                   poweroff thử thả G37\n"
      "  pwrbtn   thử logic giữ SW1 → tắt (không tắt thật)\n"
      "  btnlog   ghi từng lần đổi mức SW1 (G47) 25 s: đo nảy và thời gian giữ\n"
      "  off      tắt mọi ngõ ra            help");
}
static void run(const String& c) {
  if (c == "help") help();
  else if (c == "info") tInfo();
  else if (c == "i2c") tI2c();
  else if (c == "eeprom") tEeprom();
  else if (c == "ina") tIna();
  else if (c == "xpt") tXpt();
  else if (c == "sd") tSd();
  else if (c == "can") tCan();
  else if (c == "adc") tAdc();
  else if (c == "pins") tPins();
  else if (c == "all") { tInfo(); tI2c(); tEeprom(); tIna(); tXpt(); tSd(); tCan(); tAdc(); tPins(); }
  else if (c == "btn") tButtons();
  else if (c == "pinscan") tPinScan();
  else if (c == "lcdpins") tLcdPins();
  else if (c == "bl on") {  // giữ đèn nền sáng đến khi gõ "off" hoặc reset
    ledcDetachPin(PIN_TFT_BL);
    drive(PIN_TFT_BL, HIGH);
    Serial.printf("  G15 = CAO (đọc lại: %d). Đèn nền phải sáng liên tục.\n", digitalRead(PIN_TFT_BL));
  } else if (c == "bl pwm") {  // PWM 12 kHz 50 % như LovyanGFX
    ledcSetup(7, 12000, 8);
    ledcAttachPin(PIN_TFT_BL, 7);
    ledcWrite(7, 128);
    Serial.println("  G15 = PWM 12 kHz 50 %. Đèn nền phải sáng (mờ hơn).");
  } else if (c == "touch") tTouch();
  else if (c == "lcdtest slow") tLcdTest(false, 1000000, SPI_MODE0);
  else if (c == "lcdtest m3") tLcdTest(false, 1000000, SPI_MODE3);
  else if (c == "lcdtest") tLcdTest(false);
  else if (c == "lcdtest inv") tLcdTest(true);
  else if (c == "kline") tKline();
  else if (c == "ecu12") tEcu12();
  else if (c == "boot") tPullPin(PIN_ECU_BOOT, "G41", "J1.12");
  else if (c == "rst") tPullPin(PIN_ECU_RST, "G42", "J1.10");
  else if (c == "uart") tEcuUart();
  else if (c == "cn1") tCn1();
  else if (c == "chg on") tCharge(true);
  else if (c == "chg off") tCharge(false);
  else if (c == "poweroff") tPowerOff();
  else if (c == "pwrbtn") tPwrBtn();
  else if (c == "btnlog") tBtnLog();
  else if (c == "off") { safeState(); console().println("  đã tắt mọi ngõ ra."); }
  else console().println("  lệnh lạ; gõ help");
}

static void initPins() {
  safeState();
  drive(PIN_SD_CS, HIGH);
  drive(PIN_TFT_CS, HIGH);
  drive(PIN_TOUCH_CS, HIGH);
  drive(PIN_K_TX, HIGH);
  pinMode(PIN_K_RX, INPUT);
  pinMode(PIN_ECU_RX_LVL, INPUT);
  pinMode(PIN_CHRG_N, INPUT);
  pinMode(PIN_STDBY_N, INPUT);
  pinMode(PIN_PWR_BTN, INPUT);
  pinMode(PIN_BTN_BOOT, INPUT_PULLUP);
  pinMode(PIN_TOUCH_IRQ, INPUT_PULLUP);
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 100000);
  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI);
}

void setup() {
  drive(PIN_PWR_HOLD, HIGH);  // việc đầu tiên: giữ nguồn 3,3 V
  moto::devBootCheck();
  initPins();
  console().begin(115200);
  // Cấu hình WiFi/DevLink dùng lại của firmware chính (không bật Bluetooth ở bản kiểm tra).
  moto::wifiStart(moto::devConfig(), false);
  moto::DevHooks dh = {safeState, "hwtest", false};
  moto::devlinkStart(dh);
  delay(1500);  // chờ máy tính mở lại cổng USB
  help();
}

void loop() {
  static String line;
  moto::wifiPoll();
  moto::devHealthTick();
  while (console().available()) {
    char ch = (char)console().read();
    if (ch == '\n' || ch == '\r') {
      line.trim();
      if (line.length()) {
        console().printf("> %s\n", line.c_str());
        g_pass = g_fail = 0;
        run(line);
        if (g_pass + g_fail) console().printf("--- %d đạt, %d trượt\n", g_pass, g_fail);
        console().println("[XONG]");
      }
      line = "";
    } else if (line.length() < 32) {
      line += ch;
    }
  }
  delay(5);
}
