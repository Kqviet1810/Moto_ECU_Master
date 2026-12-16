// usb_gadget.h - các chế độ cổng USB-C.
//   serial : USB Serial/JTAG sẵn có của chip (mặc định, nạp code bình thường) → Web Serial / WebUSB
//   net    : USB CDC + card mạng NCM → mở trang bằng trình duyệt qua dây (kể cả iPhone)
//   midi   : USB CDC + USB MIDI → Web MIDI
// Hai chế độ sau dùng TinyUSB, chỉ áp dụng khi khởi động. Không đủ endpoint để bật NCM và MIDI cùng lúc.
#pragma once
#include <Arduino.h>

namespace moto {

// Bật chế độ TinyUSB. Trả về cổng nối tiếp USB mới cho console, nullptr nếu giữ nguyên chế độ serial.
Stream* usbGadgetStart(uint8_t mode /* link::NetUsb */);
uint32_t usbNetIp();                                     // IP của thiết bị trên USB mạng (0 nếu không ở chế độ net)
int usbMidiRead(uint8_t* out, size_t max);               // byte đã giải gói từ SysEx
bool usbMidiSend(const uint8_t* d, size_t n);
bool usbMidiConnected();

}  // namespace moto
