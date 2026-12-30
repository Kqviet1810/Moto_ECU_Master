// sim_stream.cpp - chạy ui_sim.cpp theo thời gian thật và nói chuyện qua stdin/stdout (nhị phân) với máy chủ demo
// (tools/ui_preview/serve.mjs). Chỉ dùng trên PC.
//
// stdin  (trang → mô phỏng):  'D' u16 x u16 y   chạm/kéo         'U'   nhả
//                             'O' u8 metric u8 bật f32 giá trị   ép giá trị cảm biến (thử cảnh báo)
//                             'F' u8 chế độ       0 = dò thành công, 1 = ECU không trả lời
//                             'R'                 vẽ lại toàn màn hình      'Q' thoát
//                             'B' u8 giữ          nút chức năng (0 = bấm nhanh, 1 = giữ)
// stdout (mô phỏng → trang):  'F' u16 n, n × { u16 x, y, w, h, w*h*3 byte RGB }   khung hình: chỉ những vùng đã đổi
//                             'S' u8 page, demo, ecu, backlight, request, fahrenheit, dọc   trạng thái (khi có đổi)
// Số nguyên nhiều byte: little-endian.
#include "ui_sim.cpp"
#ifdef _WIN32
// Windows (g++ của scoop, không có poll.h / WSL): stdin là ống do serve.mjs mở → PeekNamedPipe; stdout phải ở chế độ nhị phân.
#include <fcntl.h>
#include <io.h>
#include <windows.h>
static uint32_t nowMs() { return (uint32_t)GetTickCount64(); }
static void sleepMs(int ms) { Sleep((DWORD)ms); }
static void binaryStdio() { _setmode(_fileno(stdout), _O_BINARY); _setmode(_fileno(stdin), _O_BINARY); }
// >0: số byte đọc được; 0: chưa có gì; <0: trang đã đóng
static long pollRead(uint8_t* buf, size_t cap) {
  HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
  DWORD avail = 0;
  if (!PeekNamedPipe(h, nullptr, 0, nullptr, &avail, nullptr)) return -1;
  if (!avail) return 0;
  DWORD got = 0;
  if (!ReadFile(h, buf, avail < cap ? avail : (DWORD)cap, &got, nullptr) || !got) return -1;
  return (long)got;
}
#else
#include <poll.h>
#include <time.h>
#include <unistd.h>
static uint32_t nowMs() {
  timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint32_t)(ts.tv_sec * 1000UL + ts.tv_nsec / 1000000UL);
}
static void sleepMs(int ms) { usleep((useconds_t)ms * 1000); }
static void binaryStdio() {}
static long pollRead(uint8_t* buf, size_t cap) {
  pollfd pf = {0, POLLIN, 0};
  if (poll(&pf, 1, 0) <= 0 || !(pf.revents & POLLIN)) return 0;
  ssize_t r = read(0, buf, cap);
  return r <= 0 ? -1 : (long)r;
}
#endif

static void put16(uint8_t*& p, int v) { *p++ = v & 255; *p++ = (v >> 8) & 255; }

int main() {
  binaryStdio();
  uint32_t t0 = nowMs();
  sim_init(0);
  uint8_t in[256];
  size_t nin = 0;
  uint8_t last[7] = {255, 255, 255, 255, 255, 255, 255};
  static uint8_t out[8 * (ui::SCR_W * ui::SCR_H * 3 + 8) + 8];   // tối đa 8 vùng, mỗi vùng tới cả màn hình
  for (;;) {
    // --- lệnh từ trang ---
    for (;;) {
      long r = pollRead(in + nin, sizeof in - nin);
      if (r < 0) return 0;   // trang đóng
      if (r == 0) break;
      nin += (size_t)r;
      size_t i = 0;
      for (;;) {
        if (i >= nin) break;
        uint8_t c = in[i];
        size_t need = c == 'D' ? 5 : c == 'O' ? 7 : (c == 'F' || c == 'B') ? 2 : 1;
        if (nin - i < need) break;
        const uint8_t* q = in + i + 1;
        if (c == 'D') sim_touch(1, q[0] | (q[1] << 8), q[2] | (q[3] << 8));
        else if (c == 'U') sim_touch(0, 0, 0);
        else if (c == 'O') { float f; memcpy(&f, q + 2, 4); sim_set_override(q[0], q[1], f); }
        else if (c == 'F') sim_set_fail_mode(q[0]);
        else if (c == 'R') sim_force_redraw();
        else if (c == 'B') sim_button(q[0]);
        else if (c == 'Q') return 0;
        i += need;
      }
      memmove(in, in + i, nin - i);
      nin -= i;
    }
    // --- một vòng loop() ---
    int n = sim_loop(nowMs() - t0);
    uint8_t st[7] = {(uint8_t)sim_page(), (uint8_t)sim_demo(), (uint8_t)sim_ecu_state(), (uint8_t)sim_backlight(), 0, (uint8_t)sim_fahrenheit(), (uint8_t)(sim_height() > sim_width())};
    int rq = sim_last_request();
    st[4] = (uint8_t)rq;
    if (st[0] != last[0] || st[1] != last[1] || st[2] != last[2] || st[3] != last[3] || st[5] != last[5] || st[6] != last[6] || rq) {
      uint8_t msg[8] = {'S', st[0], st[1], st[2], st[3], st[4], st[5], st[6]};
      fwrite(msg, 1, 8, stdout);
      fflush(stdout);
      memcpy(last, st, 7);
    }
    if (n > 0) {
      uint8_t* p = out;
      *p++ = 'F';
      put16(p, n);
      for (int i = 0; i < n; i++) {
        int xywh[4];
        if (!sim_dirty(i, xywh)) { xywh[0] = xywh[1] = xywh[2] = xywh[3] = 0; }
        int x0 = xywh[0] < 0 ? 0 : xywh[0], y0 = xywh[1] < 0 ? 0 : xywh[1];
        int x1 = xywh[0] + xywh[2] > sim_width() ? sim_width() : xywh[0] + xywh[2];
        int y1 = xywh[1] + xywh[3] > sim_height() ? sim_height() : xywh[1] + xywh[3];
        if (x1 < x0) x1 = x0;
        if (y1 < y0) y1 = y0;
        put16(p, x0); put16(p, y0); put16(p, x1 - x0); put16(p, y1 - y0);
        const uint8_t* px = sim_rgba();
        for (int y = y0; y < y1; y++)
          for (int x = x0; x < x1; x++) {
            const uint8_t* o = px + (y * sim_width() + x) * 4;
            *p++ = o[0]; *p++ = o[1]; *p++ = o[2];
          }
      }
      fwrite(out, 1, (size_t)(p - out), stdout);
      fflush(stdout);
    }
    sleepMs(4);
  }
}
