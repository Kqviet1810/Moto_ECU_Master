// ui_sim.cpp - chạy NGUYÊN VĂN giao diện màn hình của firmware (firmware/MotoECU/src/ui/ui.h) ngoài board,
// để trang web demo cho kết quả từng điểm ảnh giống màn thật.
//
// Cái gì là mã thật:   toàn bộ ui.h, assets.h (chữ, icon, hình xe), ecu_data.h (demoFill), LovyanGFX vẽ vào sprite RGB565 480x320 –
//                      đúng bộ đệm mà MotoECU.ino dùng trước khi đẩy ra tấm nền.
// Cái gì là mô phỏng:  vòng lặp bên dưới bắt chước loop() trong MotoECU.ino (cảm ứng → dữ liệu → feed → tick → render, tối đa 50 khung/s)
//                      và luồng ECU mô phỏng (dò → kết nối) – nội dung trang "Kết nối ECU" ở chế độ này là DỮ LIỆU MẪU, không phải kết quả dò thật.
// Cái gì KHÔNG mô phỏng: màu/gamma thật của tấm nền, góc nhìn, độ trễ SPI, hiệu chuẩn cảm ứng điện trở (ở đây chạm = đúng chỗ).
//
// Một API C dùng chung cho bản chạy trên PC (kiểm tra) và bản WebAssembly (trang web).
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <stdint.h>
#include <string.h>
#include <vector>
#include "../../firmware/MotoECU/src/ui/ui.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define SIM_API extern "C" EMSCRIPTEN_KEEPALIVE
#else
#define SIM_API extern "C"
#endif

namespace {

enum Ecu : uint8_t { E_IDLE, E_PROBING, E_CONNECTED, E_FAILED };

struct Sim {
  lgfx::LGFX_Sprite spr;
  ui::App* app = nullptr;
  ui::Data data;
  ui::LinkInfo link;
  ui::UpdInfo upd;
  uint8_t rgba[ui::SCR_W * ui::SCR_H * 4];
  uint32_t lastFrame = 0, tStart = 0, probeStart = 0;
  bool down = false;
  int lx = 0, ly = 0;
  bool hold = false;          // như g_ecuHold: người dùng đã hủy → không tự dò lại
  bool wanted = false;        // như g_ecuWanted
  Ecu ecu = E_IDLE;
  int failMode = 0;           // 0 = dò thành công, 1 = ECU không trả lời
  bool ovOn[ui::M_COUNT] = {};
  float ovVal[ui::M_COUNT] = {};
  uint32_t calStart = 0;
  uint8_t lastReq = 0;
  // cấu hình liên lạc MẪU (giá trị bịa, chỉ để thử giao diện; thiết bị thật đọc từ NVS)
  ui::NetInfo net;
  ui::StoreView stv;
  uint32_t stBuilt = 0;
  char apPass[12] = "r3v7k9xw";
  char staPass[65] = "";
  uint32_t rebootAt = 0, netStart = 0, wifiAt = 0;
  ui::Rect dirtyOut[8];
  int nDirtyOut = 0;
  bool started = false;
} S;

void setStr(char* dst, size_t n, const char* s) { snprintf(dst, n, "%s", s); }

// Nội dung MẪU cho trang Kết nối ECU khi "kết nối" xong (cùng kiểu dữ liệu preview.cpp dùng để chụp ảnh).
void sampleConnected(ui::LinkInfo& L) {
  L.clear();
  L.present = true;
  L.simulated = true;
  L.state = ui::LS_CONNECTED;
  L.stage = ui::LG_DONE;
  L.attempt = 3; L.attemptMax = 18;
  L.wakeVariant = 0; L.timing = 2; L.echo = 1;
  L.ecmValid = true;
  const uint8_t id[5] = {0x01, 0x03, 0xFD, 0x11, 0x01};
  memcpy(L.ecm, id, 5);
  setStr(L.ecmLabel, sizeof L.ecmLabel, "K2CA-V11-V01");
  setStr(L.profileId, sizeof L.profileId, "honda_k2ca");
  L.nData = 5; L.nEmpty = 38; L.nSilent = 11; L.nBad = 1; L.tblDone = L.tblTotal = 55;
  const uint8_t ids[5] = {0x00, 0x11, 0x17, 0x20, 0xD1}, ln[5] = {5, 15, 16, 10, 8};
  L.nList = 5; memcpy(L.listId, ids, 5); memcpy(L.listLen, ln, 5);
  L.primaryTable = 0x17;
  L.verdict = ui::LV_CONFIDENT;
  L.nCandidate = 8;
  L.framesScored = 8;
  L.nRank = 3;
  setStr(L.rank[0].id, 20, "k2c_t17"); L.rank[0].score = 78; L.rank[0].viol = 0;
  setStr(L.rank[1].id, 20, "ab2023_t17"); L.rank[1].score = 31; L.rank[1].viol = 2;
  setStr(L.rank[2].id, 20, "wave_t17"); L.rank[2].score = 9; L.rank[2].viol = 4;
  setStr(L.layoutId, sizeof L.layoutId, "k2c_t17");
  L.dtcRead = true; L.nDtcCur = 0; L.nDtcSto = 2;
  L.dtcSto[0][0] = 12; L.dtcSto[0][1] = 1; L.dtcSto[1][0] = 33; L.dtcSto[1][1] = 2;
}

// ---- "thẻ nhớ" mẫu cho trang Lưu trữ (giống cách .ino đọc Store; dữ liệu bịa) ----
struct FakeSes { uint32_t seq; uint8_t result; bool pin, red, sim; uint32_t dur; };
struct FakeVeh { char id[8]; char name[24]; std::vector<FakeSes> ses; };
std::vector<FakeVeh> g_veh;
std::vector<FakeSes> g_unm;
bool g_recSim = false, g_stRec = false, g_stOnSd = true;
void stSeed() {
  g_veh.clear(); g_unm.clear();
  uint32_t q = 0;
  FakeVeh a = {"v0001", "Air Blade", {}}, b = {"v0002", "", {}}, c = {"v0003", "Vision 2019", {}}, d = {"v0004", "SH Mode", {}};
  for (int i = 0; i < 7; i++) a.ses.push_back({++q, (uint8_t)(i == 5 ? ui::SR_LOST : ui::SR_ENDED), i == 3, i < 2, i % 3 == 0, (uint32_t)(40 + i * 37)});
  b.ses.push_back({++q, ui::SR_ENDED, false, false, false, 95});
  c.ses.push_back({++q, ui::SR_ENDED, false, false, false, 3720});
  d.ses.push_back({++q, ui::SR_CANCELLED, false, false, false, 12});
  g_veh.push_back(a); g_veh.push_back(b); g_veh.push_back(c); g_veh.push_back(d);
  g_unm.push_back({++q, ui::SR_FAILED, false, false, false, 6});
  snprintf(g_veh[1].name, sizeof g_veh[1].name, "%s", "");
}
void stBuild(const ui::StoreReq& r) {
  ui::StoreView& v = S.stv;
  v.clear();
  v.present = v.ready = true;
  v.onSd = g_stOnSd; v.rec = g_stRec; v.recSim = g_recSim;
  v.totalMb = g_stOnSd ? 7580 : 320; v.freeMb = g_stOnSd ? 5120 : 140;
  uint16_t ns = 0;
  for (auto& x : g_veh) ns = (uint16_t)(ns + x.ses.size());
  v.veh = (uint16_t)g_veh.size(); v.unm = (uint16_t)g_unm.size(); v.ses = (uint16_t)(ns + v.unm);
  int total = (int)g_veh.size() + (g_unm.empty() ? 0 : 1);
  v.vehSkip = r.vehSkip;
  for (int i = 0; i < 3 && r.vehSkip + i < total; i++) {
    ui::StoreVehRow& o = v.vrow[v.nVeh++];
    int idx = r.vehSkip + i;
    if (idx < (int)g_veh.size()) {
      snprintf(o.id, sizeof o.id, "%s", g_veh[idx].id);
      snprintf(o.name, sizeof o.name, "%s", g_veh[idx].name[0] ? g_veh[idx].name : "AB125-2023");
      o.sessions = (uint16_t)g_veh[idx].ses.size();
    } else { snprintf(o.id, sizeof o.id, "-"); o.sessions = (uint16_t)g_unm.size(); }
  }
  v.vehMore = r.vehSkip + 3 < total;
  snprintf(v.vid, sizeof v.vid, "%s", r.openVid);
  v.sesSkip = r.sesSkip;
  if (r.openVid[0]) {
    const std::vector<FakeSes>* L = nullptr;
    if (r.openVid[0] == '-') L = &g_unm;
    else for (auto& x : g_veh) if (!strcmp(x.id, r.openVid)) L = &x.ses;
    if (L) {
      int n = (int)L->size();
      for (int i = 0; i < 4 && r.sesSkip + i < n; i++) {
        const FakeSes& s = (*L)[n - 1 - (r.sesSkip + i)];   // mới nhất trước
        v.srow[v.nSes++] = {s.seq, s.result, s.pin, s.red, s.sim, s.dur};
      }
      v.sesMore = r.sesSkip + 4 < n;
    }
  }
}
void stApply(const ui::StoreReq& r) {
  switch (r.kind) {
    case ui::SQ_PIN:
      for (auto& x : g_veh) for (auto& s : x.ses) if (s.seq == r.seq) s.pin = r.arg != 0;
      break;
    case ui::SQ_DEL:
      for (auto& x : g_veh) for (size_t i = 0; i < x.ses.size(); i++) if (x.ses[i].seq == r.seq) x.ses.erase(x.ses.begin() + i--);
      for (size_t i = 0; i < g_unm.size(); i++) if (g_unm[i].seq == r.seq) g_unm.erase(g_unm.begin() + i--);
      break;
    case ui::SQ_DELVEH:
      if (r.vid[0] == '-') g_unm.clear();
      else for (size_t i = 0; i < g_veh.size(); i++) if (!strcmp(g_veh[i].id, r.vid)) g_veh.erase(g_veh.begin() + i--);
      break;
    case ui::SQ_FORMAT: g_veh.clear(); g_unm.clear(); break;
    case ui::SQ_SIM: g_recSim = r.arg != 0; break;
    default: break;
  }
}

// Dựng lại NetInfo từ cấu hình mẫu (giống cách file .ino dựng từ devConfig() và trạng thái WiFi)
void deriveNet(uint32_t now) {
  ui::NetInfo& n = S.net;
  n.present = true;
  if (!n.name[0]) {
    snprintf(n.name, sizeof n.name, "MotoECU-7K2F");
    snprintf(n.key, sizeof n.key, "Q8M4X2TN");
    snprintf(n.fw, sizeof n.fw, "0.4-demo");
    n.psramTotal = 2u * 1024 * 1024;
    n.ble = true;
  }
  n.wifiState = n.wifi == ui::NWM_OFF ? ui::NWS_OFF : (n.wifi == ui::NWM_AP ? ui::NWS_AP : (n.ssid[0] ? ((S.wifiAt && now - S.wifiAt < 1500) ? ui::NWS_CONNECTING : ui::NWS_OK) : ui::NWS_FAIL));
  snprintf(n.ip, sizeof n.ip, "%s", n.wifiState == ui::NWS_AP ? "192.168.4.1" : (n.wifiState == ui::NWS_OK ? "192.168.1.57" : ""));
  const char* pub = "https://kqviet1810.github.io/Moto_ECU_Master/";
  if (n.wifi == ui::NWM_OFF) snprintf(n.pairUrl, sizeof n.pairUrl, "%s#/pair/n=%s&k=%s", pub, n.name, n.key);
  else snprintf(n.pairUrl, sizeof n.pairUrl, "%s#/pair/n=%s&k=%s&s=%s&p=%s", pub, n.name, n.key, n.name, S.apPass);
  if (n.ip[0]) snprintf(n.localUrl, sizeof n.localUrl, "http://%s/#/pair/n=%s&k=%s", n.ip, n.name, n.key);
  else n.localUrl[0] = 0;
  if (n.wifiState == ui::NWS_AP) snprintf(n.wifiQr, sizeof n.wifiQr, "WIFI:T:WPA;S:%s;P:%s;;", n.name, S.apPass);
  else n.wifiQr[0] = 0;
  n.passSet = S.staPass[0] != 0;
  n.clients = 1;
  n.heap = 118u * 1024 + (now / 700) % 900;
  n.heapMin = 96u * 1024;
  n.psram = 1200u * 1024;
  n.uptime = (now - S.netStart) / 1000;
}

void startProbe(uint32_t now) {
  S.wanted = true;
  S.hold = false;
  S.ecu = E_PROBING;
  S.probeStart = now;
  S.link.clear();
  S.link.present = true;
  S.link.simulated = true;
  S.link.state = ui::LS_PROBING;
}

void stopEcu() {
  S.wanted = false;
  S.ecu = E_IDLE;
  S.link.clear();
}

// Tiến trình dò theo thời gian (giả lập; thời lượng chọn để nhìn rõ từng giai đoạn).
void advanceProbe(uint32_t now) {
  if (S.ecu != E_PROBING) return;
  uint32_t t = now - S.probeStart;
  ui::LinkInfo& L = S.link;
  L.present = true; L.simulated = true; L.state = ui::LS_PROBING;
  L.attemptMax = 18;
  L.elapsedSec = t / 1000;
  if (t < 1800) {
    L.stage = ui::LG_WAKE; L.attempt = 1 + t / 450; L.wakeVariant = (t / 900) & 1; L.timing = 1 + (t / 600) % 3;
  } else if (t < 3000) {
    L.stage = ui::LG_IDENTIFY; L.attempt = 4; L.wakeVariant = 0; L.timing = 2; L.echo = 1;
  } else if (S.failMode == 1) {
    L.clear(); L.present = true; L.simulated = true;
    L.state = ui::LS_FAILED; L.stage = ui::LG_WAKE; L.fail = ui::LF_NORESP; L.attempt = 18; L.attemptMax = 18;
    L.elapsedSec = t / 1000; L.wakeVariant = 2; L.timing = 1;
    S.ecu = E_FAILED; S.wanted = false;
  } else if (t < 6200) {
    L.stage = ui::LG_TABLES; L.ecmValid = true;
    const uint8_t id[5] = {0x01, 0x03, 0xFD, 0x11, 0x01};
    memcpy(L.ecm, id, 5);
    setStr(L.ecmLabel, sizeof L.ecmLabel, "K2CA-V11-V01");
    setStr(L.profileId, sizeof L.profileId, "honda_k2ca");
    L.tblTotal = 55; L.tblDone = (uint16_t)(55 * (t - 3000) / 3200);
    L.nData = L.tblDone / 11; L.nList = 1; L.listId[0] = 0x00; L.listLen[0] = 5;
    L.attempt = 4; L.timing = 2; L.echo = 1;
  } else {
    sampleConnected(L);
    L.elapsedSec = t / 1000;
    S.ecu = E_CONNECTED;
  }
}

void fillEcuData(float tSec) {
  ui::demoFill(S.data, tSec);   // dữ liệu giả của ECU mô phỏng trong chip cũng là xe nổ máy không tải rồi vặn ga
  for (int m = 0; m < ui::M_COUNT; m++) S.data.candidate[m] = true;
  S.data.candidate[ui::M_DTC] = false;
  S.data.v[ui::M_DTC] = 0;
}

}  // namespace

SIM_API void sim_init(uint32_t nowMs) {
  stSeed();
  S.spr.deleteSprite();
  S.spr.setColorDepth(16);
  S.spr.createSprite(ui::SCR_W, ui::SCR_H);
  S.ecu = E_IDLE; S.wanted = false; S.link.clear();   // sim_init gọi lại được: máy mới, chưa kết nối
  S.app = new ui::App();
  S.app->cfg.defaults();
  if (const char* e = getenv("SIM_PORT")) S.app->cfg.port = (e[0] == '1');   // chụp/xem bản dọc: SIM_PORT=1
  S.app->begin(&S.spr, nowMs);
  if (S.app->curW() != ui::SCR_W) { S.spr.deleteSprite(); S.spr.createSprite(S.app->curW(), S.app->curH()); }
  S.tStart = nowMs;
  S.netStart = nowMs;
  S.lastFrame = 0;
  S.hold = true;               // như g_ecuHold: không tự dò, chờ người dùng nhấn BẮT ĐẦU
  S.net.wifi = ui::NWM_OFF;    // mặc định của thiết bị: WiFi tắt, Bluetooth bật, USB Serial
  S.net.usb = ui::NUM_SERIAL;
  deriveNet(nowMs);
  S.started = true;
}

// Một vòng loop(). Trả về số vùng cần cập nhật (0 = không có gì đổi).
SIM_API int sim_loop(uint32_t now) {
  if (!S.started) return 0;
  ui::App& app = *S.app;
  app.touch(S.down, S.lx, S.ly, now);
  S.nDirtyOut = 0;
  if (now - S.lastFrame < 20) return 0;
  S.lastFrame = now;
  float tSec = (now - S.tStart) / 1000.0f;

  if (app.cfg.demo) {
    if (S.wanted) stopEcu();
    S.hold = true;
    ui::demoFill(S.data, tSec);
    S.link.clear();
  } else {
    advanceProbe(now);   // chỉ dò khi người dùng yêu cầu (LR_CONNECT), không tự dò lúc khởi động hay khi tắt DEMO
    if (S.ecu == E_CONNECTED) {
      fillEcuData(tSec);
      S.link.framesRx = (now - S.probeStart) / 12;
      S.link.elapsedSec = (now - S.probeStart) / 1000;
      if (S.link.calState == 1) { S.link.calSec = (now - S.calStart) / 1000; S.link.calFrames = (uint16_t)(S.link.calSec * 7); }
    } else {
      S.data.clear();
    }
  }
  for (int m = 0; m < ui::M_COUNT; m++)
    if (S.ovOn[m]) { S.data.v[m] = S.ovVal[m]; S.data.valid[m] = true; S.data.connected = true; }

  deriveNet(now);
  app.feed(S.data);
  app.feedLink(S.link);
  app.feedNet(S.net);
  app.feedStore(S.stv);
  app.feedUpd(S.upd);
  app.tick(now);
  { ui::StoreReq sr; if (app.takeStoreReq(sr)) { stApply(sr); stBuild(sr); app.feedStore(S.stv); } }

  // việc ở trang Thiết bị và kết nối (thiết bị thật: net_service ghi NVS rồi khởi động lại)
  ui::NetEdit ed;
  if (app.takeNetApply(ed)) {
    const bool needReboot = ed.usb >= 0 && ed.usb != S.net.usb;
    const bool wifiChg = (ed.wifi >= 0 && ed.wifi != S.net.wifi) || ed.hasSsid || ed.hasPass;
    if (ed.ble >= 0) S.net.ble = ed.ble != 0;
    if (ed.wifi >= 0) S.net.wifi = (uint8_t)ed.wifi;
    if (ed.usb >= 0) S.net.usb = (uint8_t)ed.usb;
    if (ed.devlink >= 0) S.net.devlink = ed.devlink != 0;
    if (ed.hasSsid) snprintf(S.net.ssid, sizeof S.net.ssid, "%s", ed.ssid);
    if (ed.hasPass) snprintf(S.staPass, sizeof S.staPass, "%s", ed.pass);
    if (needReboot) S.rebootAt = now + 2500;   // như thiết bị thật: chỉ cổng USB khởi động lại; WiFi / DevLink / Bluetooth áp dụng ngay
    else if (wifiChg) S.wifiAt = now;
  }
  if (app.takeFactoryReset()) {   // như thiết bị thật: xóa WiFi + mã ghép nối, khởi động lại → hiện điều khoản
    S.net.ssid[0] = 0;
    S.staPass[0] = 0;
    S.net.wifi = ui::NWM_OFF;
    S.rebootAt = now + 2500;
  }
  if (app.takeNetNewKey()) {
    static const char* const KEYS[] = {"B4H9T6WZ", "N2D8F5KC", "Q8M4X2TN"};
    static int ki = 0;
    snprintf(S.net.key, sizeof S.net.key, "%s", KEYS[ki++ % 3]);   // áp dụng ngay, không khởi động lại
  }
  if (S.rebootAt && now >= S.rebootAt) {   // "khởi động lại": phiên ECU mất, giao diện về màn hình mở đầu, cấu hình giữ nguyên
    S.rebootAt = 0;
    stopEcu();
    S.hold = true;
    S.netStart = now;
    app.afterReboot();
  }

  for (ui::App::LinkReq r = app.takeLinkRequest(); r != ui::App::LR_NONE; r = app.takeLinkRequest()) {
    S.lastReq = (uint8_t)r;
    switch (r) {
      case ui::App::LR_CONNECT: startProbe(now); break;
      case ui::App::LR_CANCEL: stopEcu(); S.hold = true; break;
      case ui::App::LR_DISCONNECT: stopEcu(); S.hold = true; break;
      case ui::App::LR_REFRESH_DTC: break;   // luồng thật đọc lại mã lỗi; ở đây không có gì để đọc
      case ui::App::LR_CAL_START:
        S.link.calState = 1; S.calStart = now; S.link.calFrames = 0; S.link.calSec = 0; break;
      case ui::App::LR_CAL_STOP:
        if (S.ecu == E_CONNECTED) {
          S.link.calState = 2; S.link.nCal = 20;
          for (int i = 0; i < 20; i++) { S.link.cal[i].mn = S.link.cal[i].mx = (uint8_t)(0x10 + i); S.link.cal[i].cls = ui::LC_CONST; }
          S.link.cal[0].cls = ui::LC_FOLLOWS; S.link.cal[0].corr100 = 99; S.link.cal[0].mn = 0x0A; S.link.cal[0].mx = 0xE0;
          S.link.cal[1].cls = ui::LC_FOLLOWS; S.link.cal[1].corr100 = 91;
          S.link.cal[2].cls = ui::LC_ANTI; S.link.cal[2].corr100 = -88;
          S.link.cal[5].cls = ui::LC_VARIES; S.link.cal[7].cls = ui::LC_VARIES;
        }
        break;
      case ui::App::LR_LOG_SAVE: app.setLinkToast(ui::App::TOAST_LOG_SAVED); break;
      case ui::App::LR_LOG_DUMP: app.setLinkToast(ui::App::TOAST_LOG_SENT); break;
      default: break;
    }
  }
  (void)app.takeBrightnessChanged();
  if (app.takeCalibrateRequest()) app.forceFull();   // hiệu chuẩn cảm ứng chỉ có trên board thật
  (void)app.takeSaveRequest(now);

  if (app.syncOrient()) {   // đổi chiều ngang/dọc: bộ đệm hình đổi kích thước như board
    S.spr.deleteSprite();
    S.spr.setColorDepth(16);
    S.spr.createSprite(app.curW(), app.curH());
    app.setTarget(&S.spr);
    app.forceFull();
  }
  app.render();
  const int CW = app.curW(), CH = app.curH();
  int n = app.dirtyCount();
  if (n > 8) n = 8;
  for (int i = 0; i < n; i++) S.dirtyOut[i] = app.dirty(i);
  S.nDirtyOut = n;
  // đổi sang RGBA chỉ ở vùng đã đổi (giống pushDirty() của board)
  for (int i = 0; i < n; i++) {
    const ui::Rect r = S.dirtyOut[i];
    int x0 = r.x < 0 ? 0 : r.x, y0 = r.y < 0 ? 0 : r.y;
    int x1 = r.x + r.w > CW ? CW : r.x + r.w, y1 = r.y + r.h > CH ? CH : r.y + r.h;
    for (int y = y0; y < y1; y++)
      for (int x = x0; x < x1; x++) {
        uint16_t p = ((uint16_t*)S.spr.getBuffer())[y * CW + x];
        p = (uint16_t)((p >> 8) | (p << 8));   // sprite lưu big-endian (kiểu SPI) → đổi về thứ tự máy
        uint8_t r5 = (p >> 11) & 31, g6 = (p >> 5) & 63, b5 = p & 31;
        uint8_t* o = &S.rgba[(y * CW + x) * 4];
        o[0] = (uint8_t)((r5 << 3) | (r5 >> 2));    // dãn 5/6 bit → 8 bit như bộ điều khiển ST7796
        o[1] = (uint8_t)((g6 << 2) | (g6 >> 4));
        o[2] = (uint8_t)((b5 << 3) | (b5 >> 2));
        o[3] = 255;
      }
  }
  return n;
}

SIM_API void sim_touch(int down, int x, int y) {
  S.down = down != 0;
  if (down) { S.lx = x; S.ly = y; }
}
SIM_API const uint8_t* sim_rgba() { return S.rgba; }
SIM_API int sim_dirty(int i, int* xywh) {
  if (i < 0 || i >= S.nDirtyOut) return 0;
  xywh[0] = S.dirtyOut[i].x; xywh[1] = S.dirtyOut[i].y; xywh[2] = S.dirtyOut[i].w; xywh[3] = S.dirtyOut[i].h;
  return 1;
}
SIM_API int sim_width() { return S.app ? S.app->curW() : ui::SCR_W; }
SIM_API int sim_height() { return S.app ? S.app->curH() : ui::SCR_H; }

// --- điều khiển của trang demo (không có trên board) ---
SIM_API void sim_set_override(int metric, int on, float v) {
  if (metric < 0 || metric >= ui::M_COUNT) return;
  S.ovOn[metric] = on != 0;
  S.ovVal[metric] = v;
}
SIM_API void sim_set_fail_mode(int m) { S.failMode = m; }
SIM_API void sim_button(int longPress) { S.app->buttonPress(longPress != 0, S.lastFrame); }
SIM_API void sim_force_redraw() { if (S.app) S.app->forceFull(); }

// --- đọc trạng thái để trang hiển thị ---
SIM_API int sim_page() { return S.app ? (int)S.app->page() : 0; }
SIM_API int sim_demo() { return S.app ? S.app->cfg.demo : 0; }
SIM_API int sim_ecu_state() { return (int)S.ecu; }
SIM_API int sim_last_request() { int r = S.lastReq; S.lastReq = 0; return r; }
// độ sáng đèn nền (0..255) đúng công thức applyBrightness() của MotoECU.ino
SIM_API int sim_backlight() { return S.app ? 25 + (S.app->cfg.brightness - 10) * 230 / 90 : 255; }
SIM_API int sim_fahrenheit() { return S.app ? S.app->cfg.fahrenheit : 0; }
