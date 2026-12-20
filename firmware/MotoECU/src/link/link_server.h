// link_server.h - phía THIẾT BỊ của giao thức web (docs/11): bắt tay, đẩy số liệu, nhận lệnh, cấu hình.
// C++ thuần, không cấp phát động, chạy được trên PC (tools/pc_tests/device_native.cpp) lẫn ESP32.
// Mọi hàm chỉ được gọi từ MỘT luồng (luồng "link"); đường truyền đưa byte vào qua luồng đó.
//
// Ai được làm gì:
//   * xem số liệu: mọi máy đã gửi "hi"
//   * lệnh ECU (chỉ đọc) và đổi cấu hình thiết bị: máy nối bằng dây/WiFi riêng của thiết bị ("trusted")
//     hoặc gửi đúng mã ghép nối (in trên nhãn / mã QR)
#pragma once
#include "bin_frame.h"
#include "../ui/ecu_data.h"

namespace moto {
namespace link {

static const int kMaxClients = 7;   // USB serial + BLE + MIDI + 4 WebSocket
static const size_t kLineCap = 256;
static const size_t kOutCap = 720;
static const uint8_t kProto = 1;
static const uint8_t kMaxHz = 20;
// Khoảng nghỉ giữa hai lần hỏi ECU khi có người xem ở tần số hz (0 = không ai xem).
inline uint32_t pollMsFor(uint8_t hz) { return !hz ? 150 : (750u / hz > 20 ? 750u / hz : 20); }

class Sink {
 public:
  virtual ~Sink() {}
  // droppable = khung số liệu: đường nghẽn thì bỏ, không xếp hàng số cũ. Trả false nếu không gửi được.
  virtual bool send(const uint8_t* d, size_t n, bool droppable) = 0;
};

enum EcuCmd : uint8_t { ECU_CONNECT_SIM, ECU_CONNECT_KLINE, ECU_DISCONNECT, ECU_CANCEL, ECU_DTC };
// Tên tránh trùng macro của ESP-IDF (WIFI_MODE_AP...).
enum NetWifi : uint8_t { NW_OFF, NW_AP, NW_STA };
enum NetUsb : uint8_t { NU_SERIAL, NU_NET, NU_MIDI };

struct DeviceStats {
  uint32_t heapFree, heapMin, heapLargest, psramFree, psramTotal, uptimeS;
};

struct NetConfig {          // phần đọc ra, KHÔNG có mật khẩu WiFi nhà
  bool ble;
  uint8_t wifi, usb;
  char ssid[33];
  bool passSet;
  char apSsid[24];
  char apPass[16];
  char host[32];            // tên mDNS, ví dụ motoecu-3fa2.local
  char ip[16];              // "" nếu chưa có địa chỉ
  bool rebootNeeded;
};

struct NetConfigSet {       // -1 / has* = false nghĩa là không đổi
  int ble, wifi, usb;
  bool hasSsid, hasPass, reboot;
  char ssid[33];
  char pass[65];
};

class Host {
 public:
  virtual ~Host() {}
  virtual uint32_t nowMs() = 0;
  // Bản số liệu mới nhất; trả số thứ tự xuất bản, ageMs = số ms từ lúc xuất bản.
  virtual uint32_t snapshot(ui::Data& d, ui::LinkInfo& l, uint32_t& ageMs) = 0;
  virtual void ecuCommand(EcuCmd c) = 0;
  virtual const char* deviceName() = 0;
  virtual const char* pairKey() = 0;
  virtual const char* fwVersion() = 0;
  virtual void stats(DeviceStats& s) = 0;
  virtual bool hasConfig() { return false; }
  virtual void getConfig(NetConfig&) {}
  virtual bool setConfig(const NetConfigSet&) { return false; }
  // Lưu trữ (docs/16): yêu cầu được xếp hàng để luồng khác (loop) xử lý, câu trả lời lấy lại bằng storagePoll().
  virtual bool hasStorage() { return false; }
  virtual bool storageSubmit(int /*client*/, const char* /*line*/) { return false; }   // false = đang bận
  virtual int storagePoll(int* /*client*/, char* /*out*/, size_t /*cap*/) { return 0; }   // >0: độ dài dòng JSON
};

class Server {
 public:
  explicit Server(Host& h);
  // idleMs > 0: đường không báo được lúc đóng (USB serial) → quên máy nếu im lặng quá lâu.
  int attach(Sink* sink, bool trusted, uint32_t idleMs = 0);   // -1 nếu hết chỗ
  void detach(int id);
  void receive(int id, const uint8_t* d, size_t n);
  void tick();                 // đẩy link/dtc/live tới các máy đã bắt tay
  int activeClients() const;   // số máy đã bắt tay
  uint8_t maxHz() const;       // tần số cao nhất đang được yêu cầu, 0 nếu không có ai

 private:
  struct Client {
    Sink* sink;
    bool used, hello, trusted, authed, bin, skip;
    uint8_t hz;
    uint32_t idleMs, lastRxMs, lastLiveMs, lastSeq, lastLinkMs, linkHash, dtcHash, rawHash, lastRawMs;
    uint16_t len;
    char line[kLineCap];
  };
  void handle(Client& c, const char* line);
  void sendHello(Client& c);
  void sendCfg(Client& c);
  void sendStat(Client& c);
  void sendErr(Client& c, const char* code, const char* msg);
  void storageTick();
  bool sendJson(Client& c, bool droppable = false);
  void buildLink(bool withFrames);
  void buildDtc();
  void buildRaw();   // byte thô khung mới nhất của các bảng phụ (0x20, 0xD0, 0xD1...): {"t":"raw","tb":[[32,"6E8000"],...]}
  bool allowed(const Client& c) const { return c.trusted || c.authed; }

  Host& host_;
  Client cl_[kMaxClients];
  uint8_t badKeys_;
  uint32_t lockUntil_;
  bool locked_;
  uint16_t liveN_;
  ui::Data data_;
  ui::LinkInfo link_;
  uint32_t seq_, age_;
  char out_[kOutCap];
};

}  // namespace link
}  // namespace moto
