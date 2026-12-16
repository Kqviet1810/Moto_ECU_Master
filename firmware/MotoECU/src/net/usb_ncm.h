// usb_ncm.h - card mạng USB (CDC-NCM): đăng ký giao diện, nối với lwIP, cấp DHCP cho máy cắm dây.
#pragma once
#include <stdint.h>

namespace moto {

void usbNcmRegister(const uint8_t mac[6]);   // trước USB.begin()
void usbNcmStartNetif();                     // sau USB.begin()
uint32_t usbNcmIp();                         // 192.168.7.1 khi đã bật, 0 nếu chưa

}  // namespace moto
