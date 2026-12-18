// hwtest - firmware kiểm tra board Moto ECU Master qua Serial (không cần màn hình).
// Build: pio run -e hwtest    |    Hướng dẫn: docs/09_test_board.md    |    Gõ "help" trên Serial 115200.
//
// Nguyên tắc: khi khởi động chỉ bật G37 (giữ nguồn). Mọi ngõ ra ra cổng J1 để hở (INPUT) cho tới khi gõ lệnh,
// và tự tắt sau kOutputMs. Không bao giờ lái G35 (là điểm chia áp, chỉ đọc).
#include <Arduino.h>
#include <SD.h>
#include <USB.h>
#include <USBMSC.h>
#include <sd_diskio.h>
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

static void tSdWrite();
// ---- sdformat yes: ĐỊNH DẠNG thẻ SD thành FAT (xóa sạch thẻ). Chỉ chạy khi gõ đúng "sdformat yes".
static void tSdFormat() {
  digitalWrite(PIN_TFT_CS, HIGH);
  digitalWrite(PIN_TOUCH_CS, HIGH);
  console().println("  Đang định dạng thẻ (có thể mất vài chục giây)...");
  bool ok = false;
  const uint32_t hzs[] = {4000000, 1000000, 400000};
  for (uint32_t hz : hzs) {
    uint32_t t0 = millis();
    ok = SD.begin(PIN_SD_CS, SPI, hz, "/sd", 5, true);   // lỗi 13 (không có FAT) → thư viện chạy f_mkfs
    console().printf("  SD.begin(format_if_empty) ở %lu Hz → %s sau %lu ms\n", (unsigned long)hz, ok ? "OK" : "LỖI", (unsigned long)(millis() - t0));
    if (ok) break;
    SD.end();
    delay(200);
  }
  if (!ok) tSdWrite();
  if (ok) {
    console().printf("  loại thẻ %d, dung lượng %llu MB, đã dùng %llu / %llu MB\n", (int)SD.cardType(), SD.cardSize() >> 20, SD.usedBytes() >> 20, SD.totalBytes() >> 20);
    SD.end();
  }
  digitalWrite(PIN_SD_CS, HIGH);
  verdict(ok, "định dạng và mount thẻ");
  if (ok) tSd();
}

// ---- sdprobe: nói chuyện SPI thẳng với thẻ (không qua thư viện) rồi thử mount ở nhiều tốc độ. Phân biệt: không có thẻ / MISO hở / thẻ cũ FAT16 / lỗi tốc độ.
static uint8_t sdR1(uint8_t cmd, uint32_t arg, uint8_t crc, uint8_t* ext = nullptr, int next = 0) {
  digitalWrite(PIN_SD_CS, LOW);
  SPI.transfer(0xFF);
  SPI.transfer(0x40 | cmd);
  for (int s = 24; s >= 0; s -= 8) SPI.transfer((uint8_t)(arg >> s));
  SPI.transfer(crc);
  uint8_t r = 0xFF;
  for (int i = 0; i < 16; i++) { r = SPI.transfer(0xFF); if (!(r & 0x80)) break; }
  for (int i = 0; i < next; i++) ext[i] = SPI.transfer(0xFF);
  digitalWrite(PIN_SD_CS, HIGH);
  SPI.transfer(0xFF);
  return r;
}
static void tSdProbe() {
  digitalWrite(PIN_TFT_CS, HIGH);
  digitalWrite(PIN_TOUCH_CS, HIGH);
  digitalWrite(PIN_SD_CS, HIGH);
  // 1) Mức chân MISO khi không ai kéo: nối thẻ sẽ khác khi hở
  SPI.end();
  pinMode(PIN_SPI_MISO, INPUT_PULLUP); delay(2); int up = digitalRead(PIN_SPI_MISO);
  pinMode(PIN_SPI_MISO, INPUT_PULLDOWN); delay(2); int dn = digitalRead(PIN_SPI_MISO);
  console().printf("  MISO(G13): kéo lên→%d, kéo xuống→%d  %s\n", up, dn,
                   (up == 1 && dn == 0) ? "(hở, không ai kéo: thẻ chưa trả lời hoặc không nối)" : (up == dn ? "(có thiết bị kéo cứng mức này)" : ""));
  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI);
  // 2) Giao thức thô ở 250 kHz
  SPI.beginTransaction(SPISettings(250000, MSBFIRST, SPI_MODE0));
  for (int i = 0; i < 10; i++) SPI.transfer(0xFF);   // ≥ 74 xung với CS cao
  uint8_t r = 0xFF;
  for (int t = 0; t < 6; t++) { r = sdR1(0, 0, 0x95); if (r == 0x01) break; delay(10); }
  console().printf("  CMD0 → R1=0x%02X  %s\n", r,
                   r == 0x01 ? "(thẻ trả lời, đang ở trạng thái idle: nối dây ĐÚNG)"
                             : r == 0xFF ? "(không ai trả lời: không có thẻ, tiếp xúc kém, hoặc MISO/CS/CLK/MOSI hở)"
                                         : r == 0x00 ? "(MISO bị kéo thấp: có thể chập GND)" : "(trả lời lạ)");
  bool v2 = false;
  if (r == 0x01) {
    uint8_t e[4] = {0};
    uint8_t r8 = sdR1(8, 0x1AA, 0x87, e, 4);
    v2 = (r8 == 0x01 && e[2] == 0x01 && e[3] == 0xAA);
    console().printf("  CMD8 → R1=0x%02X %02X%02X%02X%02X  %s\n", r8, e[0], e[1], e[2], e[3], v2 ? "(thẻ chuẩn v2)" : "(thẻ cũ v1/SDSC, thường ≤ 2 GB)");
    uint8_t a = 0xFF;
    uint32_t t0 = millis();
    while (millis() - t0 < 1500) {
      sdR1(55, 0, 0x65);
      a = sdR1(41, v2 ? 0x40000000UL : 0, 0x77);
      if (a == 0x00) break;
      delay(5);
    }
    console().printf("  ACMD41 → R1=0x%02X  %s (%lu ms)\n", a, a == 0 ? "(thẻ sẵn sàng)" : "(thẻ không chịu khởi động)", (unsigned long)(millis() - t0));
    if (a == 0) {
      uint8_t o[4] = {0};
      uint8_t r58 = sdR1(58, 0, 0xFD, o, 4);
      console().printf("  CMD58 → R1=0x%02X OCR=%02X%02X%02X%02X  %s\n", r58, o[0], o[1], o[2], o[3], (o[0] & 0x40) ? "(SDHC/SDXC)" : "(SDSC)");
      // CSD: dung lượng thật của thẻ
      digitalWrite(PIN_SD_CS, LOW);
      SPI.transfer(0xFF); SPI.transfer(0x40 | 9);
      for (int k = 0; k < 4; k++) SPI.transfer(0);
      SPI.transfer(0xFF);
      uint8_t rr = 0xFF; for (int i = 0; i < 16 && (rr & 0x80); i++) rr = SPI.transfer(0xFF);
      uint8_t tok = 0xFF; for (int i = 0; i < 4000 && tok == 0xFF; i++) tok = SPI.transfer(0xFF);
      uint8_t csd[16] = {0};
      if (rr == 0x00 && tok == 0xFE) for (int i = 0; i < 16; i++) csd[i] = SPI.transfer(0xFF);
      SPI.transfer(0xFF); SPI.transfer(0xFF);
      digitalWrite(PIN_SD_CS, HIGH); SPI.transfer(0xFF);
      if (tok == 0xFE) {
        uint64_t cap;
        if ((csd[0] >> 6) == 1) cap = ((uint64_t)(((csd[7] & 0x3F) << 16) | (csd[8] << 8) | csd[9]) + 1) * 512ULL * 1024ULL;
        else {
          uint32_t cs = ((csd[6] & 3) << 10) | (csd[7] << 2) | (csd[8] >> 6), mult = ((csd[9] & 3) << 1) | (csd[10] >> 7);
          cap = (uint64_t)(cs + 1) << (mult + 2) << (csd[5] & 0x0F);
        }
        console().printf("  CSD: dung lượng thẻ ≈ %llu MB, CSD =", cap >> 20);
        for (int i = 0; i < 16; i++) console().printf(" %02X", csd[i]);
        console().println();
      } else console().printf("  CSD: không đọc được (R1=0x%02X token=0x%02X)\n", rr, tok);
      // Đọc thẳng sector 0 (SDSC dùng địa chỉ byte, SDHC dùng địa chỉ khối)
      uint8_t r16 = sdR1(16, 512, 0x15);
      digitalWrite(PIN_SD_CS, LOW);
      SPI.transfer(0xFF); SPI.transfer(0x40 | 17);
      for (int k = 0; k < 4; k++) SPI.transfer(0);
      SPI.transfer(0xFF);
      uint8_t r17 = 0xFF; for (int i = 0; i < 16 && (r17 & 0x80); i++) r17 = SPI.transfer(0xFF);
      uint8_t tk = 0xFF; for (int i = 0; i < 20000 && tk == 0xFF; i++) tk = SPI.transfer(0xFF);
      static uint8_t sec[512];
      if (r17 == 0x00 && tk == 0xFE) for (int i = 0; i < 512; i++) sec[i] = SPI.transfer(0xFF);
      SPI.transfer(0xFF); SPI.transfer(0xFF);
      digitalWrite(PIN_SD_CS, HIGH); SPI.transfer(0xFF);
      console().printf("  CMD16 → 0x%02X, CMD17 sector 0 → R1=0x%02X token=0x%02X\n", r16, r17, tk);
      if (tk == 0xFE) {
        console().print("  sector 0, 16 byte đầu:");
        for (int i = 0; i < 16; i++) console().printf(" %02X", sec[i]);
        console().printf("\n  chữ ký 0x55AA ở byte 510-511: %02X %02X %s; loại phân vùng #1 (byte 450) = 0x%02X\n", sec[510], sec[511],
                         (sec[510] == 0x55 && sec[511] == 0xAA) ? "(có)" : "(THIẾU: thẻ chưa định dạng hoặc dữ liệu hỏng)", sec[450]);
        bool f16 = memcmp(sec + 54, "FAT16", 5) == 0, f32 = memcmp(sec + 82, "FAT32", 5) == 0;
        console().printf("  boot sector tại 0: %s\n", f16 ? "FAT16 (không có bảng phân vùng)" : f32 ? "FAT32 (không có bảng phân vùng)" : "không phải boot sector FAT, có thể là MBR");
      }
    }
  }
  SPI.endTransaction();
  // 3) Thư viện SD ở nhiều tốc độ
  const uint32_t hz[] = {400000, 1000000, 4000000, 10000000, 20000000};
  bool any = false;
  for (uint32_t f : hz) {
    bool ok = SD.begin(PIN_SD_CS, SPI, f);
    if (ok) {
      any = true;
      console().printf("  SD.begin %lu Hz: OK, loại %d, %llu MB\n", (unsigned long)f, (int)SD.cardType(), SD.cardSize() >> 20);
      SD.end();
    } else {
      console().printf("  SD.begin %lu Hz: lỗi\n", (unsigned long)f);
      SD.end();
    }
  }
  digitalWrite(PIN_SD_CS, HIGH);
  verdict(any, "SD mount được ít nhất ở một tốc độ");
}

static bool sdInitRaw();
// ---- Đọc nhiều sector (CMD18 + CMD12) ở vài tốc độ: thư viện SD dùng đúng chuỗi này và lỗi "Card Failed cmd 0x0c" nằm ở lệnh dừng CMD12.
static void tSdMulti() {
  static uint8_t blk[512];
  digitalWrite(PIN_TFT_CS, HIGH);
  digitalWrite(PIN_TOUCH_CS, HIGH);
  const uint32_t hzs[] = {250000, 1000000, 4000000};
  for (uint32_t hz : hzs) {
    if (!sdInitRaw()) { console().printf("  [%lu Hz] khởi tạo thẻ lỗi\n", (unsigned long)hz); SPI.endTransaction(); continue; }
    SPI.endTransaction();
    SPI.beginTransaction(SPISettings(hz, MSBFIRST, SPI_MODE0));
    sdR1(16, 512, 0x15);
    {   // đọc một khối (CMD17) ở cùng tốc độ để tách lỗi tốc độ khỏi lỗi đọc nhiều khối
      digitalWrite(PIN_SD_CS, LOW);
      SPI.transfer(0xFF); SPI.transfer(0x40 | 17);
      for (int k = 0; k < 4; k++) SPI.transfer(0);
      SPI.transfer(0xFF);
      uint8_t q = 0xFF; for (int i = 0; i < 16 && (q & 0x80); i++) q = SPI.transfer(0xFF);
      uint8_t qt = 0xFF; for (int i = 0; i < 20000 && qt == 0xFF; i++) qt = SPI.transfer(0xFF);
      if (qt == 0xFE) { for (int i = 0; i < 514; i++) SPI.transfer(0xFF); }
      digitalWrite(PIN_SD_CS, HIGH); SPI.transfer(0xFF);
      console().printf("  [%lu Hz] CMD17 (1 khối): R1=0x%02X token=0x%02X %s\n", (unsigned long)hz, q, qt, qt == 0xFE ? "(đọc được)" : "(KHÔNG có dữ liệu)");
    }
    digitalWrite(PIN_SD_CS, LOW);
    SPI.transfer(0xFF); SPI.transfer(0x40 | 18);
    for (int k = 0; k < 4; k++) SPI.transfer(0);
    SPI.transfer(0xFF);
    uint8_t r = 0xFF; for (int i = 0; i < 16 && (r & 0x80); i++) r = SPI.transfer(0xFF);
    int got = 0; uint8_t tk = 0xFF;
    for (int b = 0; b < 4 && r == 0x00; b++) {
      tk = 0xFF; for (int i = 0; i < 20000 && tk == 0xFF; i++) tk = SPI.transfer(0xFF);
      if (tk != 0xFE) break;
      for (int i = 0; i < 512; i++) blk[i] = SPI.transfer(0xFF);
      SPI.transfer(0xFF); SPI.transfer(0xFF);
      got++;
    }
    // CMD12 dừng đọc
    SPI.transfer(0x4C); for (int k = 0; k < 4; k++) SPI.transfer(0); SPI.transfer(0x61);
    SPI.transfer(0xFF);   // byte đệm sau CMD12
    uint8_t r12 = 0xFF; for (int i = 0; i < 16 && (r12 & 0x80); i++) r12 = SPI.transfer(0xFF);
    uint32_t t0 = millis(); while (SPI.transfer(0xFF) == 0x00 && millis() - t0 < 1000) {}
    uint32_t busy = millis() - t0;
    digitalWrite(PIN_SD_CS, HIGH); SPI.transfer(0xFF);
    console().printf("  [%lu Hz] CMD18: R1=0x%02X, đọc được %d/4 khối (token cuối 0x%02X); CMD12: R1=0x%02X, bận %lu ms\n",
                     (unsigned long)hz, r, got, tk, r12, (unsigned long)busy);
    SPI.endTransaction();
  }
}

// Chờ thẻ ghi xong sau token phản hồi: thẻ kéo MISO xuống (bận) hơi trễ vài chục µs, nên phải đợi thấy "bận" rồi mới chờ hết bận.
static bool sdWaitProgrammed(uint32_t* busyMs) {
  uint32_t t0 = millis(), u0 = micros();
  bool saw = false;
  while (micros() - u0 < 3000) { if (SPI.transfer(0xFF) != 0xFF) { saw = true; break; } }
  if (saw) while (SPI.transfer(0xFF) != 0xFF && millis() - t0 < 1500) {}
  if (busyMs) *busyMs = saw ? (millis() - t0) : 0;
  return millis() - t0 < 1500;
}
// ---- Ghi thô một sector (CMD24) rồi đọc lại (CMD17) ở vài tốc độ: tách lỗi "không ghi được" khỏi lỗi định dạng. XÓA sector 8192-8194 của thẻ.
static bool sdInitRaw() {
  SPI.beginTransaction(SPISettings(250000, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_SD_CS, HIGH);
  for (int i = 0; i < 10; i++) SPI.transfer(0xFF);
  uint8_t r = 0xFF;
  for (int t = 0; t < 6; t++) { r = sdR1(0, 0, 0x95); if (r == 0x01) break; delay(10); }
  if (r != 0x01) return false;
  uint8_t e[4];
  sdR1(8, 0x1AA, 0x87, e, 4);
  uint32_t t0 = millis();
  while (millis() - t0 < 1500) { sdR1(55, 0, 0x65); if (sdR1(41, 0x40000000UL, 0x77) == 0) return true; delay(5); }
  return false;
}
static void tSdWrite() {
  static uint8_t buf[512], back[512];
  digitalWrite(PIN_TFT_CS, HIGH);
  digitalWrite(PIN_TOUCH_CS, HIGH);
  const uint32_t hzs[] = {250000, 1000000, 4000000};
  int idx = 0;
  for (uint32_t hz : hzs) {
    if (!sdInitRaw()) { console().printf("  [%lu Hz] khởi tạo thẻ lỗi\n", (unsigned long)hz); SPI.endTransaction(); continue; }
    SPI.endTransaction();
    SPI.beginTransaction(SPISettings(hz, MSBFIRST, SPI_MODE0));
    uint32_t sec = 8192 + idx++;
    for (int i = 0; i < 512; i++) buf[i] = (uint8_t)(i * 7 + sec);
    sdR1(16, 512, 0x15);
    digitalWrite(PIN_SD_CS, LOW);
    SPI.transfer(0xFF); SPI.transfer(0x40 | 24);
    for (int s = 24; s >= 0; s -= 8) SPI.transfer((uint8_t)(sec >> s));
    SPI.transfer(0xFF);
    uint8_t r = 0xFF; for (int i = 0; i < 16 && (r & 0x80); i++) r = SPI.transfer(0xFF);
    uint8_t resp = 0xFF; uint32_t busy = 0;
    if (r == 0x00) {
      SPI.transfer(0xFF); SPI.transfer(0xFE);
      for (int i = 0; i < 512; i++) SPI.transfer(buf[i]);
      SPI.transfer(0xFF); SPI.transfer(0xFF);
      resp = SPI.transfer(0xFF) & 0x1F;
      sdWaitProgrammed(&busy);
    }
    digitalWrite(PIN_SD_CS, HIGH); SPI.transfer(0xFF);
    {   // CMD13: trạng thái thẻ sau khi ghi (byte 2: bit0 bị khóa, bit1 WP erase skip, bit2 lỗi, bit3 lỗi CC, bit4 lỗi ECC, bit5 vi phạm WP, bit7 vượt vùng)
      digitalWrite(PIN_SD_CS, LOW);
      SPI.transfer(0xFF); SPI.transfer(0x40 | 13);
      for (int k = 0; k < 4; k++) SPI.transfer(0);
      SPI.transfer(0xFF);
      uint8_t s1 = 0xFF; for (int i = 0; i < 16 && (s1 & 0x80); i++) s1 = SPI.transfer(0xFF);
      uint8_t s2 = SPI.transfer(0xFF);
      digitalWrite(PIN_SD_CS, HIGH); SPI.transfer(0xFF);
      console().printf("    CMD13 sau khi ghi: R1=0x%02X, byte trạng thái 2=0x%02X\n", s1, s2);
    }
    // đọc lại
    digitalWrite(PIN_SD_CS, LOW);
    SPI.transfer(0xFF); SPI.transfer(0x40 | 17);
    for (int s = 24; s >= 0; s -= 8) SPI.transfer((uint8_t)(sec >> s));
    SPI.transfer(0xFF);
    uint8_t r17 = 0xFF; for (int i = 0; i < 16 && (r17 & 0x80); i++) r17 = SPI.transfer(0xFF);
    uint8_t tk = 0xFF; for (int i = 0; i < 20000 && tk == 0xFF; i++) tk = SPI.transfer(0xFF);
    bool same = false;
    if (tk == 0xFE) { for (int i = 0; i < 512; i++) back[i] = SPI.transfer(0xFF); same = memcmp(buf, back, 512) == 0; }
    SPI.transfer(0xFF); SPI.transfer(0xFF);
    digitalWrite(PIN_SD_CS, HIGH); SPI.transfer(0xFF);
    console().printf("  [%lu Hz] ghi sector %lu: CMD24 R1=0x%02X, phản hồi dữ liệu=0x%02X (0x05 = nhận), bận %lu ms; đọc lại token=0x%02X → %s\n",
                     (unsigned long)hz, (unsigned long)sec, r, resp, (unsigned long)busy, tk, same ? "KHỚP" : "KHÔNG khớp");
    if (!same && tk == 0xFE) {
      int diff = 0, firstDiff = -1, ffs = 0, zeros = 0;
      for (int i = 0; i < 512; i++) { if (buf[i] != back[i]) { diff++; if (firstDiff < 0) firstDiff = i; } if (back[i] == 0xFF) ffs++; if (back[i] == 0x00) zeros++; }
      console().printf("    khác %d/512 byte (byte đầu tiên khác: %d); đã ghi:", diff, firstDiff);
      for (int i = 0; i < 12; i++) console().printf(" %02X", buf[i]);
      console().print("\n    đọc lại:  ");
      for (int i = 0; i < 12; i++) console().printf(" %02X", back[i]);
      console().printf("\n    trong dữ liệu đọc lại: %d byte 0xFF, %d byte 0x00\n", ffs, zeros);
    }
    SPI.endTransaction();
  }
}

// ---- sdtry yes: thử nhiều cách ghi khác nhau + đọc CID/trạng thái SD để nhận diện thẻ giả. XÓA vài sector của thẻ.
static uint8_t crc7(const uint8_t* d, int n) {
  uint8_t c = 0;
  for (int i = 0; i < n; i++) { uint8_t b = d[i]; for (int k = 0; k < 8; k++) { c <<= 1; if ((b ^ c) & 0x80) c ^= 0x09; b <<= 1; } }
  return c & 0x7F;
}
static uint16_t crc16x(const uint8_t* d, int n) {
  uint16_t c = 0;
  for (int i = 0; i < n; i++) { c ^= (uint16_t)d[i] << 8; for (int k = 0; k < 8; k++) c = (c & 0x8000) ? (uint16_t)((c << 1) ^ 0x1021) : (uint16_t)(c << 1); }
  return c;
}
static void sdSendCmd(uint8_t cmd, uint32_t arg) {   // CS đã LOW; gửi khung lệnh có CRC7 đúng
  uint8_t f[5] = {(uint8_t)(0x40 | cmd), (uint8_t)(arg >> 24), (uint8_t)(arg >> 16), (uint8_t)(arg >> 8), (uint8_t)arg};
  SPI.transfer(0xFF);
  for (int i = 0; i < 5; i++) SPI.transfer(f[i]);
  SPI.transfer((crc7(f, 5) << 1) | 1);
}
static uint8_t sdCmdC(uint8_t cmd, uint32_t arg) {
  digitalWrite(PIN_SD_CS, LOW);
  sdSendCmd(cmd, arg);
  uint8_t r = 0xFF; for (int i = 0; i < 16 && (r & 0x80); i++) r = SPI.transfer(0xFF);
  digitalWrite(PIN_SD_CS, HIGH); SPI.transfer(0xFF);
  return r;
}
static bool sdWaitIdle(uint32_t ms) {   // CS phải LOW
  uint32_t t0 = millis();
  while (SPI.transfer(0xFF) != 0xFF) if (millis() - t0 > ms) return false;
  return true;
}
static bool sdReadReg(uint8_t cmd, bool acmd, uint8_t* out, int n) {
  if (acmd) sdCmdC(55, 0);
  digitalWrite(PIN_SD_CS, LOW);
  sdSendCmd(cmd, 0);
  uint8_t r = 0xFF; for (int i = 0; i < 16 && (r & 0x80); i++) r = SPI.transfer(0xFF);
  uint8_t tk = 0xFF; if (r == 0) for (int i = 0; i < 20000 && tk == 0xFF; i++) tk = SPI.transfer(0xFF);
  bool ok = (r == 0 && tk == 0xFE);
  if (ok) { for (int i = 0; i < n; i++) out[i] = SPI.transfer(0xFF); SPI.transfer(0xFF); SPI.transfer(0xFF); }
  digitalWrite(PIN_SD_CS, HIGH); SPI.transfer(0xFF);
  return ok;
}
static int sdReadBlk(uint32_t sec, uint8_t* back) {   // trả token (0xFE = tốt), -1 nếu lệnh bị từ chối
  digitalWrite(PIN_SD_CS, LOW);
  sdSendCmd(17, sec);
  uint8_t r = 0xFF; for (int i = 0; i < 16 && (r & 0x80); i++) r = SPI.transfer(0xFF);
  int res = -1;
  if (r == 0) {
    uint8_t tk = 0xFF; for (int i = 0; i < 20000 && tk == 0xFF; i++) tk = SPI.transfer(0xFF);
    if (tk == 0xFE) for (int i = 0; i < 512; i++) back[i] = SPI.transfer(0xFF);
    if (tk == 0xFE) { SPI.transfer(0xFF); SPI.transfer(0xFF); }
    res = tk;
  }
  digitalWrite(PIN_SD_CS, HIGH); SPI.transfer(0xFF);
  return res;
}
struct TryOpt { const char* name; uint32_t hz; uint32_t sec; bool crc; bool erase; bool multi; uint32_t settle; };
static void sdTryOne(const TryOpt& o) {
  static uint8_t buf[1024], back[512];
  if (!sdInitRaw()) { console().printf("  [%s] khởi tạo thẻ lỗi\n", o.name); SPI.endTransaction(); return; }
  SPI.endTransaction();
  SPI.beginTransaction(SPISettings(o.hz, MSBFIRST, SPI_MODE0));
  if (o.settle) delay(o.settle);
  if (o.crc) sdCmdC(59, 1);
  uint8_t er = 0xFF;
  if (o.erase) {
    sdCmdC(32, o.sec); sdCmdC(33, o.sec);
    digitalWrite(PIN_SD_CS, LOW); sdSendCmd(38, 0);
    uint8_t r = 0xFF; for (int i = 0; i < 16 && (r & 0x80); i++) r = SPI.transfer(0xFF);
    er = r; if (r == 0) sdWaitIdle(3000);
    digitalWrite(PIN_SD_CS, HIGH); SPI.transfer(0xFF);
  }
  int blocks = o.multi ? 2 : 1;
  for (int i = 0; i < 1024; i++) buf[i] = (uint8_t)(i * 7 + o.sec + 1);
  uint8_t r1 = 0xFF, resp0 = 0xFF, resp1 = 0xFF;
  if (o.multi) sdCmdC(55, 0), sdCmdC(23, 2);
  digitalWrite(PIN_SD_CS, LOW);
  sdSendCmd(o.multi ? 25 : 24, o.sec);
  for (int i = 0; i < 16 && (r1 & 0x80); i++) r1 = SPI.transfer(0xFF);
  if (r1 == 0) {
    for (int b = 0; b < blocks; b++) {
      SPI.transfer(0xFF); SPI.transfer(o.multi ? 0xFC : 0xFE);
      for (int i = 0; i < 512; i++) SPI.transfer(buf[b * 512 + i]);
      uint16_t c = o.crc ? crc16x(buf + b * 512, 512) : 0xFFFF;
      SPI.transfer(c >> 8); SPI.transfer(c & 0xFF);
      uint8_t rp = SPI.transfer(0xFF) & 0x1F;
      (b == 0 ? resp0 : resp1) = rp;
      if (rp != 0x05) break;
      sdWaitProgrammed(nullptr);
    }
    if (o.multi) { SPI.transfer(0xFF); SPI.transfer(0xFD); SPI.transfer(0xFF); sdWaitProgrammed(nullptr); }
  }
  digitalWrite(PIN_SD_CS, HIGH); SPI.transfer(0xFF);
  uint8_t st[2] = {0xFF, 0xFF};
  { digitalWrite(PIN_SD_CS, LOW); sdSendCmd(13, 0);
    uint8_t r = 0xFF; for (int i = 0; i < 16 && (r & 0x80); i++) r = SPI.transfer(0xFF);
    st[0] = r; st[1] = SPI.transfer(0xFF); digitalWrite(PIN_SD_CS, HIGH); SPI.transfer(0xFF); }
  int tk = sdReadBlk(o.sec, back);
  bool same = (tk == 0xFE) && memcmp(buf, back, 512) == 0;
  console().printf("  [%-26s] ghi: R1=0x%02X phản hồi=0x%02X%s; CMD13=%02X %02X; đọc lại token=%d → %s%s\n", o.name, r1, resp0,
                   o.multi ? (resp1 == 0xFF ? "" : "/ok") : "", st[0], st[1], tk, same ? "KHỚP !!!" : "không khớp",
                   o.erase ? (er == 0 ? " (xóa trước: R1=0)" : " (xóa trước bị từ chối)") : "");
  SPI.endTransaction();
}
static void tSdTry() {
  digitalWrite(PIN_TFT_CS, HIGH); digitalWrite(PIN_TOUCH_CS, HIGH);
  uint8_t chk[5] = {0x40, 0, 0, 0, 0};
  console().printf("  kiểm CRC7(CMD0)=0x%02X (đúng = 0x95)\n", (crc7(chk, 5) << 1) | 1);
  if (!sdInitRaw()) { console().println("  khởi tạo thẻ lỗi"); SPI.endTransaction(); return; }
  uint8_t reg[64] = {0};
  if (sdReadReg(10, false, reg, 16)) {
    console().printf("  CID: nhà SX 0x%02X, OEM '%c%c', tên '%c%c%c%c%c', rev %d.%d, serial %02X%02X%02X%02X, ngày %d/%d\n", reg[0], reg[1], reg[2],
                     reg[3], reg[4], reg[5], reg[6], reg[7], reg[8] >> 4, reg[8] & 15, reg[9], reg[10], reg[11], reg[12], (reg[14] >> 4) + 0, 2000 + ((reg[13] & 0x0F) << 4 | reg[14] >> 4));
    console().print("  CID thô:"); for (int i = 0; i < 16; i++) console().printf(" %02X", reg[i]); console().println();
  } else console().println("  đọc CID lỗi");
  memset(reg, 0, sizeof reg);
  if (sdReadReg(13, true, reg, 64)) {
    console().printf("  SD status: loại thẻ=0x%02X%02X, speed class=%d, performance move=%d, AU=%d\n  thô:", reg[2], reg[3], reg[8], reg[9], reg[10] >> 4);
    for (int i = 0; i < 16; i++) console().printf(" %02X", reg[i]); console().println();
  } else console().println("  đọc SD status (ACMD13) lỗi");
  console().println("  -- đọc các vị trí rải trên thẻ (phát hiện thẻ giả dung lượng):");
  const uint32_t secs[] = {0, 1, 8192, 1000000, 4000000, 7864320, 15728638, 15728639};
  for (uint32_t s : secs) {
    static uint8_t b[512]; memset(b, 0xEE, 4);
    int tk = sdReadBlk(s, b);
    console().printf("    sector %lu: token=%d  %02X %02X %02X %02X\n", (unsigned long)s, tk, b[0], b[1], b[2], b[3]);
  }
  SPI.endTransaction();
  console().println("  -- thử các cách ghi:");
  const TryOpt opts[] = {
    {"cơ bản 250k",         250000, 20000, false, false, false, 0},
    {"CRC bật 250k",        250000, 20001, true,  false, false, 0},
    {"xóa trước 250k",      250000, 20002, false, true,  false, 0},
    {"nhiều khối CMD25",    250000, 20010, false, false, true,  0},
    {"chờ 300ms sau init",  250000, 20003, false, false, false, 300},
    {"100 kHz",             100000, 20004, false, false, false, 0},
    {"sector 0",            250000, 0,     false, false, false, 0},
    {"sector cuối",         250000, 15728639, false, false, false, 0},
    {"CRC + xóa trước + 100k", 100000, 20005, true, true, false, 100},
  };
  for (const TryOpt& o : opts) sdTryOne(o);
}
// Dung lượng thẻ đọc thẳng từ CSD (thư viện SD tính sai số sector với thẻ này: Windows thấy ~495 GB thay vì 8 GB).
static uint64_t sdCapacityRaw() {
  if (!sdInitRaw()) { SPI.endTransaction(); return 0; }
  digitalWrite(PIN_SD_CS, LOW);
  SPI.transfer(0xFF); SPI.transfer(0x40 | 9);
  for (int k = 0; k < 4; k++) SPI.transfer(0);
  SPI.transfer(0xFF);
  uint8_t rr = 0xFF; for (int i = 0; i < 16 && (rr & 0x80); i++) rr = SPI.transfer(0xFF);
  uint8_t tok = 0xFF; for (int i = 0; i < 4000 && tok == 0xFF; i++) tok = SPI.transfer(0xFF);
  uint8_t csd[16] = {0};
  if (rr == 0x00 && tok == 0xFE) for (int i = 0; i < 16; i++) csd[i] = SPI.transfer(0xFF);
  SPI.transfer(0xFF); SPI.transfer(0xFF);
  digitalWrite(PIN_SD_CS, HIGH); SPI.transfer(0xFF);
  SPI.endTransaction();
  if (tok != 0xFE) return 0;
  if ((csd[0] >> 6) == 1) return ((uint64_t)(((csd[7] & 0x3F) << 16) | (csd[8] << 8) | csd[9]) + 1) * 512ULL * 1024ULL;
  uint32_t cs = ((csd[6] & 3) << 10) | (csd[7] << 2) | (csd[8] >> 6), mult = ((csd[9] & 3) << 1) | (csd[10] >> 7);
  return (uint64_t)(cs + 1) << (mult + 2) << (csd[5] & 0x0F);
}
// ---- msc yes: biến board thành "đầu đọc thẻ" USB. Máy tính thấy một ổ đĩa (có thể định dạng FAT32 bằng Windows). Chỉ dùng ghi/đọc từng sector đơn.
// Chuyển cổng USB sang chế độ ổ đĩa nên COM9 biến mất; rút cáp USB rồi cắm lại để trở về bình thường.
static USBMSC g_msc;
static uint8_t g_mscPdrv = 0xFF;
static volatile uint32_t g_mRd = 0, g_mWr = 0, g_mRdErr = 0, g_mWrErr = 0, g_mErrLba = 0, g_mWrMaxMs = 0, g_mWrSectors = 0;
static volatile uint8_t g_mLastResp = 0;   // phản hồi dữ liệu của lần ghi lỗi gần nhất (0x05 = thẻ nhận)
// Đọc/ghi một sector bằng CMD17/CMD24 của mình (SDHC: địa chỉ theo sector). Giữ transaction SPI mở suốt phiên.
static bool rawReadSector(uint32_t sec, uint8_t* b) {
  SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_SD_CS, LOW);
  SPI.transfer(0xFF); SPI.transfer(0x40 | 17);
  for (int s = 24; s >= 0; s -= 8) SPI.transfer((uint8_t)(sec >> s));
  SPI.transfer(0xFF);
  uint8_t r = 0xFF; for (int i = 0; i < 16 && (r & 0x80); i++) r = SPI.transfer(0xFF);
  bool ok = false;
  if (r == 0x00) {
    uint8_t tk = 0xFF; uint32_t t0 = millis();
    while (tk == 0xFF && millis() - t0 < 200) tk = SPI.transfer(0xFF);
    if (tk == 0xFE) { for (int i = 0; i < 512; i++) b[i] = SPI.transfer(0xFF); SPI.transfer(0xFF); SPI.transfer(0xFF); ok = true; }
  }
  digitalWrite(PIN_SD_CS, HIGH); SPI.transfer(0xFF);
  SPI.endTransaction();
  return ok;
}
static bool rawWriteSector(uint32_t sec, const uint8_t* b) {
  SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_SD_CS, LOW);
  SPI.transfer(0xFF); SPI.transfer(0x40 | 24);
  for (int s = 24; s >= 0; s -= 8) SPI.transfer((uint8_t)(sec >> s));
  SPI.transfer(0xFF);
  uint8_t r = 0xFF; for (int i = 0; i < 16 && (r & 0x80); i++) r = SPI.transfer(0xFF);
  bool ok = false;
  if (r == 0x00) {
    SPI.transfer(0xFF); SPI.transfer(0xFE);
    for (int i = 0; i < 512; i++) SPI.transfer(b[i]);
    SPI.transfer(0xFF); SPI.transfer(0xFF);
    uint8_t resp = SPI.transfer(0xFF) & 0x1F;
    g_mLastResp = resp;
    uint32_t busyMs = 0;
    bool done = sdWaitProgrammed(&busyMs);
    ok = (resp == 0x05) && done;
  } else g_mLastResp = 0x80 | r;
  digitalWrite(PIN_SD_CS, HIGH); SPI.transfer(0xFF);
  SPI.endTransaction();
  return ok;
}
static int32_t mscRead(uint32_t lba, uint32_t, void* buf, uint32_t size) {
  g_mRd++;
  uint8_t* p = (uint8_t*)buf;
  for (uint32_t d = 0; d < size; d += 512)
    if (!rawReadSector(lba + d / 512, p + d)) { g_mRdErr++; g_mErrLba = lba + d / 512; return -1; }
  return (int32_t)size;
}
static int32_t mscWrite(uint32_t lba, uint32_t, uint8_t* buf, uint32_t size) {
  g_mWr++;
  uint32_t t0 = millis();
  for (uint32_t d = 0; d < size; d += 512) {
    if (!rawWriteSector(lba + d / 512, buf + d)) { g_mWrErr++; g_mErrLba = lba + d / 512; return -1; }
    g_mWrSectors++;
  }
  uint32_t dt = millis() - t0;
  if (dt > g_mWrMaxMs) g_mWrMaxMs = dt;
  return (int32_t)size;
}
static bool mscStartStop(uint8_t, bool, bool) { return true; }
static void tMsc() {
  digitalWrite(PIN_TFT_CS, HIGH);
  digitalWrite(PIN_TOUCH_CS, HIGH);
  uint64_t capBytes = sdCapacityRaw();   // đọc CSD thô trước khi thư viện khởi tạo thẻ
  if (capBytes < (8ULL << 20) || capBytes > (256ULL << 30)) { verdict(false, "đọc dung lượng thẻ từ CSD (thẻ không trả lời: rút cắm thẻ và cáp USB rồi thử lại)"); return; }
  uint32_t sectors = (uint32_t)(capBytes / 512);
  console().printf("  thẻ (CSD): %lu sector = %llu MB (không dùng thư viện SD, đọc/ghi sector thô)\n", (unsigned long)sectors, capBytes >> 20);
  console().println("  CHUYỂN SANG CHẾ ĐỘ Ổ ĐĨA USB. COM9 sẽ biến mất. Trên Windows sẽ hiện ổ mới: định dạng FAT32 rồi RÚT CÁP USB và cắm lại.");
  console().flush();
  delay(300);
  g_msc.vendorID("MotoECU");
  g_msc.productID("SD reader");
  g_msc.productRevision("1.0");
  g_msc.onRead(mscRead);
  g_msc.onWrite(mscWrite);
  g_msc.onStartStop(mscStartStop);
  g_msc.mediaPresent(true);
  g_msc.begin(sectors, 512);
  USB.productName("MotoECU SD reader");
  USB.begin();
  uint32_t last = 0;
  for (;;) {   // ở lại chế độ này cho đến khi rút cáp / reset; báo thống kê qua console (DevLink/WiFi vẫn chạy)
    delay(1000);
    uint32_t sig = g_mRd + g_mWr + g_mRdErr + g_mWrErr;
    if (sig != last) {
      last = sig;
      console().printf("[MSC] đọc %lu (lỗi %lu), ghi %lu lệnh/%lu sector (lỗi %lu), lba lỗi gần nhất %lu, lệnh ghi lâu nhất %lu ms, phản hồi ghi cuối 0x%02X\n",
                       (unsigned long)g_mRd, (unsigned long)g_mRdErr, (unsigned long)g_mWr, (unsigned long)g_mWrSectors,
                       (unsigned long)g_mWrErr, (unsigned long)g_mErrLba, (unsigned long)g_mWrMaxMs, (unsigned)g_mLastResp);
    }
  }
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
// Thử đèn nền (Q7 + PWM): màn TRẮNG toàn bộ, đổi độ rộng xung G15 từng bước 4 s. Nếu Q7 và dây đèn nền tốt thì độ sáng PHẢI tối dần
// khi xung hẹp lại và TẮT hẳn (màn gần đen) ở bước 0 %.
static bool g_blTest = false;
static void tBlSteps() {
  lcdFill(0xFFFF);
  ledcSetup(7, 12000, 9);
  ledcAttachPin(PIN_TFT_BL, 7);
  const int pct[] = {0, 2, 5, 10, 25, 50, 100, 0};
  for (int p : pct) {
    ledcWrite(7, (uint32_t)(511 * p / 100));
    Serial.printf("  >>> G15 PWM %3d %%  (màn trắng) - quan sát độ sáng 4 s\n", p);
    delay(4000);
  }
  ledcWrite(7, 0);
  ledcDetachPin(PIN_TFT_BL);
  drive(PIN_TFT_BL, LOW);
  Serial.println("  Xong. Báo lại: bước nào sáng nhất, bước nào tối nhất, 0 % có tắt hẳn không?");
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
  if (g_blTest) { tBlSteps(); return; }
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
      "  bltest   màn trắng + đổi độ rộng xung đèn nền G15 (0..100 %), kiểm tra Q7\n"
      "  lcdtest  khởi tạo ST7796 thẳng qua SPI, tô màu  (lcdtest inv = bật INVON)\n"
      "  kline    tự kiểm K-line B1-B5 (cần 12 V, K không nối xe)\n"
      "  ecu12    bật 12V_ECU 10 s\n"
      "  boot     thử ECU_BOOT (J1.12)      rst      thử ECU_RST (J1.10)\n"
      "  uart     vòng lại J1.8 → J1.6      cn1      vòng lại CN1\n"
      "  chg off | chg on                   poweroff thử thả G37\n"
      "  pwrbtn   thử logic giữ SW1 → tắt (không tắt thật)\n"
      "  sdprobe  nói chuyện SPI thẳng với thẻ SD + thử mount nhiều tốc độ\n"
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
  else if (c == "sdprobe") tSdProbe();
  else if (c == "sdformat yes") tSdFormat();
  else if (c == "sdmulti") tSdMulti();
  else if (c == "msc yes") tMsc();
  else if (c == "sdwrite yes") tSdWrite();
  else if (c == "sdtry yes") tSdTry();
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
  else if (c == "bltest") { g_blTest = true; tLcdTest(false); g_blTest = false; }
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
