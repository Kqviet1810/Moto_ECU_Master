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
  // Lưu trữ (tùy chọn, null = không có): gọi từ luồng link; yêu cầu được xếp hàng và xử lý ở loop().
  bool (*storageSubmit)(int client, const char* line);
  int (*storagePoll)(int* client, char* out, size_t cap);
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
// Bật/tắt WiFi do thiết bị phát, áp dụng ngay (nút BOOT giữ lâu).
void netToggleAp();
bool netTakeSweepRequest();   // true một lần sau khi người dùng gõ ":sweep" (quét 0x00..0xFF ở lần kết nối kế tiếp, không lưu cấu hình)

// Cho màn hình cảm ứng (HMI): đọc trạng thái và áp dụng cấu hình giống các lệnh ':' trên console. Không có mật khẩu nào đi ra:
// chỉ cho biết đã lưu mật khẩu WiFi nhà hay chưa.
struct NetStatus {
  bool ble, devlink, passSet;
  uint8_t wifi, usb;            // link::NetWifi, link::NetUsb (đã lưu, có hiệu lực sau khi khởi động lại)
  uint8_t wifiState;            // 0 tắt, 1 phát, 2 đang vào, 3 đã vào, 4 không vào được
  uint8_t clients;              // số máy đang xem (serial, Bluetooth, MIDI, WebSocket)
  char name[20], key[10], ssid[33], ip[20];
};
void netStatus(NetStatus& s);
struct NetChange {
  int8_t ble, wifi, usb, devlink;   // -1 = giữ nguyên
  bool hasSsid, hasPass;
  char ssid[33], pass[65];
};
// Lưu cấu hình. WiFi và DevLink áp dụng NGAY, không khởi động lại (làm trong luồng link); Bluetooth và cổng USB tạm thời vẫn cần
// khởi động lại (NA_REBOOT). NA_INVALID = không hợp lệ (WiFi nhà thiếu tên hoặc mật khẩu ngắn hơn 8 ký tự), chưa lưu gì.
enum NetApplyResult : uint8_t { NA_INVALID, NA_LIVE, NA_REBOOT };
NetApplyResult netApply(const NetChange& c);
// Đổi mã ghép nối, mật khẩu WiFi phát và mã DevLink; ngắt các máy đang nối; không khởi động lại.
void netNewKey();
// Đặt về cài đặt gốc: xóa WiFi, mã ghép nối, mã DevLink, chế độ USB rồi khởi động lại. KHÔNG đụng dữ liệu trên thẻ SD.
void netFactoryReset();

}  // namespace moto
