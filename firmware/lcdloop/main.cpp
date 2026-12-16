// lcdloop - firmware thử màn hình ST7796U chạy VÔ HẠN (không tự tắt), không dùng LovyanGFX.
// Build: pio run -e lcdloop -t upload
// Mỗi chu kỳ: reset cứng (G18) -> khởi tạo ST7796 -> tô đỏ, xanh lá, xanh dương, trắng, đen -> 8 vạch màu -> lặp lại.
// Đèn nền (G15) luôn CAO. Phím Serial 115200: i = đảo INVERT, s = SPI 1 MHz <-> 10 MHz, m = SPI mode 0 <-> 3.
// Mục đích: đứng đo bằng đồng hồ/oscilloscope tại FPC chân 9 (CS), 10 (DC), 11 (SCL), 13 (SDI), 15 (RESET) khi tín hiệu đang chạy liên tục.
#include <Arduino.h>
#include <SPI.h>

#include "config/board_pins.h"

static bool g_invert = false;
static bool g_slow = false;
static bool g_mode3 = false;
static uint32_t g_cycle = 0;

static void begin() {
  SPI.beginTransaction(SPISettings(g_slow ? 1000000 : 10000000, MSBFIRST, g_mode3 ? SPI_MODE3 : SPI_MODE0));
}
static void cmd(uint8_t c, const uint8_t* d = nullptr, size_t n = 0) {
  begin();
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
static void window() {
  static const uint8_t ca[] = {0x00, 0x00, 0x01, 0x3F};  // cột 0..319
  static const uint8_t ra[] = {0x00, 0x00, 0x01, 0xDF};  // hàng 0..479
  cmd(0x2A, ca, 4);
  cmd(0x2B, ra, 4);
}
static void rowFill(uint8_t* buf, size_t bytes, uint16_t c) {
  for (size_t i = 0; i < bytes; i += 2) { buf[i] = c >> 8; buf[i + 1] = c & 0xFF; }
}
static void fill(uint16_t c) {
  window();
  static uint8_t buf[640];  // một hàng 320 pixel
  rowFill(buf, sizeof(buf), c);
  begin();
  digitalWrite(PIN_TFT_CS, LOW);
  digitalWrite(PIN_TFT_DC, LOW);
  SPI.transfer(0x2C);
  digitalWrite(PIN_TFT_DC, HIGH);
  for (int r = 0; r < 480; r++) SPI.writeBytes(buf, sizeof(buf));
  digitalWrite(PIN_TFT_CS, HIGH);
  SPI.endTransaction();
}
static void bars() {
  static const uint16_t col[8] = {0xF800, 0xFFE0, 0x07E0, 0x07FF, 0x001F, 0xF81F, 0xFFFF, 0x0000};
  window();
  static uint8_t buf[640];
  begin();
  digitalWrite(PIN_TFT_CS, LOW);
  digitalWrite(PIN_TFT_DC, LOW);
  SPI.transfer(0x2C);
  digitalWrite(PIN_TFT_DC, HIGH);
  for (int r = 0; r < 480; r++) {
    rowFill(buf, sizeof(buf), col[r / 60]);
    SPI.writeBytes(buf, sizeof(buf));
  }
  digitalWrite(PIN_TFT_CS, HIGH);
  SPI.endTransaction();
}
static void initPanel() {
  digitalWrite(PIN_TFT_RST, HIGH);
  delay(10);
  digitalWrite(PIN_TFT_RST, LOW);
  delay(20);
  digitalWrite(PIN_TFT_RST, HIGH);
  delay(150);
  cmd(0x01); delay(150);  // SWRESET
  cmd(0x11); delay(150);  // SLPOUT
  { const uint8_t d[] = {0xC3}; cmd(0xF0, d, 1); }
  { const uint8_t d[] = {0x96}; cmd(0xF0, d, 1); }
  { const uint8_t d[] = {0x48}; cmd(0x36, d, 1); }  // MADCTL
  { const uint8_t d[] = {0x55}; cmd(0x3A, d, 1); }  // 16 bit/pixel
  { const uint8_t d[] = {0x01}; cmd(0xB4, d, 1); }
  { const uint8_t d[] = {0x80, 0x02, 0x3B}; cmd(0xB6, d, 3); }
  { const uint8_t d[] = {0x40, 0x8A, 0x00, 0x00, 0x29, 0x19, 0xA5, 0x33}; cmd(0xE8, d, 8); }
  { const uint8_t d[] = {0x06}; cmd(0xC1, d, 1); }
  { const uint8_t d[] = {0xA7}; cmd(0xC2, d, 1); }
  { const uint8_t d[] = {0x18}; cmd(0xC5, d, 1); }
  { const uint8_t d[] = {0xF0, 0x09, 0x0B, 0x06, 0x04, 0x15, 0x2F, 0x54, 0x42, 0x3C, 0x17, 0x14, 0x18, 0x1B}; cmd(0xE0, d, 14); }
  { const uint8_t d[] = {0xE0, 0x09, 0x0B, 0x06, 0x04, 0x03, 0x2B, 0x43, 0x42, 0x3B, 0x16, 0x14, 0x17, 0x1B}; cmd(0xE1, d, 14); }
  { const uint8_t d[] = {0x3C}; cmd(0xF0, d, 1); }
  { const uint8_t d[] = {0x69}; cmd(0xF0, d, 1); }
  cmd(g_invert ? 0x21 : 0x20);  // INVON / INVOFF
  cmd(0x13);                    // NORON
  cmd(0x29); delay(50);         // DISPON
}

void setup() {
  pinMode(PIN_PWR_HOLD, OUTPUT);
  digitalWrite(PIN_PWR_HOLD, HIGH);  // giữ nguồn 3,3 V: việc đầu tiên
  Serial.begin(115200);
  pinMode(PIN_SD_CS, OUTPUT);    digitalWrite(PIN_SD_CS, HIGH);
  pinMode(PIN_TOUCH_CS, OUTPUT); digitalWrite(PIN_TOUCH_CS, HIGH);
  pinMode(PIN_TFT_CS, OUTPUT);   digitalWrite(PIN_TFT_CS, HIGH);
  pinMode(PIN_TFT_DC, OUTPUT);   digitalWrite(PIN_TFT_DC, HIGH);
  pinMode(PIN_TFT_RST, OUTPUT);  digitalWrite(PIN_TFT_RST, HIGH);
  pinMode(PIN_TFT_BL, OUTPUT);   digitalWrite(PIN_TFT_BL, HIGH);  // đèn nền sáng liên tục
  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI);
  delay(1500);
  Serial.println("[LCDLOOP] chạy vô hạn. Phím: i = đảo INVERT, s = đổi tốc độ SPI, m = đổi mode SPI.");
}

void loop() {
  while (Serial.available()) {
    int k = Serial.read();
    if (k == 'i') g_invert = !g_invert;
    else if (k == 's') g_slow = !g_slow;
    else if (k == 'm') g_mode3 = !g_mode3;
  }
  Serial.printf("[LCDLOOP] chu kỳ %u: SPI %s, mode %d, INVERT=%s, đèn nền=CAO\n", (unsigned)++g_cycle, g_slow ? "1 MHz" : "10 MHz",
                g_mode3 ? 3 : 0, g_invert ? "bật" : "tắt");
  initPanel();
  const uint16_t colors[] = {0xF800, 0x07E0, 0x001F, 0xFFFF, 0x0000};
  for (uint16_t c : colors) {
    fill(c);
    delay(1200);
  }
  bars();
  delay(2500);
}
