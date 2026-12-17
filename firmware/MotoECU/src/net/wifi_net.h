// wifi_net.h - WiFi: tự phát (AP), hoặc vào WiFi nhà / hotspot điện thoại (STA, có AP dự phòng), mDNS, DNS cho AP.
#pragma once
#include <Arduino.h>
#include <IPAddress.h>
#include "dev_config.h"

namespace moto {

void wifiStart(const DevConfig& c, bool bleActive);   // gọi một lần lúc khởi động; wifi = off thì không làm gì
void wifiPoll();                                      // gọi đều đặn từ một luồng
bool wifiRunning();
bool wifiApActive();
IPAddress wifiApIp();
// Địa chỉ để người dùng mở: IP của STA nếu đã vào mạng, nếu không thì IP của AP; "" nếu chưa có.
void wifiIpText(char* out, size_t n);
int wifiRssi();
// Trạng thái thực tế: 0 tắt, 1 đang phát WiFi, 2 đang vào WiFi nhà, 3 đã vào, 4 không vào được (đang dùng WiFi phát dự phòng).
uint8_t wifiState();

}  // namespace moto
