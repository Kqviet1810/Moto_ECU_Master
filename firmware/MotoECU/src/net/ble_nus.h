// ble_nus.h - Bluetooth LE: dịch vụ kiểu Nordic UART (cùng UUID với web/js/transports/webbluetooth.js).
#pragma once
#include <Arduino.h>

namespace moto {

struct BleEvents {
  void (*open)();
  void (*data)(const uint8_t* d, size_t n);
  void (*closed)();
};

bool bleStart(const char* name, const BleEvents& ev);   // false nếu firmware không kèm BLE
bool bleSend(const uint8_t* d, size_t n);               // tự cắt theo MTU

}  // namespace moto
