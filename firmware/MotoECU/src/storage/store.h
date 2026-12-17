// store.h - lưu trữ phiên đo, "Xe của tôi" và hồ sơ ECU trên thẻ SD (hoặc LittleFS khi không có thẻ). Thiết kế: docs/16.
// C++ thuần (không Arduino, không cấp phát động trong đường chính), chạy và kiểm thử được trên PC với MemFs.
//
// Cây thư mục (tên theo dạng 8.3):
//   /MOTOECU/device.jsn                       số thứ tự phiên, số thứ tự xe đã cấp
//   /MOTOECU/vehicles/<vid>/vehicle.jsn       "Xe của tôi": tên, mã ECM, bộ đếm
//   /MOTOECU/vehicles/<vid>/profile.jsn       hồ sơ ECU, gộp qua các phiên; changes.log = những gì đã đổi
//   /MOTOECU/vehicles/<vid>/sessions/<seq>/   meta.jsn, chat.hex, samples.csv, dtc.jsn, extra.jsn, [pin], [reduced]
//   /MOTOECU/unmatch/<seq>/                   phiên chưa ra xe (dò thất bại): vẫn lưu chat.hex để phân tích
// An toàn mất điện: tệp quan trọng ghi ra .tmp rồi đổi tên; tệp dữ liệu chỉ nối thêm; mọi thao tác mở - ghi - đóng.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "fs_iface.h"

namespace moto {
namespace store {

struct Limits {
  uint64_t minFreeBytes;     // luôn chừa trống chừng này
  uint8_t keepFull;          // mỗi xe giữ đầy đủ chừng này phiên gần nhất (≤ 32); phiên cũ hơn bị rút gọn
  uint32_t chatCap;          // chat.hex tối đa
  uint8_t unmatchedKeep;     // số phiên "chưa ra xe" giữ lại
  Limits() : minFreeBytes(1ull << 30), keepFull(20), chatCap(256u * 1024u), unmatchedKeep(30) {}
};

// Kết quả một phiên, do bộ ghi điền từ LinkInfo lúc kết thúc.
struct SessionSummary {
  char result[12];           // "connected" | "failed" | "lost" | "ended" | "cancelled"
  char fail[8];              // "none" | "stuck" | "busy" | "noresp" | "abort" | "block"
  char verdict[12];          // "none" | "ambiguous" | "confident"
  char ecm[40];              // mã ECM dạng hex "39 10 K0 5 0"; "" nếu chưa nhận diện được
  char ecmLabel[24];
  char profile[24];
  char layout[24];
  char wake[4];              // "A" | "B" | ""
  uint8_t timing;
  uint16_t attempts, tablesDone, tablesTotal;
  uint32_t frames, reconn, probeMs, durationMs;
  uint16_t vbatMv;           // điện áp pin lúc bắt đầu, 0 = không biết
  bool simulated;
  char fw[16], decoder[16];  // bản firmware / bản bộ giải mã: để giải mã lại đúng bản sau này
  uint32_t clockUnix;        // giờ thật nếu máy đã đồng bộ giờ, 0 nếu không (máy không có RTC)
  SessionSummary() { clear(); }
  void clear();
};

struct Session {
  bool open;
  uint32_t seq;
  uint32_t bootMs;
  char dir[64];
  char vid[8];               // điền khi đóng phiên
  uint32_t samples, sampleBytes;
  uint16_t sbuf;             // số byte đang chờ trong bộ đệm
  char buf[1536];
  Session() { open = false; seq = 0; bootMs = 0; dir[0] = vid[0] = 0; samples = sampleBytes = 0; sbuf = 0; }
};

struct StoreInfo {
  bool ready;
  uint64_t total, free;
  uint16_t vehicles, sessions, unmatched;
};
struct VehicleRow {
  char id[8], name[28], ecm[40], ecmLabel[24];
  uint16_t sessions;
  uint32_t lastSeq;
};
struct SessionRow {
  uint32_t seq;
  char vid[8];               // "" = chưa ra xe
  char result[12], ecm[40];
  uint32_t durationS;
  bool pinned, reduced, simulated;
};

class Store {
 public:
  explicit Store(IFs& fs, const Limits& lim = Limits()) : fs_(fs), lim_(lim), ready_(false), seq_(0), vnum_(0) {}
  bool begin();                         // tạo cây thư mục, nạp device.jsn (hỏng thì quét lại để không trùng số)
  bool ready() const { return ready_; }
  Limits& limits() { return lim_; }

  // ---- ghi một phiên ----
  bool openSession(Session& s, uint32_t bootMs, const char* csvHeader);
  void addSample(Session& s, uint32_t tMs, const float* v, const bool* valid, int n);
  // chatHead: toàn bộ dòng hex lúc dò; chatTail: các dòng cuối phiên. dtcJson/extraJson có thể null.
  bool closeSession(Session& s, const SessionSummary& sum, const char* chatHead, size_t headLen, const char* chatTail, size_t tailLen,
                    const char* dtcJson, const char* extraJson);
  void abandonSession(Session& s);      // bỏ phiên đang mở (xóa thư mục tạm)

  // ---- đọc / quản lý ----
  bool info(StoreInfo& out);
  int listVehicles(VehicleRow* out, int max, int skip = 0);
  int listSessions(const char* vid, SessionRow* out, int max, int skip = 0);     // mới nhất trước; vid "" = chưa ra xe
  bool setPinned(const char* vid, uint32_t seq, bool pin);
  bool deleteSession(const char* vid, uint32_t seq);
  bool deleteVehicle(const char* vid);
  bool renameVehicle(const char* vid, const char* name);
  bool format();                        // xóa toàn bộ /MOTOECU rồi dựng lại
  void enforceQuota();
  // Đọc / liệt kê có kiểm tra đường dẫn: chỉ trong /MOTOECU, không có "..".
  int readFile(const char* path, size_t offset, uint8_t* out, size_t cap);
  int listDir(const char* path, IFs::ListFn fn, void* user);
  int64_t fileSize(const char* path);   // -1 nếu không có / đường dẫn sai
  static bool pathOk(const char* path);
  void sessionDir(const char* vid, uint32_t seq, char* out, size_t cap) const;

  uint32_t lastSeq() const { return seq_; }

 private:
  struct Ctx;
  bool writeAtomic(const char* path, const char* text);
  int readText(const char* path, char* out, size_t cap);
  bool mkdirs(const char* path);
  bool removeTree(const char* path);
  bool saveDevice();
  void scanMax();
  bool findVehicleByEcm(const char* ecm, char* vidOut);
  bool newVehicle(const char* ecm, const SessionSummary& sum, uint32_t seq, char* vidOut);
  void mergeProfile(const char* vid, const SessionSummary& sum, uint32_t seq);
  void touchVehicle(const char* vid, uint32_t seq);
  void flushSamples(Session& s);
  bool reduceSession(const char* dir);
  bool oldestSession(char* vidOut, uint32_t* seqOut);
  void trimUnmatched();
  void reduceOld();

  IFs& fs_;
  Limits lim_;
  bool ready_;
  uint32_t seq_, vnum_;
};

uint32_t crc32Update(uint32_t crc, const uint8_t* d, size_t n);

}  // namespace store
}  // namespace moto
