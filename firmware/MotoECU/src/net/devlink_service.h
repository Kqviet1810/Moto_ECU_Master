// devlink_service.h - DevLink trên ESP32: máy chủ TCP cổng 3333 (docs/13_devlink.md) + lưới an toàn khi nạp qua mạng.
#pragma once
#include <Arduino.h>
#include "../dev/trace.h"

namespace moto {

// Gọi ĐẦU TIÊN trong setup() (ngay sau khi giữ nguồn): nếu firmware vừa nạp qua mạng cứ khởi động lại liên tục
// thì tự quay về bản trước.
void devBootCheck();
// Gọi đều đặn trong loop(): chạy ổn 30 s thì xác nhận bản đang chạy là tốt.
void devHealthTick();
// Bộ cập nhật tại chỗ vừa ghi xong bản mới: đánh dấu "chưa khỏe" (quay về bản cũ nếu bản mới hỏng khi khởi động).
void devMarkUpdatePending();

struct DevHooks {
  void (*flashStart)();   // ngắt ECU, báo người dùng trước khi ghi flash (chạy trong luồng DevLink)
  const char* fw;
  bool usbNet;            // card mạng USB đã chạy (để DevLink chạy được cả khi tắt WiFi)
  dev::Tracer* trace;     // luồng vết ECU (null = không có)
  bool (*stSubmit)(const char* line);          // thẻ nhớ: gửi yêu cầu {"t":"st",...} (null = không có thẻ nhớ)
  int (*stPoll)(char* out, size_t cap);        // lấy một dòng trả lời; 0 = chưa có
};
void devlinkStart(const DevHooks& h);   // không làm gì nếu DevLink đang tắt hoặc chưa có đường mạng nào
bool devlinkRunning();
// Bật/tắt theo cấu hình hiện tại KHÔNG khởi động lại: mở/đóng cổng 3333 (tác vụ tạo ở lần bật đầu, sau đó chỉ nằm chờ). Gọi từ luồng link.
void devlinkApply();
void devlinkKick();   // ngắt phiên đang nối (ví dụ sau khi đổi mã DevLink)

}  // namespace moto
