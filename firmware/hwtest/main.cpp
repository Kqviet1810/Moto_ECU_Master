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
#include "services/power_button.h"
#include "transport/kline_bench.h"
#include "transport/kline_transport.h"

static const uint32_t kOutputMs = 10000;  // ngõ ra bật bằng lệnh sẽ tự tắt sau chừng này
static int g_pass = 0, g_fail = 0;

static void verdict(bool ok, const char* what) {
  Serial.printf("  [%s] %s\n", ok ? "ĐẠT" : "TRƯỢT", what);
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
    if (Serial.available()) {
      while (Serial.available()) Serial.read();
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
  Serial.printf("  Chip %s rev %u, flash %u MB, PSRAM %u byte, MAC %02x:%02x:%02x:%02x:%02x:%02x\n", ESP.getChipModel(),
                ESP.getChipRevision(), (unsigned)(ESP.getFlashChipSize() >> 20), (unsigned)ESP.getPsramSize(),
                mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  verdict(ESP.getFlashChipSize() == 4u * 1024 * 1024, "flash 4 MB");
  verdict(ESP.getPsramSize() > 1900000u, "PSRAM 2 MB");
}
static void tPins() {
  Serial.printf("  G0  (SW2 BOOT)        = %d   (0 = đang nhấn)\n", digitalRead(PIN_BTN_BOOT));
  Serial.printf("  G47 (SW1 nguồn)       = %d   (0 = đang nhấn)\n", digitalRead(PIN_PWR_BTN));
  Serial.printf("  G35 (có 5 V/USB)      = %d\n", digitalRead(PIN_BAT_PATH));
  Serial.printf("  G38 (CHRG, 0=đang sạc)= %d\n", digitalRead(PIN_CHRG_N));
  Serial.printf("  G39 (STDBY, 0=đầy)    = %d\n", digitalRead(PIN_STDBY_N));
  Serial.printf("  G21 (RX K-line)       = %d   (1 khi có 12 V và K rảnh)\n", digitalRead(PIN_K_RX));
  Serial.printf("  G3  (ECU_RX)          = %d\n", digitalRead(PIN_ECU_RX_LVL));
  Serial.printf("  G8  (PENIRQ cảm ứng)  = %d\n", digitalRead(PIN_TOUCH_IRQ));
}
static void tButtons() {
  Serial.println("  Nhấn SW1 và SW2 (mỗi nút ít nhất một lần) trong 15 s...");
  bool sw1 = false, sw2 = false;
  uint32_t t0 = millis();
  while (millis() - t0 < 15000 && !(sw1 && sw2)) {
    if (!sw1 && digitalRead(PIN_PWR_BTN) == LOW) { sw1 = true; Serial.println("  thấy SW1 (G47)"); }
    if (!sw2 && digitalRead(PIN_BTN_BOOT) == LOW) { sw2 = true; Serial.println("  thấy SW2 (G0)"); }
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
  Serial.printf("  Pin (G1)  = %.2f V\n  12 V (G2) = %.2f V\n  So với đồng hồ vạn năng (chấp nhận lệch < 5%%).\n", bat, car);
}

// ---------------------------------------------------------------- I2C: INA219 + EEPROM
static const uint8_t kEeprom = 0x50;
static bool i2cPresent(uint8_t a) {
  Wire.beginTransmission(a);
  return Wire.endTransmission() == 0;
}
static void tI2c() {
  Serial.print("  Thiết bị thấy được:");
  for (uint8_t a = 8; a < 0x78; a++)
    if (i2cPresent(a)) Serial.printf(" 0x%02X", a);
  Serial.println();
  verdict(i2cPresent(I2C_ADDR_INA219), "INA219 ở 0x40");
  verdict(i2cPresent(kEeprom), "AT24C02 ở 0x50");
  if (i2cPresent(I2C_ADDR_ADS1115)) Serial.println("  (có ADS1115 ở 0x48)");
  else Serial.println("  (không có ADS1115 - đúng khi U14 không hàn)");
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
  Serial.printf("  INA219: áp %.2f V, dòng %.1f mA\n", volts, ma);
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
  Serial.printf("  TEMP0 = %u (≈ %.0f mV)\n", raw, raw * 3300.0f / 4096.0f);
  verdict(raw > 550 && raw < 950, "XPT2046 trả cảm biến nhiệt trong dải (≈ 600 mV ở nhiệt độ phòng)");
}
static void tSd() {
  if (!SD.begin(PIN_SD_CS, SPI, 4000000)) {
    Serial.println("  [BỎ QUA] không mount được thẻ (chưa cắm thẻ, thẻ không phải FAT32, hoặc lỗi nối dây)");
    SD.end();
    return;
  }
  Serial.printf("  thẻ %llu MB\n", SD.cardSize() >> 20);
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
  Serial.println("  G40 = CAO: J1.5 phải ≈ 12 V. Tự tắt sau 10 s, gõ phím để tắt ngay.");
  drive(PIN_ECU_PWR_EN, HIGH);
  for (int i = 0; i < 10; i++) {
    if (waitOrKey(1000)) break;
    tIna();
  }
  drive(PIN_ECU_PWR_EN, LOW);
  Serial.println("  G40 = THẤP: J1.5 phải về 0 V.");
}
static void tPullPin(int pin, const char* name, const char* j1) {
  Serial.printf("  %s để hở (nghỉ): đo %s, kỳ vọng ≈ 3 V\n", name, j1);
  release(pin);
  if (waitOrKey(kOutputMs)) return;
  Serial.printf("  %s = THẤP: đo %s. Theo sơ đồ 15/12 kỳ vọng ≈ 0,6 V (qua diode thân); 0 V nếu mạch thật khác sơ đồ\n", name, j1);
  drive(pin, LOW);
  bool key = waitOrKey(kOutputMs);
  if (!key) {
    Serial.printf("  %s = CAO: đo %s, theo sơ đồ kỳ vọng ≈ 3 V\n", name, j1);
    drive(pin, HIGH);
    waitOrKey(kOutputMs);
  }
  release(pin);
  Serial.println("  đã thả chân.");
}
static void tEcuUart() {
  Serial.println("  Cần nối tắt J1.8 (ECU_TX) với J1.6 (ECU_RX) và VREF > 2,5 V.");
  int good = 0;
  for (int i = 0; i < 20; i++) {
    int want = i & 1;
    drive(PIN_ECU_TX_LVL, want);
    delay(5);
    if (digitalRead(PIN_ECU_RX_LVL) == want) good++;
  }
  release(PIN_ECU_TX_LVL);
  Serial.printf("  khớp %d/20\n", good);
  verdict(good == 20, "ECU_TX (G48) → ECU_RX (G3)");
}
static void tCn1() {
  Serial.println("  Cần nối tắt chân 2 (RX) và 3 (TX) của CN1.");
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
  Serial.println(warning);
  Serial.println("  Gõ y trong 15 s để chạy.");
  uint32_t t0 = millis();
  while (millis() - t0 < 15000) {
    if (Serial.available()) {
      int c = Serial.read();
      if (c == '\r' || c == '\n') continue;
      return c == 'y';
    }
    delay(10);
  }
  return false;
}
static void tKline() {
  if (!confirmYes("  CẢNH BÁO: chỉ chạy khi dây K KHÔNG nối vào xe, và L9637D đã có 12 V.")) { Serial.println("  đã hủy."); return; }
  static moto::KLineTransport k;
  int fails = moto::klineBench(k, Serial);
  k.release();
  drive(PIN_K_TX, HIGH);
  verdict(fails == 0, "K-line B1-B5");
}
static void tLcdPins() {
  struct P { int pin; const char* name; };
  const P list[] = {{10, "G10 TFT_CS (FPC 9)"}, {16, "G16 TFT_DC (FPC 10)"}, {12, "G12 SCK (FPC 11)"},
                    {11, "G11 MOSI (FPC 13)"}, {18, "G18 TFT_RST (FPC 15)"}};
  SPI.end();
  Serial.println("  Mỗi chân nhấp nháy 1 Hz trong 8 s (đo tại FPC1). Gõ phím để sang chân kế.");
  for (const P& p : list) {
    Serial.printf("  %s\n", p.name);
    for (int i = 0; i < 16; i++) {
      drive(p.pin, i & 1);
      if (waitOrKey(500)) break;
    }
    drive(p.pin, HIGH);
  }
  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI);
  Serial.println("  G15 (đèn nền) = CAO trong 5 s: cực D của Q7 phải xuống gần 0 V.");
  drive(PIN_TFT_BL, HIGH);
  waitOrKey(5000);
  drive(PIN_TFT_BL, LOW);
}
static void tCharge(bool enable) {
  if (enable) { release(PIN_CHG_CE); Serial.println("  G36 để hở: cho phép sạc."); }
  else { drive(PIN_CHG_CE, HIGH); Serial.println("  G36 = CAO: tắt sạc (giữ tới khi gõ 'chg on' hoặc 'off')."); }
  delay(500);
  Serial.printf("  G38 (CHRG) = %d, G39 (STDBY) = %d\n", digitalRead(PIN_CHRG_N), digitalRead(PIN_STDBY_N));
}
static void tPwrBtn() {
  Serial.println("  Giữ SW1 hơn 1,5 s rồi nhả (trong 20 s). Chỉ thử logic, KHÔNG tắt nguồn thật.");
  PowerButton b(1500);
  bool lp = false, sd = false;
  uint32_t t0 = millis();
  while (millis() - t0 < 20000 && !sd) {
    PowerButton::Event e = b.update(digitalRead(PIN_PWR_BTN) == LOW, millis());
    if (e == PowerButton::LONG_PRESS) { lp = true; Serial.println("  giữ đủ lâu → nhả nút"); }
    if (e == PowerButton::SHUTDOWN) { sd = true; Serial.println("  đã nhả → (sẽ tắt nguồn trong firmware chính)"); }
    delay(5);
  }
  verdict(lp, "nhận lần giữ ≥ 1,5 s");
  verdict(sd, "nhận lần nhả sau đó");
}
static void tPowerOff() {
  if (!confirmYes("  Thả G37: nếu đang không giữ SW1, board sẽ TẮT sau khoảng 1 s (kể cả khi cắm USB, theo sơ đồ).")) return;
  drive(PIN_PWR_HOLD, LOW);
  delay(4000);
  Serial.println("  Board vẫn còn nguồn sau 4 s → G37 không phải đường duy nhất giữ nguồn (ghi lại kết quả này).");
  drive(PIN_PWR_HOLD, HIGH);
}

// ---------------------------------------------------------------- menu
static void help() {
  Serial.println(
      "\n=== MotoECU hwtest ===\n"
      "Tự động, an toàn (không bật ngõ ra J1):\n"
      "  all      chạy info, i2c, eeprom, xpt, sd, can, adc, pins\n"
      "  info  i2c  eeprom  ina  xpt  sd  can  adc  pins\n"
      "Cần thao tác tay:\n"
      "  btn      thử SW1, SW2\n"
      "  lcdpins  nhấp nháy chân màn hình và đèn nền\n"
      "  kline    tự kiểm K-line B1-B5 (cần 12 V, K không nối xe)\n"
      "  ecu12    bật 12V_ECU 10 s\n"
      "  boot     thử ECU_BOOT (J1.12)      rst      thử ECU_RST (J1.10)\n"
      "  uart     vòng lại J1.8 → J1.6      cn1      vòng lại CN1\n"
      "  chg off | chg on                   poweroff thử thả G37\n"
      "  pwrbtn   thử logic giữ SW1 → tắt (không tắt thật)\n"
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
  else if (c == "lcdpins") tLcdPins();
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
  else if (c == "off") { safeState(); Serial.println("  đã tắt mọi ngõ ra."); }
  else Serial.println("  lệnh lạ; gõ help");
}

void setup() {
  drive(PIN_PWR_HOLD, HIGH);  // việc đầu tiên: giữ nguồn 3,3 V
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
  Serial.begin(115200);
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 100000);
  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI);
  delay(1500);  // chờ máy tính mở lại cổng USB
  help();
}

void loop() {
  static String line;
  while (Serial.available()) {
    char ch = (char)Serial.read();
    if (ch == '\n' || ch == '\r') {
      line.trim();
      if (line.length()) {
        Serial.printf("> %s\n", line.c_str());
        g_pass = g_fail = 0;
        run(line);
        if (g_pass + g_fail) Serial.printf("--- %d đạt, %d trượt\n", g_pass, g_fail);
        Serial.println("[XONG]");
      }
      line = "";
    } else if (line.length() < 32) {
      line += ch;
    }
  }
  delay(5);
}
