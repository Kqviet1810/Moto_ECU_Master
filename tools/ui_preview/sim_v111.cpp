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
  return 0;
}
