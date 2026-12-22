// Ảnh trang Cài đặt → Cập nhật ở mọi trạng thái:  UI_SIM_MAIN=sim_update.cpp bash tools/ui_preview/sim_windows.sh <thư mục>
#define UI_AUDIT
#include <string>
#include <vector>
namespace ui { void uiAuditHook(int, int, int, int, int) {} }
#include "ui_sim.cpp"
using App = ui::App;
static uint32_t g_now = 1000;
static void run(uint32_t ms) { for (uint32_t t = 0; t < ms; t += 20) { g_now += 20; sim_loop(g_now); } }
static void tap(int x, int y) { sim_touch(1, x, y); run(80); sim_touch(0, x, y); run(80); }
static void tapAct(int a, int arg = 0) { int x, y; if (!S.app->hitPos(a, arg, x, y)) { printf("no hit %d/%d\n", a, arg); return; } tap(x, y); }
static void save(const std::string& out, const char* name) {
  run(300);
  std::string p = out + "/" + name + ".ppm";
  FILE* f = fopen(p.c_str(), "wb");
  fprintf(f, "P6\n%d %d\n255\n", S.app->curW(), S.app->curH());
  const uint8_t* q = sim_rgba();
  for (int i = 0; i < S.app->curW() * S.app->curH(); i++) fwrite(q + i * 4, 1, 3, f);
  fclose(f);
}
static void st(uint8_t state, uint8_t src, uint8_t err, uint8_t pct, const char* next) {
  S.upd.present = true; S.upd.state = state; S.upd.src = src; S.upd.err = err; S.upd.pct = pct;
  strcpy(S.upd.cur, "1.1.0"); strcpy(S.upd.next, next);
}
int main(int argc, char** argv) {
  std::string out = argc > 1 ? argv[1] : ".";
  sim_init(g_now);
  S.app->cfg.termsVer = ui::App::TERMS_VER; S.app->cfg.consent = 1; S.app->cfg.light = 0;
  S.app->sanitize();
  run(4000);
  tapAct(App::A_SETTINGS); run(300);
  tapAct(App::A_CAT, App::C_UPD); run(300);
  st(0, 0, 0, 0, ""); save(out, "u1_idle");
  st(1, 1, 0, 0, ""); save(out, "u2_checking");
  st(2, 1, 0, 0, "1.1.0"); save(out, "u3_uptodate");
  st(3, 1, 0, 0, "1.2.0"); save(out, "u4_available");
  st(4, 2, 0, 42, "1.2.0"); save(out, "u5_installing");
  st(5, 2, 0, 100, "1.2.0"); save(out, "u6_done");
  st(6, 2, 6, 0, ""); save(out, "u7_err_sig");
  st(6, 1, 1, 0, ""); save(out, "u8_err_nowifi");
  return 0;
}
