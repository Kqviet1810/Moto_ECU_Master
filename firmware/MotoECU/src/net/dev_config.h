// dev_config.h - cấu hình liên lạc của thiết bị, lưu trong NVS (không nằm trong repo, không gửi đi đâu).
#pragma once
#include <Arduino.h>
#include "../link/link_server.h"

namespace moto {

struct DevConfig {
  bool ble;
  uint8_t wifi;       // link::NetWifi
  uint8_t usb;        // link::NetUsb
  bool devlink;       // kênh phát triển không dây, TẮT mặc định
  char name[20];      // MotoECU-XXXX (theo MAC)
  char key[10];       // mã ghép nối 8 ký tự
  char apPass[12];    // mật khẩu WiFi do thiết bị phát
  char ssid[33];      // WiFi nhà / hotspot điện thoại
  char pass[65];
  char devToken[33];  // mã bí mật DevLink (hex)
};

DevConfig& devConfig();          // nạp ở lần gọi đầu; sinh tên/mã ngẫu nhiên nếu chưa có
void devConfigSave();
void devConfigNewKey();          // đổi mã ghép nối, mật khẩu AP và mã DevLink (vô hiệu mọi máy đã ghép)
void devRandomText(char* out, size_t n, const char* alphabet);

}  // namespace moto
