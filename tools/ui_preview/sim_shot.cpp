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
static void skipSplash() { if (page() == App::P_SPLASH) tap(240, 160); }   // sau khoi dong lai co man chao: cham de bo qua
static uint32_t px(int x, int y) { const uint8_t* o = sim_rgba() + (y * S.app->curW() + x) * 4; return ((uint32_t)o[0] << 16) | ((uint32_t)o[1] << 8) | o[2]; }
static bool near(uint32_t a, uint32_t b, int tol = 10) {
  return abs((int)((a >> 16) & 255) - (int)((b >> 16) & 255)) <= tol && abs((int)((a >> 8) & 255) - (int)((b >> 8) & 255)) <= tol &&
         abs((int)(a & 255) - (int)(b & 255)) <= tol;
}
static bool sheetShown() { return near(px(420, 100), ui::col::CARD_TOP); }   // hộp điều khoản nổi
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
  sim_init(g_now);
  run(500);
  // ---- mở máy: màn chào → màn hình mở đầu → hộp điều khoản nổi lên; phải xem hết 3 trang mới đồng ý được ----
  save(out, "00a_splash");
  check(page() == App::P_SPLASH, "mo may -> man chao");
  run(600); save(out, "00a2_splash");
  run(450); save(out, "00a3_splash");
  check(page() == App::P_SPLASH, "man chao con dang chay (thanh tien trinh)");
  run(1100);
  check(page() == App::P_HOME && !sheetShown(), "het man chao -> man hinh mo dau, hop dieu khoan chua noi");
  save(out, "00b_home_first");
  run(1000); save(out, "00c_home_sheet");
  check(sheetShown() && cfg().termsVer == 0, "chua dong y dieu khoan -> hop dieu khoan noi len");
  tap(420, 100);
  check(page() == App::P_HOME, "cham ngoai nut tren hop -> khong lam gi");
  tap(337, 195); save(out, "00d_terms_first");
  check(page() == App::P_TERMS && cfg().termsVer == 0, "Doc dieu khoan -> mo cac dieu");
  tap(45, 17);
  check(page() == App::P_HOME, "Quay lai tu dieu khoan -> man hinh mo dau");
  run(1000);
  check(sheetShown(), "chua dong y -> hop noi lai");
  tap(337, 195);
  tap(140, 295);
  check(page() == App::P_TERMS && cfg().termsVer == 0, "chua xem het -> bam dong y khong co tac dung");
  tap(453, 295); save(out, "00e_terms_first2");
  tap(140, 295);
  check(cfg().termsVer == 0, "moi toi trang 2 -> van chua dong y duoc");
  tap(453, 295); save(out, "00f_terms_first3");
  tap(140, 295);
  check(page() == App::P_HOME && cfg().termsVer == 1, "xem het + Toi da doc va dong y -> man hinh mo dau, luu phien ban dieu khoan");
  run(500);
  save(out, "01_home");
  check(page() == App::P_HOME, "khoi dong o man hinh mo dau");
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

  // ---- thanh nhắc WiFi: chỉ hiện sau 3 giây nhàn rỗi; [Kết nối] → màn hình cam kết ----
  check(!nudgeShown(), "chua nhan roi 3 giay -> chua hien thanh nhac WiFi");
  run(3500); save(out, "01b_nudge");
  check(nudgeShown(), "nhan roi > 3 giay, chua vao WiFi -> hien thanh nhac");
  tap(250, 125);
  check(page() == App::P_HOME, "cham vao than thanh nhac khong lam gi");
  tap(338, 106); save(out, "01c_consent");
  check(page() == App::P_CONSENT && cfg().consent == 0, "Ket noi -> man hinh cam ket, chua tick");
  tap(240, 130); save(out, "01c2_consent_detail");
  check(near(px(440, 70), ui::col::CARD_TOP), "bam Xem chi tiet -> mo danh sach dieu duoc thu thap");
  tap(380, 226);
  check(near(px(440, 70), ui::col::BG), "Da hieu -> dong chi tiet");
  tap(240, 227);
  check(page() == App::P_CONSENT && cfg().consent == 0, "chua tick -> Ket noi & dong gop khong bam duoc");
  tap(30, 182); save(out, "01d_consent_tick");
  tap(240, 227);
  check(page() == App::P_NET && cfg().consent == 2 && cfg().consentVer == 1, "da tick -> luu cam ket (phien ban), sang trang WiFi");
  tap(45, 17);
  check(page() == App::P_HOME, "Quay lai -> man hinh mo dau");
  run(3500);
  check(nudgeShown(), "chua dong WiFi -> thanh nhac van con");
  tap(428, 106);
  run(3500);
  check(!nudgeShown(), "De sau -> khong nhac lai cho luot khoi dong nay");

  // ---- chọn xe ----
  tap(370, 150); save(out, "02_vehicle_auto");
  check(page() == App::P_VEH, "cham the Xe -> trang chon xe");
  tap(143, 139);                         // Air Blade
  tap(120, 215);                         // 2019
  check(cfg().hintModel == 1 && cfg().hintYear == 2019, "chon Air Blade 2019");
  save(out, "03_vehicle_ab2019");
  tap(143, 139);                         // bấm lại → bỏ chọn dòng xe
  check(cfg().hintModel == 0, "bam lai dong xe -> bo chon");
  tap(240, 72);                          // Tự nhận diện
  check(cfg().hintModel == 0 && cfg().hintYear == 0, "bam Tu nhan dien -> xoa goi y");
  tap(143, 139); tap(120, 215);
  tap(45, 17);
  check(page() == App::P_HOME, "Quay lai -> man hinh mo dau");
  save(out, "04_home_vehicle");

  // ---- nguồn dữ liệu ----
  tap(320, 210); check(cfg().realKline == 0, "chon nguon: mo phong");
  tap(420, 210); check(cfg().realKline == 1, "chon nguon: K-line that");
  tap(320, 210);                         // dùng ECU mô phỏng cho bước dò bên dưới

  // ---- BẮT ĐẦU: dò → kết nối → tự sang số liệu ----
  tap(135, 233);
  check(page() == App::P_LINK && sim_ecu_state() == E_PROBING, "BAT DAU -> trang Ket noi, dang do");
  check(sim_last_request() == App::LR_CONNECT, "gui yeu cau LR_CONNECT");
  run(1500); save(out, "05_link_probing");
  run(3500); save(out, "06_link_tables");
  run(3500);
  check(sim_ecu_state() == E_CONNECTED && page() == App::P_DASH, "do xong -> tu sang man hinh so lieu");
  save(out, "07_dash_ecu");

  // ---- ngắt kết nối về màn hình mở đầu ----
  tap(140, 17);
  check(page() == App::P_LINK, "cham chip -> trang Ket noi");
  save(out, "08_link_connected");
  tap(66, 294);
  check(page() == App::P_HOME && sim_ecu_state() == E_IDLE, "Ngat ket noi -> ve man hinh mo dau");
  check(sim_last_request() == App::LR_DISCONNECT, "gui yeu cau LR_DISCONNECT");

  // ---- dò thất bại: gợi ý kiểm tra ----
  sim_set_fail_mode(1);
  tap(135, 233);
  run(6000);
  check(sim_ecu_state() == E_FAILED && page() == App::P_LINK, "ECU khong tra loi -> o lai trang Ket noi");
  save(out, "09_link_failed");
  tap(45, 17);
  check(page() == App::P_HOME, "Quay lai -> man hinh mo dau");
  sim_set_fail_mode(0);

  // ---- xem thử DEMO ----
  tap(135, 292);
  check(page() == App::P_DASH && cfg().demo == 1, "Xem thu DEMO -> man hinh so lieu");
  run(2000); save(out, "10_dash_demo");

  // ---- cài đặt: lưới 8 ô, ô Kết nối sang trang Thiết bị ----
  tap(455, 17); save(out, "11_settings");
  check(page() == App::P_SET, "banh rang -> cai dat");
  tap(122, 273); save(out, "12_net_links");
  check(page() == App::P_NET, "o Ket noi -> trang Thiet bi va ket noi");
  tap(45, 17);
  check(page() == App::P_SET, "Quay lai -> cai dat");
  tap(45, 17);                           // về trang số liệu
  check(page() == App::P_DASH, "Quay lai -> man hinh so lieu");
  tap(140, 17);                          // chip → trang Kết nối
  check(page() == App::P_LINK, "cham chip -> trang Ket noi");
  tap(180, 294);                         // Trang đầu
  check(page() == App::P_HOME && cfg().demo == 0, "Trang dau -> man hinh mo dau, tat DEMO");

  // ---- thiết bị và kết nối: đổi cấu hình, nhập WiFi bằng bàn phím, áp dụng ----
  tap(302, 250); save(out, "13_net_from_pill");
  check(page() == App::P_NET, "cham o Bluetooth -> trang Thiet bi va ket noi");
  tap(438, 99);                          // Bluetooth bật (đã bật sẵn)
  tap(433, 143);                         // WiFi: WiFi nhà
  tap(144, 56);                          // tab WiFi nhà
  save(out, "14_net_wifi_empty");
  check(page() == App::P_NET, "van o trang Thiet bi");
  tap(240, 115);                         // ô tên WiFi
  check(page() == App::P_KEYS, "cham o ten WiFi -> ban phim");
  key('h'); key('o'); key('m'); key('e');
  save(out, "15_keys_ssid");
  tap(435, 17);                          // Xong
  check(page() == App::P_NET, "Xong -> tro lai");
  tap(240, 177);                         // ô mật khẩu
  key('a'); key('b'); key('c'); key('d'); key('1'); key('2'); key('3'); key('4');
  tap(228, 62);                          // Hiện
  save(out, "16_keys_pass");
  tap(435, 17);
  save(out, "17_net_wifi_filled");
  check(strcmp(S.app->netInfo().ssid, "") == 0, "chua ap dung: cau hinh that chua doi");
  tap(309, 293);                         // Áp dụng (WiFi: áp dụng ngay, không khởi động lại)
  save(out, "18_applying");
  check(page() == App::P_NET && S.net.wifiState == ui::NWS_CONNECTING && strcmp(S.net.ssid, "home") == 0, "ap dung WiFi nha -> khong khoi dong lai, dang vao mang");
  run(3200);
  check(page() == App::P_NET && S.net.wifi == ui::NWM_STA, "van o trang Thiet bi (khong man chao)");
  check(S.net.wifiState == ui::NWS_OK && strcmp(S.net.ip, "192.168.1.57") == 0, "WiFi vao mang co dia chi IP");
  save(out, "18b_applied");
  tap(45, 17);
  check(page() == App::P_HOME, "Quay lai -> man hinh mo dau");
  save(out, "19_home_after");

  // ---- ghép nối bằng QR, đường truyền thay đổi ----
  tap(371, 294); save(out, "20_pair_two_qr");
  check(page() == App::P_NET, "nut Ghep noi -> trang Thiet bi");
  tap(330, 56); save(out, "21_net_info");
  // điều khoản sử dụng: mở từ tab Thông tin, 3 trang, Quay lại về đúng tab
  tap(120, 285); save(out, "21a_terms1");
  check(page() == App::P_TERMS, "nut Dieu khoan -> trang Dieu khoan");
  tap(453, 295); save(out, "21b_terms2");
  tap(453, 295); save(out, "21c_terms3");
  tap(453, 295);
  tap(413, 295); tap(413, 295);
  check(page() == App::P_TERMS, "chuyen trang dieu khoan khong thoat trang");
  tap(45, 17);
  check(page() == App::P_NET, "Quay lai tu Dieu khoan -> tab Thong tin");
  tap(45, 17);
  // WiFi tự phát có hai mã QR (WiFi + trang)
  tap(371, 250); tap(370, 143); tap(309, 293); run(1000);
  check(page() == App::P_NET && S.net.wifi == ui::NWM_AP && S.net.wifiQr[0], "WiFi tu phat -> ap dung ngay, co ma QR vao WiFi");
  tap(237, 56); save(out, "22_pair_ap");
  tap(45, 17);
  // Bluetooth cũng áp dụng ngay (ngừng quảng bá + ngắt máy đang nối), không khởi động lại
  tap(302, 250); tap(380, 99); tap(309, 293); run(1200);
  check(page() == App::P_NET && !S.net.ble, "tat Bluetooth -> ap dung ngay, khong khoi dong lai");
  save(out, "22b_ble_off");
  tap(438, 99); tap(309, 293); run(600);
  check(page() == App::P_NET && S.net.ble, "bat lai Bluetooth ngay");
  tap(45, 17);
  // đổi mã ghép nối cần bấm hai lần
  tap(371, 294);
  char key0[10]; snprintf(key0, sizeof key0, "%s", S.net.key);
  tap(403, 295); save(out, "23_pair_confirm");
  check(strcmp(S.net.key, key0) == 0, "bam lan 1 chi hoi xac nhan");
  tap(403, 295); run(300);
  check(page() == App::P_NET && strcmp(S.net.key, key0) != 0, "bam lan 2 -> doi ma ghep noi ngay, khong khoi dong lai");
  tap(45, 17);

  // ---- trang Lưu trữ ----
  tap(371, 294);                         // về trang Thiết bị (tab Ghép nối)
  tap(423, 56); save(out, "24_store_home");
  check(S.stv.present && S.stv.nVeh == 3 && S.stv.vehMore && S.stv.veh == 4, "tab Luu tru: hien 3 xe dau, con trang sau");
  tap(453, 195); save(out, "25_store_page2");
  check(S.stv.vehSkip == 3 && S.stv.nVeh == 2 && S.stv.vrow[1].id[0] == '-', "trang 2: xe cuoi va nhom 'chua ra xe'");
  tap(413, 195);
  check(S.stv.vehSkip == 0, "trang truoc");
  tap(240, 228);                         // mở xe đầu tiên
  check(strcmp(S.stv.vid, "v0001") == 0 && S.stv.nSes == 4 && S.stv.sesMore, "mo xe: 4 phien moi nhat, con trang sau");
  save(out, "26_store_sessions");
  check(S.stv.srow[0].seq > S.stv.srow[1].seq, "phien moi nhat truoc");
  uint32_t q0 = S.stv.srow[0].seq;
  tap(349, 134);                         // Ghim phiên đầu
  check(g_veh[0].ses.back().seq == q0 && g_veh[0].ses.back().pin && S.stv.srow[0].pinned, "ghim phien");
  tap(428, 186);                         // Xóa phiên thứ hai
  save(out, "27_store_confirm");
  check(g_veh[0].ses.size() == 7, "bam Xoa chi hoi xac nhan");
  tap(335, 196);
  check(g_veh[0].ses.size() == 6, "xac nhan -> xoa phien");
  tap(54, 91);                           // Danh sách
  check(S.stv.vid[0] == 0 && S.stv.nVeh == 3, "ve danh sach xe");
  g_stRec = true; run(3100);             // đang ghi phiên: nút xóa bị khóa
  save(out, "28_store_recording");
  size_t before = g_veh.size();
  tap(418, 96); run(200);
  check(g_veh.size() == before, "dang ghi: khong xoa duoc");
  g_stRec = false; run(3100);
  tap(418, 96); tap(335, 196); save(out, "29_store_fmt2");   // xóa sạch hỏi hai lần
  check(!g_veh.empty(), "xoa sach: moi qua lan 1 chua xoa");
  tap(335, 196); run(200); save(out, "30_store_empty");
  check(g_veh.empty() && g_unm.empty() && S.stv.nVeh == 0 && S.stv.veh == 0, "xoa sach lan 2 -> het du lieu");
  g_stOnSd = false; stSeed(); run(3100); save(out, "31_store_flash");
  check(!S.stv.onSd && S.stv.totalMb == 320, "khong the SD: hien bo nho trong chip");

  // ---- đặt về cài đặt gốc: hỏi xác nhận; Hủy không đổi gì; Đặt lại xóa cấu hình + WiFi, điều khoản hiện lại ----
  tap(330, 56);
  tap(350, 285); save(out, "32a_reset_ask");
  tap(76, 217);
  check(cfg().termsVer == 1 && cfg().consent == 2, "Huy -> khong dat lai");
  tap(350, 285);
  tap(360, 217); save(out, "32b_reset_rebooting");
  run(3500); save(out, "32c_after_reset");
  check(page() == App::P_SPLASH && cfg().termsVer == 0 && cfg().consent == 0 && S.net.ssid[0] == 0, "Dat lai -> xoa dong y + WiFi, khoi dong lai o man chao");
  tap(240, 160);
  check(page() == App::P_HOME, "cham de bo qua man chao");
  run(1000); save(out, "32d_sheet_again");
  check(sheetShown(), "sau khi dat lai: dieu khoan hien lai");

  // ---- giao diện sáng: Cài đặt → Giao diện → Sáng; mọi màn hình đổi màu, đổi lại về tối được ----
  tap(337, 195); tap(453, 295); tap(453, 295); tap(140, 295);   // đồng ý điều khoản cho hộp nổi không che
  check(page() == App::P_HOME && cfg().termsVer == 1, "dong y dieu khoan lai");
  tap(455, 17);
  check(page() == App::P_SET, "banh rang -> Cai dat");
  save(out, "40_settings_dark");
  check(cfg().light == 0, "mac dinh giao dien toi");
  check(S.app->settingsCat() == -1, "Cai dat mo ra luoi");
  tap(122, 81); check(S.app->settingsCat() == 0, "o Man hinh -> trang Man hinh"); save(out, "40b_cat_screen");
  tap(432, 119);
  check(cfg().light == 1 && ui::col::isLight && near(px(5, 150), ui::col::BG), "chon Sang -> doi mau toan man hinh");
  save(out, "41_settings_light");
  tap(45, 17); check(S.app->settingsCat() == -1, "Quay lai tu trang nhom -> luoi"); tap(45, 17); run(100); save(out, "42_home_light");
  tap(302, 250); run(100); save(out, "43_net_light");
  tap(45, 17);
  S.app->afterReboot(); run(500); save(out, "44_splash_light_a"); run(800); save(out, "44_splash_light_b"); run(1200);
  skipSplash();
  tap(455, 17); tap(122, 81); tap(364, 119);
  check(cfg().light == 0 && !ui::col::isLight, "chon Toi -> ve lai giao dien toi");
  save(out, "45_settings_back_dark");

  // ---- trang Màn hình: xoay 180° và vùng bấm rộng hơn nút (chạm hụt sát mép vẫn trúng nút gần nhất) ----
  tap(432, 192);   // y=192 nằm trong khe giữa hai hàng: vẫn chọn nút xoay gần nhất
  check(cfg().rot == 1 && S.app->takeRotChanged(), "chon Lat 180 -> cfg.rot=1 va bao doi chieu");
  tap(364, 211);
  check(cfg().rot == 0 && S.app->takeRotChanged(), "chon Thuong -> cfg.rot=0");

  // ---- màn hình dọc: Cài đặt → Màn hình → Hướng → Dọc; các nhóm Cài đặt có bản dọc ----
  tap(432, 165);
  check(cfg().port == 1 && S.app->isPortrait() && S.app->curW() == 320 && S.app->curH() == 480, "chon Doc -> man hinh 320x480");
  run(100); save(out, "80_port_screen");
  tap(45, 17); run(100);
  check(S.app->settingsCat() == -1 && S.app->isPortrait(), "Quay lai -> luoi cai dat (doc)");
  save(out, "81_port_set_home");
  {
    static const char* pn[8] = {"", "82_p_general", "83_p_slots", "84_p_alarm", "85_p_gauge", "86_p_sensor", "", ""};
    for (int i = 1; i <= 5; i++) {
      tap(160, 52 + 53 * i + 24); run(100);
      check(S.app->settingsCat() == i && S.app->isPortrait(), "nhom cai dat mo o man hinh doc");
      save(out, pn[i]);
      tap(45, 17);
    }
  }
  tap(160, 52 + 24); run(100);
  check(S.app->settingsCat() == 0, "ve trang Man hinh (doc)");
  tap(204, 198); run(100);
  check(cfg().port == 0 && !S.app->isPortrait() && S.app->curW() == 480, "chon Ngang -> ve 480x320");

  // ---- các nhóm Cài đặt còn lại, trang chi tiết thông số: cho bộ kiểm bố cục xem ----
  {
    static const char* nm[5] = {"60_set_general", "61_set_slots", "62_set_alarm", "63_set_gauge", "64_set_sensor"};
    static const int tx[5] = {358, 122, 358, 122, 358}, ty[5] = {81, 145, 145, 209, 209};
    for (int i = 0; i < 5; i++) {
      tap(45, 17);                                           // về lưới
      tap(tx[i], ty[i]); run(100); save(out, nm[i]);
    }
    tap(45, 17); tap(358, 145); tap(444, 70); save(out, "65_set_alarm_o2");   // chuyển thông số cảnh báo
    check(S.app->settingsCat() == 3, "o Canh bao");
    tap(45, 17); check(S.app->settingsCat() == -1, "Quay lai -> luoi");
    // Hiển thị giờ: mặc định tắt (thanh trên không có giờ); bật thì nhắc WiFi nếu chưa có giờ mạng; có giờ mạng thì hiện
    tap(358, 81); check(cfg().showClock == 0, "mac dinh khong hien gio");
    tap(434, 241); check(cfg().showClock == 1, "bat Hien thi gio"); save(out, "66_clock_on_nowall");
    S.app->feedWallClock(8 * 60 + 30, 0); run(300); save(out, "67_clock_on_synced");
    tap(45, 17); tap(45, 17); run(200); save(out, "68_dash_clock");
    tap(455, 17); tap(358, 81); tap(434, 241); check(cfg().showClock == 0, "tat Hien thi gio");
    tap(45, 17);
    tap(46, 20); run(200);
    tap(135, 292); run(600); save(out, "70_dash_demo");
    tap(60, 100); run(600); save(out, "71_detail");
    tap(240, 160); run(300);
  }

  // ---- màn hình dọc: màn chào, màn hình mở đầu, số liệu, chi tiết ----
  {
    cfg().port = 1;
    S.app->afterReboot(); run(500);
    check(S.app->isPortrait(), "port=1: man chao o che do doc");
    save(out, "90_p_splash_a"); run(1500); save(out, "90_p_splash_b"); run(1200);
    check(page() == App::P_HOME && S.app->isPortrait(), "man hinh mo dau (doc)");
    save(out, "91_p_home");
    run(3500); save(out, "91b_p_nudge");
    tap(160, 271); run(900);
    check(page() == App::P_DASH && S.app->isPortrait(), "DEMO -> dong ho (doc)");
    save(out, "92_p_dash");
    tap(83, 260); run(600);
    check(page() == App::P_DETAIL && S.app->isPortrait(), "cham o so lieu -> chi tiet (doc)");
    save(out, "93_p_detail");
    tap(160, 240); run(200);

    // ---- các trang còn lại ở màn hình dọc: Kết nối ECU (5 tab), Thiết bị và kết nối (5 tab), chọn xe, bàn phím, điều khoản ----
    S.app->afterReboot(); run(3300);
    check(page() == App::P_HOME && S.app->isPortrait(), "ve man hinh mo dau (doc)");
    tap(160, 220); run(500);
    check(page() == App::P_LINK && S.app->isPortrait(), "BAT DAU -> Ket noi ECU o che do doc");
    save(out, "100_p_link_over");
    {
      static const int tabx[5] = {46, 109, 160, 212, 273};
      static const char* nm[5] = {"100_p_link_over2", "101_p_link_tables", "102_p_link_layout", "103_p_link_dtc", "104_p_link_analyze"};
      for (int i = 0; i < 5; i++) { tap(tabx[i], 56); run(20); save(out, nm[i]); }
    }
    tap(45, 17); run(200);
    S.app->afterReboot(); run(3300);
    tap(56, 415); run(300);
    check(page() == App::P_NET && S.app->isPortrait(), "chip Bluetooth -> trang Thiet bi va ket noi (doc)");
    save(out, "110_p_net_links");
    tap(261, 246); run(100);   // WiFi: WiFi nha
    {
      static const int tx[5] = {56, 160, 264, 82, 238}, ty[5] = {57, 57, 57, 91, 91};
      static const char* nm[5] = {"111_p_net_links2", "112_p_net_wifi", "113_p_net_pair", "114_p_net_info", "115_p_net_store"};
      for (int i = 0; i < 5; i++) { tap(tx[i], ty[i]); run(400); save(out, nm[i]); }
    }
    tap(238, 91); run(400);
    tap(160, 317); run(300); save(out, "115b_p_store_sessions");
    tap(274, 213); run(200); save(out, "115c_p_store_confirm");
    tap(94, 285); run(200);
    tap(82, 91); run(300);
    tap(160, 446); run(200); save(out, "116_p_net_reset");
    check(S.app->isPortrait(), "hop xac nhan dat lai (doc)");
    tap(60, 300); run(200);
    tap(160, 398); run(200); save(out, "117_p_terms");
    check(page() == App::P_TERMS && S.app->isPortrait(), "Dieu khoan (doc)");
    tap(300, 460); run(100); save(out, "118_p_terms2");
    tap(45, 17); run(100);
    tap(56, 57); run(100); tap(160, 57); run(100); tap(160, 156); run(200);
    check(page() == App::P_KEYS && S.app->isPortrait(), "o SSID -> ban phim (doc)");
    tap(20, 215); tap(50, 215); tap(80, 273); run(100); save(out, "119_p_keys");
    tap(45, 17); run(100);
    tap(45, 17); run(100);
    check(page() == App::P_HOME, "ve man hinh mo dau");
    tap(160, 318); run(200);
    check(page() == App::P_VEH && S.app->isPortrait(), "Xe -> chon xe (doc)");
    tap(100, 190); tap(238, 280); run(100); save(out, "120_p_vehicle");
    tap(45, 17); run(100);
    // máy mới, chọn sẵn màn hình dọc: hộp nhắc điều khoản, điều khoản lần đầu, thanh nhắc WiFi, cam kết dữ liệu
    sim_init(g_now);
    cfg().port = 1;
    S.app->afterReboot(); run(3300); run(1200);
    check(S.app->isPortrait() && page() == App::P_HOME && cfg().termsVer == 0, "may moi o che do doc: man hinh mo dau");
    save(out, "121_p_sheet");
    tap(207, 291); run(200);
    check(page() == App::P_TERMS && S.app->isPortrait(), "Doc dieu khoan lan dau (doc)");
    save(out, "122_p_terms_first");
    tap(295, 461); run(100); tap(295, 461); run(100); save(out, "122b_p_terms_first3");
    tap(160, 428); run(200);
    check(page() == App::P_HOME && cfg().termsVer == 1 && S.app->isPortrait(), "dong y dieu khoan -> man hinh mo dau (doc)");
    run(3600); save(out, "123_p_nudge");
    tap(182, 166); run(200); save(out, "124_p_consent");
    check(page() == App::P_CONSENT && S.app->isPortrait(), "Ket noi tu thanh nhac -> dong gop du lieu (doc)");
    tap(160, 136); run(100); save(out, "125_p_consent_detail");
    cfg().port = 0;
  }

  printf("%s (%d loi)\n", fails ? "SIM CHECK FAIL" : "SIM CHECK OK", fails);
  return fails ? 1 : 0;
}
