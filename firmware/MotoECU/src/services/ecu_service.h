// ecu_service.h - DỊCH VỤ ECU: sở hữu EcuManager + nhật ký thô, nhận lệnh từ giao diện, xuất bản dữ liệu cho giao diện.
// Là C++ thuần (không Arduino/FreeRTOS) nên chạy và kiểm thử được trên PC. Phần dính nền tảng nằm trong MotoECU.ino:
//   * luồng ECU (FreeRTOS) gọi step() lặp lại rồi ngủ theo giá trị trả về;
//   * hai hàm khóa (mutex) cho setLock();
//   * LogIo ghi log ra Serial.
//
// Quy tắc luồng:
//   - Luồng GIAO DIỆN chỉ gọi: post*(), latest(), takeLogResult().
//   - Luồng ECU chỉ gọi: step() (và manager() cho test). EcuManager và FrameLog chỉ được chạm từ luồng ECU.
//   - Dữ liệu chung (lệnh chờ + bản xuất bản) được bảo vệ bằng lock/unlock do người dùng cấp; mặc định không khóa (PC, một luồng).
#pragma once
#include "../core/ecu_manager.h"
#include "../core/ui_adapter.h"
#include "../dev/trace.h"
#include "../transport/frame_log.h"

namespace moto {

// Đích ghi log: begin(toFile) → line(...) nhiều lần → end() (trả true nếu ghi trọn vẹn).
struct LogIo {
  bool (*begin)(void* user, bool toFile);
  void (*line)(void* user, const char* text);
  bool (*end)(void* user);
  void* user;
  LogIo() : begin(0), line(0), end(0), user(0) {}
};

enum LogResult : uint8_t { LOGR_NONE = 0, LOGR_SAVED, LOGR_FAILED, LOGR_DUMPED };

class EcuService {
 public:
  typedef void (*HookFn)(void*);
  typedef void (*BackendFn)(void* user, uint8_t backend);   // chọn nguồn ECU trước khi dò (0 = mô phỏng, khác 0 = K-line thật)

  // logBuf/logCap: bộ đệm vòng cho nhật ký thô (do người gọi cấp, ví dụ vùng PSRAM). source: chuỗi ASCII ghi vào đầu log ("sim", "kline").
  EcuService(ITransport& raw, uint8_t* logBuf, size_t logCap, const char* source, bool simulated);

  void setLock(HookFn lock, HookFn unlock, void* user) { lock_ = lock; unlock_ = unlock; lockUser_ = user; }
  void setLogIo(const LogIo& io) { io_ = io; }
  // Gọi sau mỗi lần xuất bản trong luồng ECU; dùng để "ngủ" cho giao diện kịp vẽ tiến độ khi chạy trên ECU mô phỏng.
  void setPace(HookFn fn, void* user) { pace_ = fn; paceUser_ = user; }
  // Gọi sau MỖI lần xuất bản, ngoài khóa: luồng liên lạc dùng để gửi ngay số mới.
  void setOnPublish(HookFn fn, void* user) { onPublish_ = fn; publishUser_ = user; }
  // Hàm chọn nguồn: được gọi trong luồng ECU ngay trước mỗi lần dò, nên đổi nguồn không bao giờ xảy ra giữa một phiên.
  void setBackendHook(BackendFn fn, void* user) { backendFn_ = fn; backendUser_ = user; }
  // Chụp đoạn chat hex cho bộ ghi phiên (storage/recorder). Gọi trong luồng ECU: phase 1 = vừa dò xong (thành công hay thất bại),
  // phase 2 = sắp kết thúc phiên (ngắt / mất tín hiệu). Trong hàm này gọi exportChat() để lấy từng dòng log.
  typedef void (*ChatFn)(void* user, uint8_t phase, EcuService& svc);
  void setChatHook(ChatFn fn, void* user) { chatFn_ = fn; chatUser_ = user; }
  // Luồng vết DevLink (dev/trace.h): gắn một lần lúc khởi động. Tracer tự bật/tắt; khi tắt gần như không tốn gì.
  void setTrace(dev::Tracer* t) { trace_ = t; log_.setTap(t ? &dev::Tracer::frameTap : 0, t); }
  typedef void (*LineFn)(void* user, const char* line);
  void exportChat(LineFn fn, void* user);   // CHỈ gọi bên trong ChatFn (luồng ECU)

  // ---------------- luồng GIAO DIỆN ----------------
  void postConnect(const ProbeConfig& cfg, uint8_t backend = 0);   // cfg.cancel/progress bị ghi đè; backend 0 = mô phỏng
  void postDisconnect();
  void postCancel();                          // hủy ngay lượt dò đang chạy (an toàn đa luồng) và bỏ lệnh Kết nối đang chờ
  void postRefreshDtc();
  void postCalibration(bool start);
  void postLog(bool toFile);
  // Bản xuất bản mới nhất. Trả về số thứ tự (tăng mỗi lần xuất bản).
  uint32_t latest(ui::Data& d, ui::LinkInfo& l);
  LogResult takeLogResult();

  // ---------------- luồng ECU ----------------
  // Một vòng: xử lý lệnh chờ; nếu đã kết nối thì đọc một khung; xuất bản. Trả số ms nên ngủ trước vòng kế.
  uint32_t step();

  EcuManager& manager() { return mgr_; }
  FrameLog& log() { return log_; }
  void setPollMs(uint32_t ms) { pollMs_ = ms; }
  // Số lượt dò tối đa cho một lần bấm Kết nối với ECU thật (0 = dò mãi đến khi nối được hoặc bị hủy). Chỉ bản thử đặt khác 0.
  void setRetryRounds(uint32_t n) { maxRounds_ = n; }

 private:
  enum Cmd : uint8_t { C_CONNECT = 1, C_DISCONNECT = 2, C_DTC = 4, C_CAL_START = 8, C_CAL_STOP = 16, C_LOG_FILE = 32, C_LOG_SERIAL = 64 };
  static void progressThunk(void* self) { static_cast<EcuService*>(self)->publish(); }
  static void lineThunk(void* self, const char* text);
  void lock() { if (lock_) lock_(lockUser_); }
  void unlock() { if (unlock_) unlock_(lockUser_); }
  void publish();
  void doLog(bool toFile);

  LoggingTransport logT_;
  FrameLog log_;
  EcuManager mgr_;
  const char* source_;
  bool simulated_;
  HookFn lock_, unlock_, pace_;
  BackendFn backendFn_;
  void* backendUser_;
  uint8_t backendPending_;
  void *lockUser_, *paceUser_;
  LogIo io_;
  volatile uint32_t pollMs_;   // luồng liên lạc chỉnh theo tần số máy xem yêu cầu
  HookFn onPublish_;
  void* publishUser_;
  ChatFn chatFn_;
  void* chatUser_;
  uint8_t prevState_;
  dev::Tracer* trace_;
  // --- dùng chung (bảo vệ bằng lock) ---
  uint8_t pending_;
  uint32_t maxRounds_ = 0;
  bool autoRetry_ = false;   // lượt dò thật (K-line) tự làm lại khi hết lượt mà ECU im lặng
  ProbeConfig cfg_;
  ui::Data pubData_;
  ui::LinkInfo pubLink_;
  uint32_t pubSeq_;
  LogResult logResult_;
  // --- riêng luồng ECU ---
  ui::Data tmpData_;
  ui::LinkInfo tmpLink_;
  EcuSnapshot tmpSnap_;
  bool logOk_;
};

}  // namespace moto
