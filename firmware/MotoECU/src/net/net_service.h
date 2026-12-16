// net_service.h - điều phối liên lạc: một luồng "link" duy nhất chạy giao thức web trên mọi đường
// (USB serial, BLE, WebSocket qua WiFi/USB mạng, USB MIDI), cùng lệnh cấu hình gõ trên console.
#pragma once
#include "../link/link_server.h"
#include "../services/ecu_service.h"

namespace moto {

struct NetHooks {
  EcuService* svc;
  void (*ecuCommand)(link::EcuCmd c);   // gọi từ luồng link; chỉ nên xếp hàng rồi xử lý ở loop()
  const char* fw;
};

// Gọi trước mọi lần in: đặt cổng console (và bật chế độ USB TinyUSB nếu cấu hình chọn).
void netConsoleBegin();
void netBegin(const NetHooks& h);
// Phím lệnh một ký tự gõ trên console (dòng '{...}' và ':...' đã được xử lý riêng). -1 nếu không có.
int netReadKey();
// Địa chỉ ghép nối để hiện mã QR (chứa mã ghép nối: chỉ hiện trên màn hình/console của chính thiết bị).
void netPairUrl(char* out, size_t n);
// Địa chỉ trang do chính thiết bị phát (rỗng nếu chưa có WiFi), chuỗi QR để vào WiFi của thiết bị (rỗng nếu không
// phát WiFi), và dòng "tên + mã" để in dưới mã QR.
void netLocalUrl(char* out, size_t n);
void netWifiQr(char* out, size_t n);
const char* netIdentText();
// Bật/tắt WiFi do thiết bị phát rồi khởi động lại (nút BOOT giữ lâu).
void netToggleAp();

}  // namespace moto
