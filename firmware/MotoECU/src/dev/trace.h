// trace.h - luồng VẾT (trace) cho DevLink: mọi khung TX/RX trên dây K, xung đánh thức, thay đổi trạng thái dò, bố cục giải mã đang dùng
// và từng giá trị đã giải mã (kèm payload hex đã dùng để giải mã). Mục đích: để Claude (qua tools/dev/devlink.mjs) đọc được CUỘC TRÒ CHUYỆN
// thật giữa thiết bị và ECU rồi đối chiếu số giải mã với giá trị tham chiếu, từ đó xác nhận / hiệu chuẩn bố cục. Chỉ dùng khi phát triển.
//
// Định dạng: mỗi bản ghi là MỘT dòng JSON (k = loại). Đồng hồ t = mili-giây của đường truyền (ECU mô phỏng chạy theo đồng hồ ảo).
//   start  bắt đầu / bắt đầu lại luồng        link  trạng thái dò + kết quả chấm bố cục (chỉ khi có thay đổi)
//   tx rx  khung trên dây K (hex đầy đủ)       lay   bố cục giải mã đang dùng: từng trường byte → tín hiệu, hệ số, độ tin cậy
//   pulse  xung đánh thức                      val   một lần giải mã: payload hex + giá trị từng tín hiệu
//   mark   đánh dấu đầu phiên                  drop  số bản ghi đã mất vì vòng đầy
// Luồng: ECU ghi (frameTap / onStep), luồng DevLink đọc (read). Vòng đệm một-ghi-một-đọc, không khóa; tắt thì gần như không tốn gì.
#pragma once
#include <atomic>
#include <stddef.h>
#include <stdint.h>
#include "../core/signal_registry.h"
#include "../transport/frame_log.h"
#include "../ui/ecu_data.h"

namespace moto {
namespace dev {

class Tracer {
 public:
  // cap được hạ về lũy thừa của 2 để chỉ số chạy tự do (u32) vẫn đúng khi tràn số.
  Tracer(uint8_t* buf, size_t cap) : b_(buf), cap_(buf ? pow2Floor(cap) : 0), head_(0), tail_(0), on_(false), baseline_(false), drops_(0), seq_(0), lastHash_(0), lastLay_(0), lastFrames_(0), resync_(false) {}

  // ---- luồng DevLink ----
  void enable(bool on);                                   // bật: bỏ phần tồn cũ, yêu cầu bản ghi nền (start + link + lay) ở bước ECU kế tiếp
  bool enabled() const { return on_.load(std::memory_order_relaxed); }
  size_t read(uint8_t* out, size_t cap);                  // byte liền mạch (nhiều dòng); trả 0 nếu chưa có
  uint32_t dropped() const { return drops_; }

  // ---- luồng ECU ----
  static void frameTap(void* self, FrameLog::Kind kind, uint32_t tMs, const uint8_t* p, size_t n);
  // Gọi sau MỖI lần xuất bản của dịch vụ ECU. Tự phát hiện khung mới (reg.frames đổi) và thay đổi trạng thái / bố cục.
  void onPublish(uint32_t tMs, const ui::LinkInfo& L, const SignalRegistry& reg);

 private:
  static size_t pow2Floor(size_t n) {
    size_t p = 1;
    while (p * 2 <= n && p < (1u << 30)) p *= 2;
    return n ? p : 0;
  }
  void begin(uint32_t tMs);                               // ghi "start" nếu vừa được bật (gọi trước bản ghi đầu tiên)
  void line(const char* s, size_t n);
  void rec(uint32_t tMs, const char* kind, const uint8_t* p, size_t n, size_t total);
  void emitLink(uint32_t tMs, const ui::LinkInfo& L);
  void emitLayout(uint32_t tMs, const DecodeLayout& d);
  void emitVal(uint32_t tMs, const SignalRegistry& reg);
  static uint32_t hashLink(const ui::LinkInfo& L);

  uint8_t* b_;
  size_t cap_;
  std::atomic<uint32_t> head_, tail_;
  std::atomic<bool> on_;
  std::atomic<bool> baseline_;
  uint32_t drops_;      // chỉ luồng ECU ghi
  uint32_t seq_;        // đánh số khung tx / rx
  uint32_t lastHash_;
  const DecodeLayout* lastLay_;
  uint32_t lastFrames_;
  bool resync_;
};

}  // namespace dev
}  // namespace moto
