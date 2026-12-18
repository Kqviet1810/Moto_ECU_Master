// ble_nus.h - Bluetooth LE: dịch vụ kiểu Nordic UART (cùng UUID với web/js/transports/webbluetooth.js).
#pragma once
#include <Arduino.h>

namespace moto {

struct BleEvents {
  void (*open)();
  void (*data)(const uint8_t* d, size_t n);
  void (*closed)();
};

// Bật Bluetooth: lần đầu thì dựng ngăn xếp BLE, các lần sau chỉ phát quảng bá lại. false nếu firmware không kèm BLE.
// Gọi được lúc đang chạy (từ luồng link), không cần khởi động lại.
bool bleStart(const char* name, const BleEvents& ev);
// Tắt Bluetooth KHÔNG gỡ ngăn xếp (gỡ rồi dựng lại làm phân mảnh heap): ngừng quảng bá và ngắt mọi máy đang nối.
void bleStop();
void bleDisconnectAll();   // chỉ ngắt các máy đang nối (vẫn quảng bá): dùng khi đổi mã ghép nối
bool bleSend(const uint8_t* d, size_t n);               // tự cắt theo MTU

}  // namespace moto
