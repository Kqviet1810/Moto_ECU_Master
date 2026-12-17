// sim_shot.cpp - kiểm tra bản mô phỏng (ui_sim.cpp) trên PC: chạy kịch bản cảm ứng rồi ghi ảnh PPM + kiểm các điều kiện.
//   build: tools/ui_preview/build_sim.sh native   ->   ./sim_shot <thư mục ra>
#include "ui_sim.cpp"
#include <string>

using App = ui::App;
static uint32_t g_now = 1000;
static void run(uint32_t ms) { for (uint32_t t = 0; t < ms; t += 20) { g_now += 20; sim_loop(g_now); } }
static void tap(int x, int y, uint32_t holdMs = 80) {
  sim_touch(1, x, y); run(holdMs);
  sim_touch(0, x, y); run(80);
}
static void save(const std::string& out, const char* name) {
  run(100);
  std::string p = out + "/" + name + ".ppm";
  FILE* f = fopen(p.c_str(), "wb");
  fprintf(f, "P6\n%d %d\n255\n", ui::SCR_W, ui::SCR_H);
  const uint8_t* q = sim_rgba();
  for (int i = 0; i < ui::SCR_W * ui::SCR_H; i++) fwrite(q + i * 4, 1, 3, f);
  fclose(f);
}
static int fails = 0;
static void check(bool ok, const char* what) { if (!ok) { fails++; printf("FAIL: %s\n", what); } else printf("ok: %s\n", what); }
static ui::Config& cfg() { return S.app->cfg; }
static int page() { return sim_page(); }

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
  save(out, "01_home");
  check(page() == App::P_HOME, "khoi dong o man hinh mo dau");
  check(cfg().demo == 0 && sim_ecu_state() == E_IDLE, "khong tu do ECU, DEMO tat khi khoi dong");
  // đối chiếu bộ đệm: điểm ảnh RGBA phải khớp readPixelRGB của chính LovyanGFX
  int bad = 0;
  for (int y = 0; y < ui::SCR_H; y += 7)
    for (int x = 0; x < ui::SCR_W; x += 5) {
      auto c = S.spr.readPixelRGB(x, y);
      const uint8_t* o = sim_rgba() + (y * ui::SCR_W + x) * 4;
      int dr = abs((int)c.R8() - o[0]), dg = abs((int)c.G8() - o[1]), db = abs((int)c.B8() - o[2]);
      if (dr > 8 || dg > 4 || db > 8) bad++;
    }
  check(bad == 0, "RGBA khop readPixelRGB cua LovyanGFX");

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

  // ---- cài đặt: sáu tab, tab Kết nối sang trang Thiết bị ----
  tap(455, 17); save(out, "11_settings");
  check(page() == App::P_SET, "banh rang -> cai dat");
  tap(435, 56); save(out, "12_net_links");
  check(page() == App::P_NET, "tab Ket noi -> trang Thiet bi va ket noi");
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
  tap(309, 293);                         // Áp dụng và khởi động lại
  save(out, "18_rebooting");
  run(3200);
  check(page() == App::P_HOME && strcmp(S.net.ssid, "home") == 0 && S.net.wifi == ui::NWM_STA, "ap dung -> khoi dong lai -> WiFi nha 'home'");
  check(S.net.wifiState == ui::NWS_OK && strcmp(S.net.ip, "192.168.1.57") == 0, "WiFi vao mang co dia chi IP");
  save(out, "19_home_after");

  // ---- ghép nối bằng QR, đường truyền thay đổi ----
  tap(371, 294); save(out, "20_pair_two_qr");
  check(page() == App::P_NET, "nut Ghep noi -> trang Thiet bi");
  tap(330, 56); save(out, "21_net_info");
  tap(45, 17);
  // WiFi tự phát có hai mã QR (WiFi + trang)
  tap(371, 250); tap(370, 143); tap(309, 293); run(3200);
  check(S.net.wifi == ui::NWM_AP && S.net.wifiQr[0], "WiFi tu phat -> co ma QR vao WiFi");
  tap(371, 294); save(out, "22_pair_ap");
  tap(45, 17);
  // đổi mã ghép nối cần bấm hai lần
  tap(371, 294);
  char key0[10]; snprintf(key0, sizeof key0, "%s", S.net.key);
  tap(403, 295); save(out, "23_pair_confirm");
  check(strcmp(S.net.key, key0) == 0, "bam lan 1 chi hoi xac nhan");
  tap(403, 295); run(3200);
  check(strcmp(S.net.key, key0) != 0, "bam lan 2 -> doi ma ghep noi");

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

  printf("%s (%d loi)\n", fails ? "SIM CHECK FAIL" : "SIM CHECK OK", fails);
  return fails ? 1 : 0;
}
