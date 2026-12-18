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
// Dừng/khởi động lại máy chủ khi WiFi bật/tắt lúc đang chạy (gọi từ luồng link). webStart gọi lại khi đang chạy thì không làm gì.
void webStop();
bool webRunning();
void webClose(int fd);   // đóng một kết nối (ví dụ sau khi đổi mã ghép nối)

}  // namespace moto
