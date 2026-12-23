// updater.h - cập nhật firmware ngay trên thiết bị: từ thẻ SD (tệp .ocfw) hoặc qua WiFi (GitHub Releases).
// Giao diện chỉ gọi updatePost() và đọc updateGet(); mọi việc nặng chạy ở đây (WiFi: một luồng riêng; SD: từng bước trong loop()).
// Chữ ký, số bản, SHA-256 do FwInstaller kiểm; bản mới hỏng khi khởi động thì devBootCheck tự quay về bản cũ.
#pragma once
#include <stdint.h>

namespace moto {

enum UpdState : uint8_t {
  US_IDLE = 0,
  US_CHECKING,     // đang hỏi latest.json / đang quét thẻ SD
  US_UPTODATE,     // đã là bản mới nhất
  US_AVAILABLE,    // có bản mới, chờ người dùng đồng ý
  US_INSTALLING,   // đang tải/ghi (không được tắt nguồn)
  US_DONE,         // đã ghi xong, sắp khởi động lại
  US_ERROR,
  US_READY,        // đã tải ngầm xong và kiểm đủ, nằm sẵn ở khe còn lại, chờ người dùng bấm Cập nhật
  US_BGLOAD        // đang tải ngầm (không chặn gì; Hủy hoặc ECU kết nối thì dừng)
};
enum UpdSrc : uint8_t { USRC_NONE = 0, USRC_WIFI, USRC_SD };
enum UpdErr : uint8_t {
  UE_NONE = 0,
  UE_NO_WIFI,    // chưa nối WiFi nhà
  UE_NET,        // không tải được (mạng / máy chủ)
  UE_NO_SD,      // không có thẻ SD
  UE_NO_FILE,    // thẻ không có tệp cập nhật
  UE_FORMAT,     // không phải gói cập nhật của máy này
  UE_SIG,        // sai chữ ký
  UE_OLD,        // không mới hơn bản đang chạy
  UE_SIZE,       // hỏng / thiếu / thừa dữ liệu
  UE_FLASH,      // lỗi ghi flash
  UE_HASH,       // tệp hỏng
  UE_MEM         // không đủ bộ nhớ cho kết nối bảo mật
};
enum UpdReq : uint8_t { UR_NONE = 0, UR_CHECK_WIFI, UR_SCAN_SD, UR_INSTALL, UR_CANCEL, UR_CLOSE, UR_AUTO_ON, UR_AUTO_OFF, UR_LATER };

struct UpdStatus {
  uint8_t state, src, err;
  uint8_t pct;            // 0..100 khi đang cài / tải ngầm
  uint8_t autoOn;         // tự kiểm tra bản mới + tải ngầm (lưu trong NVS, mặc định bật)
  uint8_t notice;         // 1 = đã tải sẵn và chưa bấm Để sau
  char cur[12], next[12]; // "1.1.0"; next rỗng nếu chưa biết
};

struct UpdHooks {
  void (*beforeFlash)();   // ngắt ECU trước khi ghi flash (gọi 1 lần, từ luồng cập nhật hoặc loop)
  void (*sdBusEnter)();    // mượn bus SPI từ màn hình (chung với thẻ SD); trả bằng sdBusLeave
  void (*sdBusLeave)();
  const char* fw;          // kFwVersion
  bool (*canBackground)(); // false khi đang đọc ECU: không được tải ngầm, đang tải thì dừng (nullptr = luôn được)
};

void updateInit(const UpdHooks& h);
void updatePost(UpdReq r);           // từ luồng giao diện / loop()
void updateTick(uint32_t nowMs);     // gọi mỗi vòng loop(), SAU storageFrameEnd() (bus SPI đang ở màn hình)
void updateGet(UpdStatus& s);
bool updateBusy();                   // đang tải/ghi: không được tắt nguồn, không đổi trang kết nối

}  // namespace moto
