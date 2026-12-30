// sim_v111.cpp - ảnh chụp mô phỏng cho V1.1.1 (màn chào theo thời gian, màn hình chính 2 ô, Cài đặt/Thông tin/Điều khoản, chế độ thử).
//   SIM_PORT=1 chụp bản dọc 320x480; mặc định ngang 480x320.   Chạy: UI_SIM_MAIN=sim_v111.cpp bash tools/ui_preview/sim_windows.sh <thư mục>
#define UI_AUDIT
#include <string>
namespace ui { void uiAuditHook(int, int, int, int, int) {} }
#include "ui_sim.cpp"
using App = ui::App;
static uint32_t g_now = 1000;
static void run(uint32_t ms) { for (uint32_t t = 0; t < ms; t += 8) { g_now += 8; sim_loop(g_now); } }
static void tapAct(int a, int arg = 0) { int x, y; if (!S.app->hitPos(a, arg, x, y)) { printf("KHONG CO NUT %d/%d\n", a, arg); return; } sim_touch(1, x, y); run(80); sim_touch(0, x, y); run(120); }
static void save(const std::string& out, const char* name) {
  run(40);
  std::string p = out + "/" + name + ".ppm";
  FILE* f = fopen(p.c_str(), "wb");
  fprintf(f, "P6\n%d %d\n255\n", S.app->curW(), S.app->curH());
  const uint8_t* q = sim_rgba();
  for (int i = 0; i < S.app->curW() * S.app->curH(); i++) fwrite(q + i * 4, 1, 3, f);
  fclose(f);
}
#include <vector>
// vẽ một phần (ô nhấn, thanh độ sáng) phải GIỐNG HỆT vẽ lại cả trang
static int g_bad = 0;
static void sameAsFull(const char* tag) {
  const int n = S.app->curW() * S.app->curH() * 4;
  std::vector<uint8_t> a(sim_rgba(), sim_rgba() + n);
  S.app->forceFull(); run(80);
  int diff = 0;
  for (int i = 0; i < n; i++) diff += (a[i] != sim_rgba()[i]);
  printf("%s: %s (%d byte khac)\n", tag, diff ? "KHAC" : "khop voi ve lai ca trang", diff);
  if (diff) g_bad++;
}
static void drag(int x, int y0, int y1, int steps) {
  sim_touch(1, x, y0); run(40);
  for (int i = 1; i <= steps; i++) { sim_touch(1, x, y0 + (y1 - y0) * i / steps); run(24); }
  sim_touch(0, x, y1); run(120);
}
int main(int argc, char** argv) {
  std::string out = argc > 1 ? argv[1] : ".";
  const bool port = getenv("SIM_PORT") && getenv("SIM_PORT")[0] == '1';
  (void)port;
  sim_init(g_now);
  S.app->cfg.termsVer = ui::App::TERMS_VER; S.app->cfg.consent = 1; S.app->sanitize();   // như board: điều khoản đã được chấp nhận ngầm từ V1.1
  // SIM_PORT=1 → bản dọc ngay từ lúc khởi động (như board nạp cấu hình đã lưu)
  run(60);
  const uint32_t marks[] = {200, 450, 800, 1200, 1800, 2400};
  uint32_t at = 60;
  for (int i = 0; i < 6; i++) { run(marks[i] - at); at = marks[i]; char n[16]; snprintf(n, sizeof n, "a%d_splash", i); save(out, n); at += 40; }
  run(3000); save(out, "b_home");
  tapAct(App::A_M_READ); run(300); save(out, "c_read");
  tapAct(App::A_BACK); run(300);
  tapAct(App::A_SETTINGS); run(300); save(out, "d_set_screen");
  tapAct(App::A_CAT, App::C_INFO); run(300); save(out, "e_set_info");
  tapAct(App::A_TERMS_OPEN); run(300); save(out, "f_terms");
  tapAct(App::A_BACK); run(300); save(out, "g_back_to_info");
  tapAct(App::A_DEMOGO); run(1500); save(out, "h_demo");
  // vuốt từ mép dưới lên: màn số liệu → màn hình chính
  { const int H = S.app->curH(); drag(S.app->curW() / 2, H - 6, H - 80, 6); run(300); printf("sau vuot: trang=%d (4 = man hinh chinh? P_HOME=%d)\n", (int)S.app->page(), (int)App::P_HOME); save(out, "i_after_swipe"); }
  // vuốt ngắn (chưa đủ quãng) không được thoát
  tapAct(App::A_M_READ); run(300);
  { const int H = S.app->curH(); drag(S.app->curW() / 2, H - 6, H - 20, 3); run(200); printf("vuot ngan: trang=%d (P_READ=%d)\n", (int)S.app->page(), (int)App::P_READ); }
  { const int H = S.app->curH(); drag(S.app->curW() / 2, H - 6, H - 90, 6); run(300); printf("vuot tu trang Doc ECU: trang=%d\n", (int)S.app->page()); }
  // vuốt bắt đầu cách mép ~40 điểm (tấm điện trở sát mép hay mất mẫu đầu) và hơi chéo vẫn phải thoát
  tapAct(App::A_M_READ); run(300);
  { const int H = S.app->curH(); drag(S.app->curW() / 2 + 20, H - 42, H - 80, 4); run(300); printf("vuot bat dau cach mep 42: trang=%d (P_HOME=%d)\n", (int)S.app->page(), (int)App::P_HOME); }
  tapAct(App::A_M_READ); run(300); save(out, "i2_cue_read");
  // nhấn một ô ở màn hình chính: chỉ vẽ lại bốn ô
  { int x, y; if (S.app->hitPos(App::A_M_DTC, 0, x, y)) { sim_touch(1, x, y); run(120); save(out, "j_tile_pressed"); sameAsFull("nhan o Chan doan"); sim_touch(0, x, y); run(60); } }
  run(400);
  { const int H = S.app->curH(); drag(S.app->curW() / 2, H - 6, H - 80, 6); run(300); }   // về màn hình chính
  // kéo thanh độ sáng: chỉ vẽ lại thẻ độ sáng
  tapAct(App::A_SETTINGS); run(300);
  { int x, y; if (S.app->hitPos(App::A_BRIGHT, 0, x, y)) { sim_touch(1, x - 40, y); run(60); sim_touch(1, x + 20, y); run(60); sim_touch(1, x - 90, y); run(120); sameAsFull("keo thanh do sang"); sim_touch(0, x, y); run(60); } }
  save(out, "k_slider");
  printf("TONG: %d loi\n", g_bad);
  return 0;
}
