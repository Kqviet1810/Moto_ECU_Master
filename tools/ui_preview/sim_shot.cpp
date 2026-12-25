// sim_shot.cpp - kiểm tra bản mô phỏng (ui_sim.cpp) trên PC: chạy kịch bản cảm ứng rồi ghi ảnh PPM + kiểm các điều kiện.
//   build: tools/ui_preview/build_sim.sh native   ->   ./sim_shot <thư mục ra>
#define UI_AUDIT
#include <string>
#include <vector>
struct AuditBox { int x, y, w, h; };
static std::vector<AuditBox> g_boxes;
namespace ui { void uiAuditHook(int x, int y, int w, int h, int) { g_boxes.push_back({x, y, w, h}); } }
#include "ui_sim.cpp"

using App = ui::App;
static uint32_t g_now = 1000;
static void run(uint32_t ms) { for (uint32_t t = 0; t < ms; t += 20) { g_now += 20; sim_loop(g_now); } }
static void tap(int x, int y, uint32_t holdMs = 80) {
  sim_touch(1, x, y); run(holdMs);
  sim_touch(0, x, y); run(80);
}
// Kiểm bố cục: vẽ lại cả trang rồi báo chữ/biểu tượng đè lên nhau hoặc tràn ra ngoài màn hình (hộp bao mực của từng nhãn).
static int g_auditIssues = 0;
static void audit(const char* name) {
  g_boxes.clear();
  S.app->forceFull();
  run(60);
  std::vector<AuditBox> u;
  for (auto& b : g_boxes) {
    bool dup = false;
    for (auto& c : u) if (c.x == b.x && c.y == b.y && c.w == b.w && c.h == b.h) { dup = true; break; }
    if (!dup) u.push_back(b);
  }
  for (auto& b : u)
    if (b.x < 0 || b.y < 0 || b.x + b.w > S.app->curW() || b.y + b.h > S.app->curH()) {
      printf("AUDIT %s: ngoai man hinh (%d,%d %dx%d)\n", name, b.x, b.y, b.w, b.h);
      g_auditIssues++;
    }
  for (size_t i = 0; i < u.size(); i++)
    for (size_t j = i + 1; j < u.size(); j++) {
      int ox = std::min(u[i].x + u[i].w, u[j].x + u[j].w) - std::max(u[i].x, u[j].x);
      int oy = std::min(u[i].y + u[i].h, u[j].y + u[j].h) - std::max(u[i].y, u[j].y);
      if (ox >= 2 && oy >= 2) {
        printf("AUDIT %s: de nhau (%d,%d %dx%d) va (%d,%d %dx%d)\n", name, u[i].x, u[i].y, u[i].w, u[i].h, u[j].x, u[j].y, u[j].w, u[j].h);
        g_auditIssues++;
      }
    }
}
static void save(const std::string& out, const char* name) {
  run(100);
  audit(name);
  std::string p = out + "/" + name + ".ppm";
  FILE* f = fopen(p.c_str(), "wb");
  fprintf(f, "P6\n%d %d\n255\n", S.app->curW(), S.app->curH());
  const uint8_t* q = sim_rgba();
  for (int i = 0; i < S.app->curW() * S.app->curH(); i++) fwrite(q + i * 4, 1, 3, f);
  fclose(f);
}
static int fails = 0;
static void check(bool ok, const char* what) { if (!ok) { fails++; printf("FAIL: %s\n", what); } else printf("ok: %s\n", what); }
static ui::Config& cfg() { return S.app->cfg; }
static int page() { return sim_page(); }
static void tapAct(int a, int arg = 0) {   // bấm đúng nút theo hành động
  int x, y;
  if (!S.app->hitPos(a, arg, x, y)) { fails++; printf("FAIL: khong co vung bam %d/%d\n", a, arg); return; }
  tap(x, y);
}
static void skipSplash() { if (page() == App::P_SPLASH) tap(240, 160); }   // sau khoi dong lai co man chao: cham de bo qua
static uint32_t px(int x, int y) { const uint8_t* o = sim_rgba() + (y * S.app->curW() + x) * 4; return ((uint32_t)o[0] << 16) | ((uint32_t)o[1] << 8) | o[2]; }
static bool near(uint32_t a, uint32_t b, int tol = 10) {
  return abs((int)((a >> 16) & 255) - (int)((b >> 16) & 255)) <= tol && abs((int)((a >> 8) & 255) - (int)((b >> 8) & 255)) <= tol &&
         abs((int)(a & 255) - (int)(b & 255)) <= tol;
}
static void openRead() {   // màn hình chính → ô "Đọc ECU"
  if (S.app->isPortrait()) tap(58, 260); else tap(56, 232);
}
static void press(bool longPress) { sim_button(longPress ? 1 : 0); run(80); }
static bool sheetShown() { return near(px(60, 222), ui::col::CARD_TOP); }   // hộp điều khoản nổi
static bool nudgeShown() { return near(px(250, 125), ui::col::CARD_TOP); }   // thanh nhắc WiFi che thẻ "Chuẩn bị"

// bàn phím: chạm vào phím theo ký tự ở lớp chữ thường
static void key(char c) {
  static const char* R[4] = {"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm"};
  for (int r = 0; r < 4; r++) {
    const char* p = strchr(R[r], c);
    if (!p) continue;
    int i = (int)(p - R[r]), cnt = (int)strlen(R[r]);
    int x0, y = 84 + r * 42 + 19;
    if (r < 3) x0 = (480 - (cnt * 43 + (cnt - 1) * 4)) / 2;
    else x0 = (480 - (62 + 4 + cnt * 43 + (cnt - 1) * 4 + 4 + 62)) / 2 + 66;
    tap(x0 + i * 47 + 21, y, 60);
    return;
  }
}

int main(int argc, char** argv) {
  std::string out = argc > 1 ? argv[1] : ".";
  sim_init(g_now); S.app->sanitize();
  run(500);
  // ---- mở máy: màn chào → màn hình chính (V1.1: không còn điều khoản, nhắc WiFi, cam kết dữ liệu) ----
  save(out, "00a_splash");
  check(page() == App::P_SPLASH, "mo may -> man chao");
  run(600); save(out, "00a2_splash");
  run(450); save(out, "00a3_splash");
  check(page() == App::P_SPLASH, "man chao con dang chay (thanh tien trinh)");
  run(1100);
  check(page() == App::P_HOME, "het man chao -> man hinh chinh");
  check(cfg().termsVer == App::TERMS_VER && cfg().light == 0 && cfg().port == 0, "V1.1: khong dieu khoan, chi giao dien toi, chi man hinh ngang");
  const int tint0 = getenv("SIM_TINT") ? atoi(getenv("SIM_TINT")) : 0;   // SIM_TINT=1: chạy cả kịch bản ở tông xanh dương (xem trang Kết nối, Cài đặt ở tông này)
  // hiệu ứng nhấn: giữ ô "Chẩn đoán lỗi" rồi trượt tay ra ngoài (không mở trang)
  sim_touch(1, 183, 243); run(200); save(out, "01b_home_press");
  sim_touch(1, 5, 150); run(100); sim_touch(0, 5, 150); run(200);
  check(page() == App::P_HOME, "tha tay ngoai o -> o lai man hinh chinh");
  if (tint0) cfg().light = (uint8_t)tint0;
  run(4000); save(out, "01_home");
  check(page() == App::P_HOME && !nudgeShown(), "man hinh chinh: khong hien thanh nhac WiFi");
  check(cfg().demo == 0 && sim_ecu_state() == E_IDLE, "khong tu do ECU, DEMO tat khi khoi dong");
  // đối chiếu bộ đệm: điểm ảnh RGBA phải khớp readPixelRGB của chính LovyanGFX
  int bad = 0;
  for (int y = 0; y < S.app->curH(); y += 7)
    for (int x = 0; x < S.app->curW(); x += 5) {
      auto c = S.spr.readPixelRGB(x, y);
      const uint8_t* o = sim_rgba() + (y * S.app->curW() + x) * 4;
      int dr = abs((int)c.R8() - o[0]), dg = abs((int)c.G8() - o[1]), db = abs((int)c.B8() - o[2]);
      if (dr > 8 || dg > 4 || db > 8) bad++;
    }
  check(bad == 0, "RGBA khop readPixelRGB cua LovyanGFX");

  // ---- trang Đọc ECU; dòng xe luôn tự nhận diện ----
  cfg().realKline = 0;
  openRead(); save(out, "01e_read");
  check(page() == App::P_READ, "o Doc ECU -> trang chuan bi");
  check(cfg().hintModel == 0 && cfg().hintYear == 0, "dong xe tu nhan dien");

  // ---- BẮT ĐẦU: dò → kết nối → tự sang số liệu ----
  tap(240, 276);
  check(page() == App::P_LINK && sim_ecu_state() == E_PROBING, "BAT DAU -> trang Ket noi, dang do");
  check(sim_last_request() == App::LR_CONNECT, "gui yeu cau LR_CONNECT");
  run(1500); save(out, "05_link_probing");
  run(3500); save(out, "06_link_tables");
  run(3500);
  check(sim_ecu_state() == E_CONNECTED && page() == App::P_DASH, "do xong -> tu sang man hinh so lieu");
  save(out, "07_dash_ecu");

  // ---- ngắt kết nối về màn hình chính ----
  tap(140, 17);
  check(page() == App::P_LINK, "cham chip -> trang Ket noi");
  save(out, "08_link_connected");
  tap(160, 285);                         // Ngắt kết nối
  check(page() == App::P_HOME && sim_ecu_state() == E_IDLE, "Ngat ket noi -> ve man hinh chinh");
  check(sim_last_request() == App::LR_DISCONNECT, "gui yeu cau LR_DISCONNECT");

  // ---- dò thất bại: gợi ý kiểm tra ----
  sim_set_fail_mode(1);
  openRead();
  tap(240, 276);
  run(6000);
  check(sim_ecu_state() == E_FAILED && page() == App::P_LINK, "ECU khong tra loi -> o lai trang Ket noi");
  save(out, "09_link_failed");
  tap(45, 17);
  check(page() == App::P_READ, "Quay lai -> trang Doc ECU");
  sim_set_fail_mode(0);
  tap(45, 17);

  // ---- xem thử DEMO (V1.1: không còn nút Dùng thử trên màn hình; mô phỏng bật thẳng cờ DEMO) ----
  cfg().demo = 1; tap(297, 243);
  check(page() == App::P_DASH && cfg().demo == 1, "DEMO -> o Du lieu thoi gian thuc -> man hinh so lieu");
  run(2000); save(out, "10_dash_demo");

  // ---- cài đặt: cột mục bên trái (Màn hình, Ô hiển thị, Vòng tua, Kết nối, Cập nhật) ----
  tap(455, 17); save(out, "11_settings");
  check(page() == App::P_SET, "banh rang -> cai dat");
  tapAct(App::A_CAT, App::C_NET); save(out, "12_net_links");
  check(page() == App::P_NET, "muc Ket noi -> trang Thiet bi va ket noi");
  tap(45, 17);
  check(page() == App::P_SET, "Quay lai -> cai dat");
  tap(45, 17);
  check(page() == App::P_DASH, "Quay lai -> man hinh so lieu");
  tap(140, 17);
  check(page() == App::P_LINK, "cham chip -> trang Ket noi");
  tap(320, 285);                         // Trang đầu
  check(page() == App::P_HOME && cfg().demo == 0, "Trang dau -> man hinh chinh, tat DEMO");

  // ---- thiết bị và kết nối: đổi cấu hình, nhập WiFi bằng bàn phím, áp dụng ----
  tap(412, 17);                         // ô Thiết bị & kết nối
  check(page() == App::P_NET, "o Thiet bi & ket noi -> trang Thiet bi va ket noi");
  tapAct(App::A_NTAB, App::NT_LINKS); save(out, "13_net_links");
  tapAct(App::A_N_BLE, 1);
  tapAct(App::A_N_WIFI, 2);
  tapAct(App::A_NTAB, App::NT_WIFI);
  save(out, "14_net_wifi_empty");
  check(page() == App::P_NET, "van o trang Thiet bi");
  tapAct(App::A_WF_SSID);
  check(page() == App::P_KEYS, "cham o ten WiFi -> ban phim");
  key('h'); key('o'); key('m'); key('e');
  save(out, "15_keys_ssid");
  tap(435, 17);                          // Xong
  check(page() == App::P_NET, "Xong -> tro lai");
  tapAct(App::A_WF_PASS);
  key('a'); key('b'); key('c'); key('d'); key('1'); key('2'); key('3'); key('4');
  tap(228, 62);                          // Hiện
  save(out, "16_keys_pass");
  tap(435, 17);
  save(out, "17_net_wifi_filled");
  check(strcmp(S.app->netInfo().ssid, "") == 0, "chua ap dung: cau hinh that chua doi");
  tapAct(App::A_N_APPLY);
  save(out, "18_applying");
  check(page() == App::P_NET && S.net.wifiState == ui::NWS_CONNECTING && strcmp(S.net.ssid, "home") == 0, "ap dung WiFi nha -> khong khoi dong lai, dang vao mang");
  run(3200);
  check(page() == App::P_NET && S.net.wifi == ui::NWM_STA, "van o trang Thiet bi (khong man chao)");
  check(S.net.wifiState == ui::NWS_OK && strcmp(S.net.ip, "192.168.1.57") == 0, "WiFi vao mang co dia chi IP");
  save(out, "18b_applied");
  tap(45, 17);
  check(page() == App::P_HOME, "Quay lai -> man hinh chinh");
  save(out, "19_home_after");

  // WiFi tự phát: áp dụng ngay, có mã QR vào WiFi
  tap(412, 17); tapAct(App::A_NTAB, App::NT_LINKS); tapAct(App::A_N_WIFI, 1); tapAct(App::A_N_APPLY); run(1000);
  check(page() == App::P_NET && S.net.wifi == ui::NWM_AP && S.net.wifiQr[0], "WiFi tu phat -> ap dung ngay, co ma QR vao WiFi");
  save(out, "22_wifi_ap");
  // Bluetooth cũng áp dụng ngay (ngừng quảng bá + ngắt máy đang nối), không khởi động lại
  tapAct(App::A_N_BLE, 0); tapAct(App::A_N_APPLY); run(1200);
  check(page() == App::P_NET && !S.net.ble, "tat Bluetooth -> ap dung ngay, khong khoi dong lai");
  save(out, "22b_ble_off");
  tapAct(App::A_N_BLE, 1); tapAct(App::A_N_APPLY); run(600);
  check(page() == App::P_NET && S.net.ble, "bat lai Bluetooth ngay");
  tap(45, 17);

  // ---- Cài đặt → Màn hình: xoay 180° ----
  tap(411, 243);
  check(page() == App::P_SET && S.app->settingsCat() == App::C_SCREEN, "Cai dat mo ra muc Man hinh");
  save(out, "40_settings_screen");
  tapAct(App::A_ROT, 1);
  check(cfg().rot == 1 && S.app->takeRotChanged(), "chon Lat 180 -> cfg.rot=1 va bao doi chieu");
  tapAct(App::A_ROT, 0);
  check(cfg().rot == 0 && S.app->takeRotChanged(), "chon Thuong -> cfg.rot=0");
  // tông màu trang chủ: xanh ngọc (mặc định) <-> xanh dương
  tapAct(App::A_THEME, 1); run(200);
  check(cfg().light == 1, "chon mau Xanh -> cfg.light=1"); save(out, "41_settings_blue");
  tap(45, 17); run(500); save(out, "42_home_blue");
  check(page() == App::P_HOME, "ve man hinh chinh voi tong xanh duong");
  tap(411, 243); tapAct(App::A_THEME, tint0); run(200);
  check(cfg().light == tint0 && page() == App::P_SET, "chon lai mau ban dau");
  tapAct(App::A_CAT, App::C_SLOTS); run(100);
  check(S.app->settingsCat() == App::C_SLOTS, "muc O hien thi"); save(out, "61_set_slots");
  tapAct(App::A_CAT, App::C_GAUGE); run(100);
  check(S.app->settingsCat() == App::C_GAUGE, "muc Vong tua"); save(out, "63_set_gauge");
  tapAct(App::A_CAT, App::C_UPD); run(300);
  check(page() == App::P_SET && S.app->settingsCat() == App::C_UPD, "muc Cap nhat"); save(out, "64_set_update");
  tapAct(App::A_CAT, App::C_SCREEN); run(100);
  tap(45, 17);
  // chi tiết thông số (từ số liệu DEMO)
  cfg().demo = 1; tap(297, 243); run(600); save(out, "70_dash_demo");
  tap(60, 100); run(600); save(out, "71_detail");
  check(page() == App::P_DETAIL, "cham o so lieu -> trang chi tiet");
  tap(240, 160); run(300);

  {   // ---- nút chức năng ----
    sim_init(g_now); S.app->sanitize();
    cfg().realKline = 0;
    S.app->afterReboot(); run(3300);
    press(false); check(page() == App::P_READ, "nut: man chinh -> Doc ECU");
    press(false); check(page() == App::P_LINK, "nut: Doc ECU -> bat dau do");
    run(9000); check(page() == App::P_DASH, "do xong -> man so lieu");
    press(false); check(page() == App::P_LINK, "nut: man so lieu -> Ket noi ECU");
    press(false); check(page() == App::P_DASH, "nut: Ket noi ECU -> man so lieu");
    press(true); check(page() == App::P_HOME, "giu nut -> ve man chinh");
    save(out, "130_menu");
    press(true); check(page() == App::P_NET, "giu nut o man chinh -> trang Thiet bi va ket noi");
    press(false); check(page() == App::P_HOME, "nut: trang phu -> quay lai");
  }
  {   // ---- trang Kết nối ECU: bảng, mã lỗi (bảng nổi), phân tích ----
    sim_init(g_now); S.app->sanitize();
    S.app->afterReboot(); run(3300);
    press(false); press(false); run(9000);
    press(false); check(page() == App::P_LINK, "nut o man so lieu -> Ket noi ECU");
    press(false); check(page() == App::P_DASH, "nut o trang Ket noi -> man so lieu");
    press(false);
    save(out, "140_link_over");
    tap(240, 230); run(200); save(out, "141_link_tables");       // chạm ô ba thông số -> bảng chi tiết (13 ô)
    check(page() == App::P_LINK && S.app->linkTab() == App::LT_TABLES, "cham o thong so -> bang chi tiet");
    tap(240, 291); run(200);
    check(page() == App::P_LINK && S.app->linkTab() == App::LT_OVER, "tab Tong quan");
    // V1.1: trang ECU chỉ còn Tổng quan + Chi tiết; ô "Chẩn đoán lỗi" ở màn chính mở thẳng tab Chi tiết khi đã nối ECU
    press(true); check(page() == App::P_HOME, "giu nut -> man chinh");
    tap(183, 243); run(500); save(out, "142_home_diag_tile");
    check(page() == App::P_LINK && S.app->linkTab() == App::LT_TABLES, "o Chan doan loi (da noi ECU) -> trang Ket noi ECU, tab Chi tiet");
    press(true); tap(411, 243); save(out, "145_settings");
    check(page() == App::P_SET, "giu nut -> man chinh -> o Cai dat");
  }
  {   // ---- tự kiểm tra + tải ngầm: thông báo ở màn chính, trang Cập nhật ở các trạng thái mới ----
    sim_init(g_now); S.app->sanitize();
    S.app->afterReboot(); run(3300);
    auto setUpd = [&](uint8_t st, uint8_t pct, uint8_t notice) {
      S.upd.present = true; S.upd.state = st; S.upd.pct = pct; S.upd.notice = notice; S.upd.autoOn = 1;
      strcpy(S.upd.cur, "1.1.0"); strcpy(S.upd.next, st == ui::UU_IDLE ? "" : "1.2.0");
      run(300);
    };
    int hx, hy;
    check(!S.app->hitPos(App::A_NTC_GO, 0, hx, hy), "chua co ban tai san -> khong co thong bao");
    setUpd(ui::UU_READY, 100, 1); save(out, "150_home_notice");
    check(S.app->hitPos(App::A_NTC_GO, 0, hx, hy) && S.app->hitPos(App::A_NTC_LATER, 0, hx, hy), "da tai xong -> man chinh hien thong bao co 2 nut");
    tapAct(App::A_NTC_LATER);
    check(S.app->takeUpdReq() == ui::UQ_LATER, "De sau -> gui UQ_LATER");
    setUpd(ui::UU_READY, 100, 0);
    check(!S.app->hitPos(App::A_NTC_GO, 0, hx, hy), "bam De sau -> thong bao bien mat");
    setUpd(ui::UU_READY, 100, 1);
    tapAct(App::A_NTC_GO);
    check(page() == App::P_SET && S.app->settingsCat() == App::C_UPD && S.app->takeUpdReq() == ui::UQ_INSTALL, "Cap nhat tren thong bao -> trang Cap nhat + gui UQ_INSTALL");
    save(out, "151_upd_ready");
    check(S.app->hitPos(App::A_UPD, ui::UQ_INSTALL, hx, hy) && S.app->hitPos(App::A_UPD, ui::UQ_LATER, hx, hy), "trang Cap nhat (san sang): nut Cap nhat ngay + De sau");
    setUpd(ui::UU_BGLOAD, 42, 0); save(out, "152_upd_bgload");
    tapAct(App::A_UPD, ui::UQ_CANCEL);
    check(S.app->takeUpdReq() == ui::UQ_CANCEL, "dang tai ngam -> nut Huy gui UQ_CANCEL");
    setUpd(ui::UU_IDLE, 0, 0); save(out, "153_upd_idle_auto");
    tapAct(App::A_UPD, ui::UQ_AUTO_OFF);
    check(S.app->takeUpdReq() == ui::UQ_AUTO_OFF, "cong tac tu kiem tra: tat -> UQ_AUTO_OFF");
    S.upd.autoOn = 0; run(300); save(out, "154_upd_idle_auto_off");
    tapAct(App::A_UPD, ui::UQ_AUTO_ON);
    check(S.app->takeUpdReq() == ui::UQ_AUTO_ON, "cong tac tu kiem tra: bat -> UQ_AUTO_ON");
  }
  printf("%s (%d loi)\n", fails ? "SIM CHECK FAIL" : "SIM CHECK OK", fails);
  return fails ? 1 : 0;
}
