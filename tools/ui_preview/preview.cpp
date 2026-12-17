// Chương trình xem thử giao diện trên PC: vẽ ui.h vào sprite 480x320 rồi ghi ra file PPM.
// Build: xem CMakeLists.txt (cần LovyanGFX + libsdl2-dev; không mở cửa sổ nào).
#include <cstdio>
#include <cstdlib>
#include <string>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "../../firmware/MotoECU/src/ui/ui.h"

static lgfx::LGFX_Sprite* spr;

static void savePPM(const std::string& path) {
  FILE* f = fopen(path.c_str(), "wb");
  fprintf(f, "P6\n%d %d\n255\n", ui::SCR_W, ui::SCR_H);
  for (int y = 0; y < ui::SCR_H; y++)
    for (int x = 0; x < ui::SCR_W; x++) {
      auto c = spr->readPixelRGB(x, y);
      unsigned char p[3] = {c.R8(), c.G8(), c.B8()};
      fwrite(p, 1, 3, f);
    }
  fclose(f);
  printf("ghi %s\n", path.c_str());
}

struct Sim {
  ui::App app;
  ui::Data d;
  ui::LinkInfo L;
  bool demoData = true;
  uint32_t now = 0;
  void frame(float t) {
    if (demoData) ui::demoFill(d, t);
    app.feed(d);
    app.feedLink(L);
    app.tick(now);
    app.render();
  }
  void tap(int x, int y, float t, int holdMs = 60) {
    app.touch(true, x, y, now); frame(t);
    now += holdMs;
    app.touch(true, x, y, now); frame(t);
    now += 20;
    app.touch(false, x, y, now); frame(t);
    now += 20;
  }
};

static void setStr(char* dst, size_t n, const char* s) { snprintf(dst, n, "%s", s); }

// Dữ liệu LinkInfo giả cho ảnh xem thử (KHÔNG phải kết quả dò thật)
static void fakeConnected(ui::LinkInfo& L, uint8_t verdict) {
  L.clear();
  L.present = true;
  L.state = ui::LS_CONNECTED; L.stage = ui::LG_DONE;
  L.attempt = 3; L.attemptMax = 18;
  L.wakeVariant = 0; L.timing = 2; L.echo = 1;
  L.ecmValid = true; const uint8_t id[5] = {0x01, 0x03, 0xFD, 0x11, 0x01}; memcpy(L.ecm, id, 5);
  setStr(L.ecmLabel, sizeof L.ecmLabel, "K2CA-V11-V01");
  setStr(L.profileId, sizeof L.profileId, "honda_k2ca");
  L.nData = 5; L.nEmpty = 38; L.nSilent = 11; L.nBad = 1; L.tblDone = L.tblTotal = 55;
  const uint8_t ids[5] = {0x00, 0x11, 0x17, 0x20, 0xD1}, ln[5] = {5, 15, 16, 10, 8};
  L.nList = 5; memcpy(L.listId, ids, 5); memcpy(L.listLen, ln, 5);
  L.primaryTable = 0x17;
  L.verdict = verdict;
  L.framesScored = 8;
  L.nRank = 3;
  setStr(L.rank[0].id, 20, "k2c_t17"); L.rank[0].score = verdict == ui::LV_NONE ? 12 : 78; L.rank[0].viol = verdict == ui::LV_NONE ? 3 : 0;
  setStr(L.rank[1].id, 20, "ab2023_t17"); L.rank[1].score = verdict == ui::LV_AMBIGUOUS ? 74 : 31; L.rank[1].viol = verdict == ui::LV_AMBIGUOUS ? 0 : 2;
  setStr(L.rank[2].id, 20, "wave_t17"); L.rank[2].score = 9; L.rank[2].viol = 4;
  if (verdict != ui::LV_NONE) setStr(L.layoutId, sizeof L.layoutId, "k2c_t17");
  L.dtcRead = true; L.nDtcCur = 0; L.nDtcSto = 2; L.dtcSto[0][0] = 12; L.dtcSto[0][1] = 1; L.dtcSto[1][0] = 33; L.dtcSto[1][1] = 2;
  L.framesRx = 1843; L.reconnects = 1; L.elapsedSec = 47;
}

int main(int argc, char** argv) {
  std::string out = argc > 1 ? argv[1] : ".";
  spr = new lgfx::LGFX_Sprite();
  spr->setColorDepth(16);
  spr->createSprite(ui::SCR_W, ui::SCR_H);

  Sim s;
  s.app.cfg.defaults();
  s.app.begin(spr, 0, ui::App::P_DASH);
  // chạy vài giây để có lịch sử
  float t = 0;
  for (int i = 0; i < 40 * 30; i++) { t = i * 0.025f; s.now = (uint32_t)(t * 1000); s.frame(t); }
  s.frame(t);
  savePPM(out + "/dash.ppm");

  // nhấn vào ô 0 -> chi tiết
  s.tap(60, 100, t);
  s.frame(t); s.now += 200; s.frame(t);
  savePPM(out + "/detail_ect.ppm");
  s.tap(200, 200, t);  // quay lại
  s.frame(t);
  // nhấn vào đồng hồ
  s.tap(240, 120, t); s.now += 200; s.frame(t);
  savePPM(out + "/detail_rpm.ppm");
  s.tap(200, 200, t);

  // cài đặt
  s.tap(455, 17, t); s.frame(t);
  savePPM(out + "/set_general.ppm");
  const int tabx[5] = {52, 146, 240, 334, 428};
  const char* names[5] = {"general", "slots", "alarm", "gauge", "sensor"};
  for (int i = 1; i < 5; i++) { s.tap(tabx[i], 56, t); s.frame(t); savePPM(out + "/set_" + names[i] + ".ppm"); }
  // đổi ô: bấm ô 0 ở tab ô hiển thị
  s.tap(tabx[1], 56, t);
  s.tap(80, 130, t); s.frame(t);
  printf("slot0 = %d\n", s.app.cfg.slot[0]);
  s.tap(10, 10, t);  // không trúng gì
  s.tap(40, 17, t);  // quay lại
  s.frame(t);
  savePPM(out + "/dash_after.ppm");

  // cảnh báo / báo động + °F + mph
  s.app.cfg.fahrenheit = 1; s.app.cfg.mph = 1;
  s.d.clear();
  ui::demoFill(s.d, t);
  s.d.v[ui::M_ECT] = 118; s.d.v[ui::M_BATT] = 12.1f; s.d.v[ui::M_RPM] = 9150; s.d.v[ui::M_DTC] = 2;
  s.app.feed(s.d); s.app.forceFull(); s.app.tick(s.now); s.app.render();
  savePPM(out + "/dash_alarm.ppm");

  // chưa có ECU (tắt DEMO)
  s.app.cfg.demo = 0; s.app.cfg.fahrenheit = 0; s.app.cfg.mph = 0;
  s.d.clear();
  s.app.feed(s.d); s.app.forceFull(); s.app.tick(s.now); s.app.render();
  savePPM(out + "/dash_noecu.ppm");

  // ================== trang Kết nối ECU ==================
  s.demoData = false;
  s.app.cfg.demo = 0;
  // 1) chưa kết nối
  s.d.clear(); s.L.clear();
  s.app.feed(s.d); s.app.forceFull(); s.frame(t);
  savePPM(out + "/dash_idle2.ppm");
  s.tap(140, 17, t); s.frame(t);                       // chạm chip trạng thái → trang Kết nối
  savePPM(out + "/link_idle.ppm");
  printf("page=%d\n", (int)s.app.page());
  // 2) đang dò (pha đánh thức)
  s.L.clear(); s.L.present = true; s.L.state = ui::LS_PROBING; s.L.stage = ui::LG_WAKE; s.L.attempt = 5; s.L.attemptMax = 18;
  s.L.wakeVariant = 1; s.L.timing = 3;
  s.now += 400; s.frame(t); s.now += 400; s.frame(t);
  savePPM(out + "/link_probing.ppm");
  // 3) đang dò (kiểm kê bảng)
  s.L.stage = ui::LG_TABLES; s.L.wakeVariant = 0; s.L.timing = 2; s.L.echo = 1; s.L.ecmValid = true;
  { const uint8_t id[5] = {0x01, 0x04, 0xDF, 0x11, 0x01}; memcpy(s.L.ecm, id, 5); }
  setStr(s.L.ecmLabel, sizeof s.L.ecmLabel, "K2CF-VA1-V01"); setStr(s.L.profileId, sizeof s.L.profileId, "honda_k2cf_k2cj");
  s.L.tblDone = 23; s.L.tblTotal = 55; s.L.nData = 2; s.L.nList = 2; s.L.listId[0] = 0x00; s.L.listLen[0] = 5; s.L.listId[1] = 0x11; s.L.listLen[1] = 15;
  s.now += 600; s.frame(t); s.now += 600; s.frame(t);
  savePPM(out + "/link_tables_progress.ppm");
  // 4) không dò được
  s.L.clear(); s.L.present = true; s.L.state = ui::LS_FAILED; s.L.stage = ui::LG_WAKE; s.L.fail = ui::LF_NORESP; s.L.attempt = 18; s.L.attemptMax = 18; s.L.elapsedSec = 96;
  s.L.wakeVariant = 2; s.L.timing = 1;
  s.now += 600; s.frame(t); s.now += 600; s.frame(t);
  savePPM(out + "/link_failed.ppm");
  // 5) đã kết nối – bố cục ứng viên
  fakeConnected(s.L, ui::LV_CONFIDENT);
  s.L.nCandidate = 8;
  s.d.connected = true;
  for (int m = 0; m < ui::M_COUNT; m++) { s.d.valid[m] = true; s.d.candidate[m] = true; }
  s.d.v[ui::M_RPM] = 1480; s.d.v[ui::M_ECT] = 71; s.d.v[ui::M_IAT] = 31; s.d.v[ui::M_TPS] = 4; s.d.v[ui::M_MAP] = 38; s.d.v[ui::M_O2] = 0.42f;
  s.d.v[ui::M_BATT] = 12.8f; s.d.v[ui::M_SPEED] = 0; s.d.v[ui::M_INJ] = 1.6f; s.d.v[ui::M_IGN] = 12; s.d.v[ui::M_DTC] = 0;
  s.d.candidate[ui::M_DTC] = false;
  s.now += 600; s.frame(t); s.now += 600; s.frame(t);
  savePPM(out + "/link_overview.ppm");
  s.tap(146, 56, t); s.now += 300; s.frame(t); savePPM(out + "/link_tab_tables.ppm");
  s.tap(240, 56, t); s.now += 300; s.frame(t); savePPM(out + "/link_tab_layout.ppm");
  s.tap(334, 56, t); s.now += 300; s.frame(t); savePPM(out + "/link_tab_dtc.ppm");
  s.tap(428, 56, t); s.now += 300; s.frame(t); savePPM(out + "/link_tab_analyze_idle.ppm");
  // phân tích: đã chụp
  s.L.calState = 2; s.L.calFrames = 187; s.L.calSec = 26; s.L.nCal = 20;
  for (int i = 0; i < 20; i++) { s.L.cal[i].mn = s.L.cal[i].mx = (uint8_t)(0x10 + i); s.L.cal[i].cls = ui::LC_CONST; }
  s.L.cal[0].cls = ui::LC_FOLLOWS; s.L.cal[0].corr100 = 99; s.L.cal[0].mn = 0x0A; s.L.cal[0].mx = 0xE0;
  s.L.cal[1].cls = ui::LC_FOLLOWS; s.L.cal[1].corr100 = 91; s.L.cal[2].cls = ui::LC_ANTI; s.L.cal[2].corr100 = -88;
  s.L.cal[5].cls = ui::LC_VARIES; s.L.cal[7].cls = ui::LC_VARIES;
  s.app.setLinkToast(ui::App::TOAST_LOG_SAVED);
  s.now += 600; s.frame(t); s.now += 600; s.frame(t);
  savePPM(out + "/link_tab_analyze_done.ppm");
  // bấm nút → yêu cầu
  s.tap(90, 268, t);
  printf("request=%d (mong doi %d = LR_CAL_START/STOP)\n", (int)s.app.takeLinkRequest(), (int)ui::App::LR_CAL_START);
  // bố cục AMBIGUOUS / NONE
  s.tap(240, 56, t);
  fakeConnected(s.L, ui::LV_AMBIGUOUS); s.now += 600; s.frame(t); s.now += 600; s.frame(t); savePPM(out + "/link_layout_amb.ppm");
  fakeConnected(s.L, ui::LV_NONE); s.now += 600; s.frame(t); s.now += 600; s.frame(t); savePPM(out + "/link_layout_none.ppm");
  // về trang chính: chip "ECU · ứng viên" + chấm vàng trên thẻ
  s.tap(40, 17, t); s.frame(t);
  s.app.feed(s.d); s.app.forceFull(); s.frame(t);
  savePPM(out + "/dash_candidate.ppm");
  s.tap(60, 100, t); s.now += 200; s.frame(t); savePPM(out + "/detail_candidate.ppm");
  s.tap(200, 200, t);

  // ================== kiểm tra tự động luồng cảm ứng của trang Kết nối ECU ==================
  int fails = 0;
  auto check = [&](bool ok, const char* what) { if (!ok) { fails++; printf("FAIL: %s\n", what); } else printf("ok: %s\n", what); };
  using App = ui::App;
  s.app.cfg.demo = 1; s.app.cfg.hintYear = 0; s.app.cfg.techMode = 0;
  s.demoData = false; s.d.clear(); s.L.clear();
  s.app.forceFull(); s.frame(t);
  check(s.app.page() == App::P_DASH, "dang o man hinh chinh");
  s.tap(140, 17, t); check(s.app.page() == App::P_LINK, "cham chip trang thai -> trang Ket noi ECU");
  s.tap(89, 294, t);
  check(s.app.takeLinkRequest() == App::LR_CONNECT && s.app.cfg.demo == 0, "bam Ket noi -> LR_CONNECT va tat DEMO");
  check(s.app.takeLinkRequest() == App::LR_NONE, "hang doi rong sau khi lay");
  s.L.clear(); s.L.present = true; s.L.state = ui::LS_PROBING; s.L.stage = ui::LG_WAKE; s.frame(t); s.now += 400; s.frame(t);
  s.tap(89, 294, t); check(s.app.takeLinkRequest() == App::LR_CANCEL, "dang do: nut Huy -> LR_CANCEL");
  fakeConnected(s.L, ui::LV_CONFIDENT); s.L.nCandidate = 3; s.frame(t); s.now += 400; s.frame(t);
  s.tap(358, 294, t); check(s.app.cfg.realKline == 1, "chon nguon: K-line that");
  s.tap(290, 294, t); check(s.app.cfg.realKline == 0, "chon nguon: mo phong");
  s.tap(146, 56, t);                                             // tab Bảng
  s.tap(433, 248, t); check(s.app.cfg.hintYear == 2015, "doi xe: + tu Auto -> 2015");
  s.tap(433, 248, t); check(s.app.cfg.hintYear == 2016, "doi xe: + -> 2016");
  s.tap(299, 248, t); s.tap(299, 248, t); s.tap(299, 248, t); check(s.app.cfg.hintYear == 0, "doi xe: - ve Auto va khong am");
  for (int i = 0; i < 20; i++) s.tap(433, 248, t);
  check(s.app.cfg.hintYear == 2026, "doi xe: chan tren 2026");
  s.tap(432, 281, t); check(s.app.cfg.techMode == 1, "bat che do ky thuat");
  s.tap(432, 281, t); check(s.app.cfg.techMode == 0, "tat che do ky thuat");
  s.tap(334, 56, t);                                             // tab Mã lỗi
  s.tap(89, 260, t); check(s.app.takeLinkRequest() == App::LR_REFRESH_DTC, "Doc lai -> LR_REFRESH_DTC");
  s.tap(428, 56, t);                                             // tab Phân tích
  s.tap(89, 268, t); check(s.app.takeLinkRequest() == App::LR_CAL_START, "Bat dau chup -> LR_CAL_START");
  s.L.calState = 1; s.now += 600; s.frame(t); s.now += 600; s.frame(t);
  s.tap(89, 268, t); check(s.app.takeLinkRequest() == App::LR_CAL_STOP, "dang chup: nut Dung -> LR_CAL_STOP");
  s.tap(310, 268, t); check(s.app.takeLinkRequest() == App::LR_LOG_SAVE, "Luu log -> LR_LOG_SAVE");
  s.tap(415, 268, t); check(s.app.takeLinkRequest() == App::LR_LOG_DUMP, "Xuat Serial -> LR_LOG_DUMP");
  // mất kết nối: nút bị khóa, không phát yêu cầu
  s.L.state = ui::LS_LOST; s.now += 600; s.frame(t); s.now += 600; s.frame(t);
  s.tap(89, 268, t); check(s.app.takeLinkRequest() == App::LR_NONE, "khong ket noi: nut chup bi khoa");
  s.tap(334, 56, t); s.tap(89, 260, t); check(s.app.takeLinkRequest() == App::LR_NONE, "khong ket noi: Doc lai bi khoa");
  s.tap(40, 17, t); check(s.app.page() == App::P_DASH, "Quay lai -> man hinh chinh");
  // chip: nguồn mô phỏng luôn hiện DEMO, kể cả khi không bật DEMO
  s.app.cfg.demo = 0; fakeConnected(s.L, ui::LV_CONFIDENT); s.L.simulated = true; s.d.connected = true;
  for (int m = 0; m < ui::M_COUNT; m++) { s.d.valid[m] = true; s.d.candidate[m] = false; }
  s.app.forceFull(); s.now += 600; s.frame(t); s.now += 600; s.frame(t);
  savePPM(out + "/dash_simulated.ppm");
  s.tap(140, 17, t); s.now += 400; s.frame(t); savePPM(out + "/link_simulated.ppm");
  printf("%s (%d loi)\n", fails ? "PREVIEW CHECK FAIL" : "PREVIEW CHECK OK", fails);
  return fails ? 1 : 0;
}
