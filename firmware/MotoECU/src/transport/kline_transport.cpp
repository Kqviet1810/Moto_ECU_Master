#include "kline_transport.h"

#ifdef ARDUINO
namespace moto {

static const uart_port_t kPort = UART_NUM_1;

void KLineTransport::delayMs(uint32_t ms) {
  if (ms == 0) { taskYIELD(); return; }
  vTaskDelay(pdMS_TO_TICKS(ms));
}

void KLineTransport::waitUntilUs(int64_t deadlineUs) {
  for (;;) {
    int64_t r = deadlineUs - esp_timer_get_time();
    if (r <= 0) return;
    if (r > 3000) vTaskDelay(1);   // còn > 3 ms: nhường CPU (tick 1 ms); phần cuối chờ bận để không trễ mốc
  }
}

bool KLineTransport::configure(uint32_t baud) {
  uart_config_t cfg = {};
  cfg.baud_rate = (int)baud;
  cfg.data_bits = UART_DATA_8_BITS;
  cfg.parity = UART_PARITY_DISABLE;
  cfg.stop_bits = UART_STOP_BITS_1;
  cfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
  cfg.source_clk = UART_SCLK_APB;
  if (!installed_) {
    if (uart_driver_install(kPort, 512, 0, 0, nullptr, 0) != ESP_OK) return false;
    installed_ = true;
  }
  if (uart_param_config(kPort, &cfg) != ESP_OK) return false;
  if (uart_set_pin(kPort, PIN_K_TX, PIN_K_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) != ESP_OK) return false;
  uart_set_rx_full_threshold(kPort, 1);          // mỗi byte vào ring ngay (độ trễ thấp cho việc gom khung theo khoảng nghỉ)
  uart_set_line_inverse(kPort, UART_SIGNAL_INV_DISABLE);
  uart_flush_input(kPort);
  baud_ = baud;
  return true;
}

void KLineTransport::release() {
  if (installed_) {
    uart_set_line_inverse(kPort, UART_SIGNAL_INV_DISABLE);
    uart_driver_delete(kPort);
    installed_ = false;
  }
}

int KLineTransport::lineLevel() {
  // Phải cấu hình UART trước: nếu chưa, IO21 chưa là ngõ vào và gpio_get_level luôn trả 0 → bộ dò báo nhầm "K kẹt thấp"
  // (phát hiện ở T5 ngày 2026-12-16; hwtest/kline_bench gọi configure() trước nên không bắt được lỗi này).
  if (!installed_ && !configure(KLINE_BAUD)) return -1;
  // [CẦN KIỂM T4] đọc mức chân RX (sau L9637D) kể cả khi chân đang gắn vào UART.
  return gpio_get_level((gpio_num_t)PIN_K_RX) ? 1 : 0;
}

void KLineTransport::idleHigh(uint32_t ms) {
  if (installed_) uart_set_line_inverse(kPort, UART_SIGNAL_INV_DISABLE);   // chắc chắn TX ở mức nghỉ (cao)
  delayMs(ms);
}

void KLineTransport::wakePulse(uint32_t lowMs, uint32_t highMs) {
  if (lowMs < 1 || lowMs > kMaxLowMs || highMs > kMaxHighMs) { rejected_++; return; }
  if (!installed_ && !configure(KLINE_BAUD)) { rejected_++; return; }
  uart_wait_tx_done(kPort, pdMS_TO_TICKS(50));
  uart_flush_input(kPort);
  // Kéo K xuống bằng cách đảo cực TX của chính UART (TX nghỉ = cao → đảo = thấp), khỏi phải gỡ/gắn lại chân.   [CẦN KIỂM T1]
  int64_t t0 = esp_timer_get_time();
  uart_set_line_inverse(kPort, UART_SIGNAL_TXD_INV);
  waitUntilUs(t0 + (int64_t)lowMs * 1000);
  uart_set_line_inverse(kPort, UART_SIGNAL_INV_DISABLE);
  int64_t t1 = esp_timer_get_time();
  waitUntilUs(t1 + (int64_t)highMs * 1000);
  uart_flush_input(kPort);   // xung tự gây ra break/byte rác ở RX
  pulses_++;
}

size_t KLineTransport::write(const uint8_t* d, size_t n) {
  if (!installed_ && !configure(KLINE_BAUD)) return 0;
  int w = uart_write_bytes(kPort, (const char*)d, n);
  return w < 0 ? 0 : (size_t)w;
}

int KLineTransport::readByte(uint32_t timeoutMs) {
  if (!installed_) { delayMs(timeoutMs); return -1; }
  uint8_t b;
  int r = uart_read_bytes(kPort, &b, 1, pdMS_TO_TICKS(timeoutMs));
  return r == 1 ? (int)b : -1;
}

void KLineTransport::flushRx() {
  if (installed_) uart_flush_input(kPort);
}

}  // namespace moto
#endif  // ARDUINO
