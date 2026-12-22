#define UI_AUDIT
#include <string>
#include <vector>
namespace ui { void uiAuditHook(int, int, int, int, int) {} }
#include "ui_sim.cpp"   // chạy từ tools/ui_preview
using App = ui::App;
static uint32_t g_now = 1000;
static void run(uint32_t ms) { for (uint32_t t = 0; t < ms; t += 20) { g_now += 20; sim_loop(g_now); } }
static void tap(int x, int y) { sim_touch(1, x, y); run(80); sim_touch(0, x, y); run(80); }
static void tapAct(int a, int arg = 0) { int x, y; if (!S.app->hitPos(a, arg, x, y)) { printf("no hit %d/%d\n", a, arg); return; } tap(x, y); }
static void save(const std::string& out, const char* name) {
  run(100);
  std::string p = out + "/" + name + ".ppm";
  FILE* f = fopen(p.c_str(), "wb");
  fprintf(f, "P6\n%d %d\n255\n", S.app->curW(), S.app->curH());
  const uint8_t* q = sim_rgba();
  for (int i = 0; i < S.app->curW() * S.app->curH(); i++) fwrite(q + i * 4, 1, 3, f);
  fclose(f);
}
int main(int argc, char** argv) {
  std::string out = argc > 1 ? argv[1] : ".";
  sim_init(g_now);
  S.app->cfg.termsVer = ui::App::TERMS_VER; S.app->cfg.consent = 1; S.app->cfg.light = 0;
  S.app->sanitize();
  run(500); save(out, "a_splash");
  run(3500); save(out, "b_home");
  tap(56, 232); run(300); save(out, "c_read");
  tapAct(App::A_START); run(15000); save(out, "d_after_start");
  run(3000); save(out, "e_dash");
  tapAct(App::A_LINK); run(300); save(out, "f_link_over");
  tapAct(App::A_LTAB, 1); run(300);
  // bảng phụ giả cho O2/STFT
  S.link.nAux = 1; S.link.auxId[0] = 0x20; S.link.auxLen[0] = 3; S.link.auxData[0][0] = 40; S.link.auxData[0][1] = 130;
  run(600); S.app->forceFull(); run(200); save(out, "g_link_detail");
  tapAct(App::A_BACK); run(300); tapAct(App::A_BACK); run(300);
  tapAct(App::A_SETTINGS); run(300); save(out, "i_settings");
  tapAct(App::A_CAT, App::C_SLOTS); run(300); save(out, "j_slots");
  tapAct(App::A_CAT, App::C_GAUGE); run(300); save(out, "k_gauge");
  tapAct(App::A_CAT, App::C_NET); run(300); save(out, "l_net");
  tapAct(App::A_NTAB, App::NT_WIFI); run(300); save(out, "m_wifi");
  return 0;
}
