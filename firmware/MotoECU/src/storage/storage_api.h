// storage_api.h - cầu nối giữa giao thức web (luồng "link") và Store (luồng loop(), cùng luồng với màn hình để không tranh bus SPI).
// Luồng link chỉ xếp yêu cầu vào hàng đợi và lấy câu trả lời; mọi truy cập thẻ nhớ nằm trong run() ở luồng loop().
// C++ thuần, kiểm thử được trên PC. Giao thức: docs/11 (mục "Lưu trữ"). Mọi thông điệp có "t":"st","op":"...", echo "rq" nếu có.
//
//   info                              dung lượng, số xe / phiên, đang ghi hay không
//   veh   {skip}                      danh sách xe, mỗi lần tối đa 3
//   ses   {vid, skip}                 phiên của một xe (vid "" = chưa ra xe), mới nhất trước, mỗi lần tối đa 5
//   files {vid, seq}                  các tệp trong một phiên
//   get   {vid, seq, f, off}          đọc từng đoạn tệp (base64 + CRC32 của đoạn); seq = 0 → tệp cấp xe (vehicle.jsn, profile.jsn, changes.log)
//   pin   {vid, seq, on}              ghim / bỏ ghim
//   del   {vid, seq}                  xóa một phiên
//   delveh {vid}                      xóa cả xe
//   ren   {vid, name}                 đổi tên xe ("Xe của tôi")
//   fmt   {confirm:"FORMAT"}          xóa sạch dữ liệu của máy
//   sim   {on}                        có ghi cả phiên ECU mô phỏng hay không
// KHÔNG có lệnh nào ghi vào ECU; lệnh sửa / xóa chỉ chạm tới thẻ nhớ và bị từ chối khi đang ghi một phiên.
#pragma once
#include <atomic>
#include <stddef.h>
#include <stdint.h>
#include "recorder.h"
#include "store.h"

namespace moto {
namespace store {

static const size_t kApiReqCap = 240;
static const size_t kApiRespCap = 719;   // = link::kOutCap - 1
static const int kApiQueue = 4;
static const int kVehPage = 3;
static const int kSesPage = 5;
static const size_t kGetChunk = 360;
static const int kDevClient = 100;   // id máy khách của DevLink (công cụ phát triển); id nhỏ hơn là của giao thức web (link::Server)

class StorageApi {
 public:
  typedef void (*SimFn)(void* user, bool on);

  StorageApi(Store& st, Recorder* rec);
  void setSimHook(SimFn fn, void* user) { simFn_ = fn; simUser_ = user; }
  void setMedia(const char* media) { media_ = media; }   // "sd" | "flash"

  // --- luồng link ---
  bool submit(int client, const char* line);                 // false = hàng đợi đầy. An toàn khi nhiều luồng cùng gửi (link, DevLink)
  int poll(int* client, char* out, size_t cap);              // >0: độ dài một dòng JSON; 0 = chưa có. CHỈ luồng link gọi (id < kDevClient)
  int pollDev(char* out, size_t cap);                        // như poll() nhưng cho id >= kDevClient. CHỈ luồng DevLink gọi

  // --- luồng loop(): xử lý tối đa một yêu cầu mỗi lần gọi; true nếu đã làm gì đó ---
  bool run();

  struct Req { int client; char line[kApiReqCap]; };
  struct Resp { int client; char text[kApiRespCap + 1]; };

 private:
  void handle(int client, const char* line, Resp& out);
  void fail(Resp& out, const char* op, long rq, const char* err);
  void okOnly(Resp& out, const char* op, long rq, bool ok);

  Store& st_;
  Recorder* rec_;
  const char* media_;
  SimFn simFn_;
  void* simUser_;
  Req req_[kApiQueue];
  Resp resp_[kApiQueue], respD_[kApiQueue];   // hai vòng trả lời: mỗi vòng một luồng đọc → vẫn một-ghi-một-đọc, không khóa
  std::atomic<uint8_t> reqW_, reqR_, respW_, respR_, respDW_, respDR_;
  std::atomic_flag subLock_;                    // nhiều luồng gửi yêu cầu (luồng đọc yêu cầu chỉ có run())
};

// base64 (RFC 4648, có đệm '='). Trả số ký tự ghi, 0 nếu out không đủ.
size_t base64Encode(const uint8_t* in, size_t n, char* out, size_t cap);

}  // namespace store
}  // namespace moto
