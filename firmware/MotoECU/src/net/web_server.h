// web_server.h - máy chủ HTTP trên thiết bị: phát trang web đã nén trong flash và WebSocket /ws.
#pragma once
#include <Arduino.h>

namespace moto {

struct WsEvents {
  void (*open)(int fd, bool trusted);
  void (*data)(int fd, const uint8_t* d, size_t n);
  void (*closed)(int fd);
};

// usbNetIp: địa chỉ của thiết bị trên USB mạng (0 nếu không dùng).
bool webStart(const WsEvents& ev, uint32_t usbNetIp);
// Gọi từ một luồng bất kỳ. droppable: bỏ khung nếu khung trước còn chưa gửi xong.
bool webSend(int fd, const uint8_t* d, size_t n, bool droppable);

}  // namespace moto
