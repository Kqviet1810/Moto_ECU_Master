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
  uint32_t now = 0;
  void frame(float t) {
    ui::demoFill(d, t);
    app.feed(d);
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

int main(int argc, char** argv) {
  std::string out = argc > 1 ? argv[1] : ".";
  spr = new lgfx::LGFX_Sprite();
  spr->setColorDepth(16);
  spr->createSprite(ui::SCR_W, ui::SCR_H);

  Sim s;
  s.app.cfg.defaults();
  s.app.begin(spr, 0);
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
  return 0;
}
