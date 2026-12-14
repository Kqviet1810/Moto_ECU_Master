// kline_bench.h - tự kiểm trên BÀN cho KLineTransport (docs/06, mục 4 – nhóm A). Chạy bằng lệnh Serial (xem MotoECU.ino).
//
// Cách đo: dùng chính chân RX (IO21, SAU L9637D) làm "máy đo": ngắt GPIO ghi thời điểm từng cạnh trên dây K bằng đồng hồ µs.
// Vì vậy bài kiểm tra đi qua cả L9637D, chứ không chỉ kiểm chân ESP32. Cần cấp 12 V cho L9637D (VS) và để K KHÔNG nối vào xe.
// Bench chỉ phát byte trung tính (0x55, 0xAA, 0x01...) và xung 70/120 ms; không phát khung Honda nào.
// Kết quả là gợi ý sơ bộ: vẫn phải xác nhận bằng logic analyzer/oscilloscope trước khi nối xe.
#pragma once
#include "kline_transport.h"

#ifdef ARDUINO
namespace moto {

namespace bench_detail {
static const int kMaxEdges = 64;
static volatile int64_t g_edgeT[kMaxEdges];
static volatile uint8_t g_edgeV[kMaxEdges];
static volatile int g_nEdges = 0;
static void IRAM_ATTR onEdge(void*) {
  int i = g_nEdges;
  if (i < kMaxEdges) {
    g_edgeT[i] = esp_timer_get_time();
    g_edgeV[i] = (uint8_t)gpio_get_level((gpio_num_t)PIN_K_RX);
    g_nEdges = i + 1;
  }
}
static void startCapture() {
  g_nEdges = 0;
  attachInterruptArg(PIN_K_RX, onEdge, nullptr, CHANGE);
}
static void stopCapture() { detachInterrupt(PIN_K_RX); }
}  // namespace bench_detail

// Trả số bài KHÔNG đạt (0 = tất cả đạt).
inline int klineBench(KLineTransport& k, Print& out) {
  using namespace bench_detail;
  int fails = 0;
  auto verdict = [&](bool ok, const char* what) { out.printf("  [%s] %s\n", ok ? "ĐẠT" : "TRƯỢT", what); if (!ok) fails++; };
  out.println("=== KLINE BENCH (K không được nối vào xe; L9637D phải có 12 V) ===");
  out.printf("UART1 TX=IO%d RX=IO%d, baud %d\n", PIN_K_TX, PIN_K_RX, KLINE_BAUD);
  if (!k.configure(KLINE_BAUD)) { out.println("  [TRƯỢT] configure() thất bại"); return 1; }
  k.idleHigh(50);

  // B1: mức nghỉ
  int lv = 0;
  for (int i = 0; i < 5; i++) { lv += k.lineLevel(); k.delayMs(5); }
  verdict(lv == 5, "B1 mức nghỉ của K = CAO (nếu trượt: thiếu 12 V cho L9637D, R34 hở, hoặc K đang bị kéo thấp)");

  // B2: xung đánh thức 70/120 ms, 5 lần, đo cạnh xuống/lên trên dây K
  double minLo = 1e9, maxLo = -1e9, minTot = 1e9, maxTot = -1e9;
  int good = 0;
  for (int rep = 0; rep < 5; rep++) {
    k.idleHigh(300);
    startCapture();
    int64_t a = esp_timer_get_time();
    k.wakePulse(70, 120);
    int64_t b = esp_timer_get_time();
    stopCapture();
    if (g_nEdges >= 2 && g_edgeV[0] == 0 && g_edgeV[1] == 1) {
      double lo = (g_edgeT[1] - g_edgeT[0]) / 1000.0;
      double tot = (b - a) / 1000.0;
      if (lo < minLo) minLo = lo;
      if (lo > maxLo) maxLo = lo;
      if (tot < minTot) minTot = tot;
      if (tot > maxTot) maxTot = tot;
      good++;
    }
  }
  out.printf("  pha thấp đo được: %.2f..%.2f ms (mục tiêu 70 ±1,5); cả xung gọi hàm: %.2f..%.2f ms (mục tiêu 190 ±2,5)\n",
             good ? minLo : 0.0, good ? maxLo : 0.0, good ? minTot : 0.0, good ? maxTot : 0.0);
  verdict(good == 5, "B2a thấy đủ cạnh xuống→lên trên dây K ở cả 5 lần (nếu trượt: TX không kéo được K, kiểm tra IO17/L9637D)");
  verdict(good == 5 && minLo >= 68.5 && maxLo <= 71.5, "B2b độ rộng pha thấp 70 ms ±1,5");
  verdict(good == 5 && minTot >= 187.5 && maxTot <= 192.5, "B2c tổng thời gian xung 190 ms ±2,5");
  verdict(k.rejected() == 0, "B2d không có xung nào bị từ chối");

  // B3: tốc độ baud. Phát 0x55 → trên dây có cạnh cách đều 1 bit; đo qua cạnh thật trên K
  k.idleHigh(50);
  k.flushRx();
  startCapture();
  const uint8_t pat = 0x55;
  k.write(&pat, 1);
  k.delayMs(20);
  stopCapture();
  int n = g_nEdges;
  if (n >= 8) {
    double bit = (double)(g_edgeT[n - 1] - g_edgeT[0]) / (n - 1);
    out.printf("  %d cạnh, bề rộng bit trung bình %.2f µs (mục tiêu %.2f ±2%%)\n", n, bit, 1e6 / KLINE_BAUD);
    double err = (bit - 1e6 / KLINE_BAUD) / (1e6 / KLINE_BAUD);
    verdict(err > -0.02 && err < 0.02, "B3 tốc độ 10400 baud ±2%");
  } else {
    out.printf("  chỉ thấy %d cạnh\n", n);
    verdict(false, "B3 tốc độ 10400 baud (không đo được: thiếu cạnh)");
  }

  // B4: echo: mọi byte phát ra phải quay lại RX, đúng thứ tự, không thêm byte
  k.idleHigh(50);
  k.flushRx();
  const uint8_t tx[5] = {0x55, 0xAA, 0x01, 0x02, 0x03};
  k.write(tx, 5);
  uint8_t rx[8];
  int got = 0;
  for (int i = 0; i < 8; i++) {
    int b = k.readByte(i == 0 ? 30 : 10);
    if (b < 0) break;
    rx[got++] = (uint8_t)b;
  }
  bool same = (got == 5);
  for (int i = 0; same && i < 5; i++) same = (rx[i] == tx[i]);
  out.printf("  gửi 5 byte, nhận lại %d byte\n", got);
  verdict(same, "B4 echo đủ 5 byte, đúng thứ tự, không dư (nếu trượt: L9637D không phản hồi RX hoặc thiếu pull-up R34)");

  // B5: sau xung phải sạch
  k.idleHigh(300);
  k.wakePulse(70, 120);
  verdict(k.readByte(5) < 0, "B5 không còn byte rác trong bộ đệm sau xung đánh thức");

  out.printf("=== KẾT QUẢ: %s (%d bài trượt) ===\n", fails ? "TRƯỢT" : "ĐẠT", fails);
  out.println("Các bài đạt ở đây CHƯA thay cho logic analyzer; B1-B5 chưa kiểm chập K-GND (T4) – làm tay theo docs/06.");
  return fails;
}

}  // namespace moto
#endif  // ARDUINO
