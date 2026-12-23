// Dữ liệu xe đưa cho giao diện + bộ mô phỏng (DEMO).
// Không phụ thuộc Arduino, để build thử được trên PC.
//
// Quy ước đơn vị bên trong: °C, km/h, kPa, V, ms, độ, rpm. Giao diện tự đổi sang °F / mph khi hiển thị.
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

namespace ui {

// THỨ TỰ PHẢI TRÙNG với bảng METRICS trong tools/ui_preview/gen_ui_assets.py
enum Metric : uint8_t {
  M_RPM, M_ECT, M_IAT, M_TPS, M_MAP, M_O2, M_BATT, M_SPEED, M_INJ, M_IGN, M_DTC,
  M_COUNT
};

struct Data {
  float v[M_COUNT];       // giá trị đã đổi sang đơn vị chuẩn ở trên
  bool  valid[M_COUNT];   // false → hiển thị "--"
  bool  candidate[M_COUNT]; // true → ánh xạ byte chưa được xác nhận trên xe này (UI sẽ gắn nhãn ở bản sau)
  float ectV, iatV;       // điện áp cảm biến ECT / IAT (V); NAN nếu không có
  float tpsRaw;           // điện áp thô của TPS (V) để hiệu chuẩn; NAN nếu không có
  bool  connected;        // đã nói chuyện được với ECU
  Data() { clear(); }
  void clear() {
    for (int i = 0; i < M_COUNT; i++) { v[i] = 0; valid[i] = false; candidate[i] = false; }
    tpsRaw = NAN;
    ectV = iatV = NAN;
    connected = false;
  }
};

// ------------------------------------------------------------------------------------------------
// Thông tin phiên kết nối ECU cho trang "Kết nối ECU". POD, KHÔNG phụ thuộc lõi: lõi điền qua
// moto::fillLinkInfo() (core/ui_adapter.h). Chuỗi ở đây luôn là ASCII (id, mã hex) – chữ tiếng Việt do UI vẽ từ nhãn dựng sẵn.
// ------------------------------------------------------------------------------------------------
enum LinkState : uint8_t { LS_IDLE, LS_PROBING, LS_CONNECTED, LS_LOST, LS_FAILED };
enum LinkStage : uint8_t { LG_NONE, LG_PRE, LG_WAKE, LG_IDENTIFY, LG_TABLES, LG_LAYOUT, LG_DONE };
enum LinkFail : uint8_t { LF_NONE, LF_STUCK, LF_BUSY, LF_NORESP, LF_ABORT, LF_BLOCK };
enum LinkVerdict : uint8_t { LV_NONE, LV_AMBIGUOUS, LV_CONFIDENT };
enum LinkByteClass : uint8_t { LC_CONST, LC_FOLLOWS, LC_ANTI, LC_VARIES };

constexpr int kLinkTables = 24, kLinkRank = 3, kLinkDtc = 8, kLinkBytes = 24, kLinkAux = 8, kLinkAuxBytes = 32;

struct LinkRank {
  char id[20];
  int16_t score;
  uint8_t viol;
};
struct LinkByte {
  uint8_t mn, mx;
  int8_t corr100;
  uint8_t cls;  // LinkByteClass
};

struct LinkInfo {
  bool simulated;                     // true: nguồn là ECU mô phỏng trong chip (KHÔNG phải xe thật) → UI luôn nói rõ
  bool present;                       // false → chưa có luồng ECU (ví dụ chế độ DEMO): trang hiện "chưa kết nối"
  uint8_t state, stage, fail;         // LinkState, LinkStage (giai đoạn đã tới), LinkFail
  uint8_t attempt, attemptMax;
  uint8_t wakeVariant, timing;        // 0xFF = chưa biết; variant: 0 = A, 1 = B
  uint8_t echo;                       // 0 chưa rõ, 1 có, 2 không
  bool ecmValid;
  uint8_t ecm[5];
  char ecmLabel[20];                  // phần mã linh kiện (ASCII), "" nếu ID chưa có trong cơ sở dữ liệu
  char profileId[24];
  uint16_t nData, nEmpty, nSilent, nBad, tblDone, tblTotal;
  bool sweep;
  uint8_t nList, listId[kLinkTables], listLen[kLinkTables];
  uint8_t primaryTable;
  uint8_t verdict;                    // LinkVerdict
  uint8_t nConfirmed, nCandidate;     // số tín hiệu đã đối chiếu log xe thật / còn là ứng viên (nConfirmed=0 → toàn bộ là ứng viên)
  char layoutId[20];                  // "" nếu không dùng bố cục nào (verdict NONE)
  uint8_t framesScored;
  uint8_t nRank;
  LinkRank rank[kLinkRank];
  bool dtcRead;
  uint8_t nDtcCur, nDtcSto, dtcCur[kLinkDtc][2], dtcSto[kLinkDtc][2];
  uint8_t nAux, auxId[kLinkAux], auxLen[kLinkAux], auxData[kLinkAux][kLinkAuxBytes];   // bảng phụ: byte thô khung mới nhất
  uint32_t framesRx, reconnects, elapsedSec;
  uint8_t calState;                   // 0 chưa chụp, 1 đang chụp, 2 xong
  uint16_t calFrames;
  uint32_t calSec;
  uint8_t nCal;
  LinkByte cal[kLinkBytes];
  LinkInfo() { clear(); }
  void clear() {
    memset(this, 0, sizeof(*this));
    wakeVariant = timing = 0xFF;
  }
};

// ------------------------------------------------------------------------------------------------
// Thông tin và cấu hình liên lạc của thiết bị (Bluetooth, WiFi, USB) cho trang "Thiết bị và kết nối". POD, không phụ thuộc Arduino:
// file .ino điền từ moto::devConfig()/wifi (xem netStatus() trong net_service.h) và nhận lại NetEdit khi người dùng bấm Áp dụng.
// ------------------------------------------------------------------------------------------------
enum NetWifiMode : uint8_t { NWM_OFF, NWM_AP, NWM_STA };            // trùng link::NetWifi
enum NetUsbMode : uint8_t { NUM_SERIAL, NUM_NET, NUM_MIDI };        // trùng link::NetUsb
enum NetWifiState : uint8_t { NWS_OFF, NWS_AP, NWS_CONNECTING, NWS_OK, NWS_FAIL };

struct NetInfo {
  bool present;                 // false → chưa có thông tin (bản không có phần liên lạc)
  bool ble, devlink;
  uint8_t wifi, usb;            // NetWifiMode, NetUsbMode (cấu hình đã lưu)
  uint8_t wifiState, clients;   // NetWifiState (thực tế đang chạy), số máy đang xem
  bool passSet;                 // đã lưu mật khẩu WiFi nhà (không bao giờ đưa mật khẩu ra giao diện)
  char name[20], key[10], ssid[33], ip[20], fw[16];
  char pairUrl[160], localUrl[112], wifiQr[96];   // chuỗi để dựng mã QR ("" nếu không có)
  uint32_t heap, heapMin, psram, psramTotal, uptime;
  NetInfo() { clear(); }
  void clear() { memset(this, 0, sizeof(*this)); }
};

// ---- Cập nhật phần mềm: bản chụp trạng thái (số trùng moto::UpdState/UpdSrc/UpdErr trong update/updater.h) ----
enum UpdUiState : uint8_t { UU_IDLE, UU_CHECKING, UU_UPTODATE, UU_AVAILABLE, UU_INSTALLING, UU_DONE, UU_ERROR, UU_READY, UU_BGLOAD };   // READY: đã tải ngầm xong, chờ người dùng bấm; BGLOAD: đang tải ngầm
enum UpdUiReq : uint8_t { UQ_NONE, UQ_CHECK_WIFI, UQ_SCAN_SD, UQ_INSTALL, UQ_CANCEL, UQ_CLOSE, UQ_AUTO_ON, UQ_AUTO_OFF, UQ_LATER };   // trùng moto::UpdReq
struct UpdInfo {
  bool present;
  uint8_t state, src, err, pct;
  uint8_t autoOn;   // công tắc "Tự kiểm tra bản mới"
  uint8_t notice;   // 1 = còn thông báo "đã tải xong" chưa bấm Để sau
  char cur[12], next[12];
  UpdInfo() { clear(); }
  void clear() { memset(this, 0, sizeof(*this)); }
};

// Thay đổi người dùng muốn áp dụng (-1 / false = giữ nguyên). Sau khi áp dụng thiết bị tự khởi động lại.
struct NetEdit {
  int8_t ble, wifi, usb, devlink;
  bool hasSsid, hasPass;
  char ssid[33], pass[65];
  void clear() { memset(this, 0, sizeof(*this)); ble = wifi = usb = devlink = -1; }
};

// ---- Lưu trữ (thẻ SD / flash): bản chụp để vẽ trang "Lưu trữ" và yêu cầu gửi lại cho .ino ----
// Chuỗi chỉ ASCII (tên xe có dấu được đổi thành '?') vì màn hình chỉ có phông ASCII cho dữ liệu người dùng.
enum StoreResult : uint8_t { SR_ENDED, SR_FAILED, SR_LOST, SR_CANCELLED };
struct StoreVehRow {
  char id[8];            // "-" = nhóm "chưa ra xe"
  char name[24];         // tên người đặt, hoặc nhãn ECU, hoặc ""
  uint16_t sessions;
};
struct StoreSesRow {
  uint32_t seq;
  uint8_t result;        // StoreResult
  bool pinned, reduced, simulated;
  uint32_t durS;
};
struct StoreView {
  bool present;          // false → bản không có lưu trữ
  bool ready, onSd, rec, recSim, saveFail;
  uint32_t totalMb, freeMb;
  uint16_t veh, ses, unm;
  // trang xe (tối đa 3 hàng; hàng cuối có thể là nhóm "chưa ra xe")
  uint16_t vehSkip;
  uint8_t nVeh;
  bool vehMore;
  StoreVehRow vrow[3];
  // trang phiên của xe đang mở (tối đa 4)
  char vid[8];
  uint16_t sesSkip;
  uint8_t nSes;
  bool sesMore;
  StoreSesRow srow[4];
  StoreView() { clear(); }
  void clear() { memset(this, 0, sizeof(*this)); }
};
enum StoreReqKind : uint8_t { SQ_NONE, SQ_QUERY, SQ_PIN, SQ_DEL, SQ_DELVEH, SQ_FORMAT, SQ_SIM };
struct StoreReq {
  uint8_t kind;          // StoreReqKind: mọi yêu cầu đều kèm tham số truy vấn bên dưới để .ino trả lại đúng trang đang xem
  char vid[8];           // xe đích của SQ_PIN / SQ_DEL / SQ_DELVEH ("-" = chưa ra xe)
  uint32_t seq;
  uint8_t arg;           // SQ_PIN / SQ_SIM: 0 / 1
  uint16_t vehSkip;
  char openVid[8];       // "" = chưa mở xe nào
  uint16_t sesSkip;
  void clear() { memset(this, 0, sizeof(*this)); }
};

// Dữ liệu mô phỏng: xe nổ máy không tải rồi vặn ga lên xuống. KHÔNG phải dữ liệu thật.
inline void demoFill(Data& d, float t) {
  float s  = 0.5f + 0.5f * sinf(t * 0.55f);                 // 0..1 chậm
  float s2 = 0.5f + 0.5f * sinf(t * 1.9f + 1.0f);           // 0..1 nhanh
  float thr = s * s * (0.75f + 0.25f * s2);                 // độ mở ga 0..1
  float rpm = 1650.0f + thr * 6600.0f + 40.0f * sinf(t * 17.0f);
  float warm = 1.0f - expf(-t / 60.0f);                     // nóng dần trong ~1 phút

  d.v[M_RPM]   = rpm;
  d.v[M_ECT]   = 38.0f + 52.0f * warm + 3.0f * thr;
  d.v[M_IAT]   = 31.0f + 6.0f * warm;
  d.v[M_TPS]   = thr * 100.0f;
  d.tpsRaw     = 0.50f + thr * 4.0f;                        // 0.5 V … 4.5 V (giả định)
  d.v[M_MAP]   = 34.0f + thr * 58.0f;
  d.v[M_O2]    = 0.45f + 0.40f * sinf(t * 3.1f);
  d.v[M_BATT]  = 13.7f + 0.25f * sinf(t * 0.7f) - 0.3f * thr;
  d.v[M_SPEED] = (rpm > 2200.0f) ? (rpm - 2200.0f) * 0.0105f : 0.0f;
  d.v[M_INJ]   = 1.4f + thr * 3.4f;
  d.v[M_IGN]   = 10.0f + (rpm / 8000.0f) * 24.0f;
  d.v[M_DTC]   = 0;
  for (int i = 0; i < M_COUNT; i++) d.valid[i] = true;
  d.connected = true;
}

}  // namespace ui
