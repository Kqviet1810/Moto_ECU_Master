// portrait_body.h - bản màn hình DỌC (320x480) của các trang chính (được #include bên trong class ui::App ở ui.h, không include nơi khác).
// Có bản dọc: màn chào, màn hình mở đầu (sau khi đã đồng ý điều khoản), số liệu, chi tiết, Cài đặt (lưới + 6 nhóm).
// Trang còn lại (kết nối ECU, thiết bị và kết nối, bàn phím, điều khoản, cam kết...) vẫn vẽ ngang: App tự báo cho .ino đổi chiều màn hình
// khi vào/ra các trang đó (pagePortrait, syncOrient).

  // ---------------------------------------------------------------- màn hình số liệu ----------
  void drawHeaderDashP() {
    using namespace draw;
    g_->fillRect(0, 0, PW, 66, col::BG);
    { const uint32_t lc[4] = {col::TEXT, col::ACCENT, col::SIL, col::MUTED}; draw::cimg(g_, brand::MARK_SMALL, 8, 7, lc, col::BG); }
    { const uint32_t lc[4] = {col::TEXT, col::ACCENT, col::SIL, col::MUTED}; draw::cimg(g_, brand::WORD_SMALL, PW / 2 - brand::WORD_SMALL.w / 2, 12, lc, col::BG); }
    Rect gr = gearRect();
    uint32_t bg = (pressSlot_ == -2) ? col::CARD_PRESS : col::CARD;
    g_->fillRoundRect(gr.x, gr.y, gr.w, gr.h, 10, bg);
    g_->drawRoundRect(gr.x, gr.y, gr.w, gr.h, 10, col::BORDER);
    iconAt(g_, assets::I_GEAR, gr.x + (gr.w - 20) / 2, gr.y + 4, col::MUTED, bg);
    g_->drawFastHLine(0, 35, PW, col::BORDER);
    // hàng thứ hai: chip trạng thái bên trái, giờ (nếu bật) bên phải
    Rect cr = chipRect();
    bool pr = (pressSlot_ == -3);
    g_->fillRoundRect(cr.x, cr.y, cr.w, cr.h, 11, pr ? col::CARD_PRESS : col::BG);
    g_->drawRoundRect(cr.x, cr.y, cr.w, cr.h, 11, col::BORDER);
    drawStatus(chipState(), cr.x + 9, cr.y + cr.h / 2);
    drawClockR(PW - 8, 46, col::TEXT);
  }

  // thẻ số liệu kiểu gọn: tên thông số + biểu tượng ở trên, số lớn + đơn vị ở dưới
  void drawCardP(int i) {
    using namespace draw;
    Metric m = (Metric)cfg.slot[i];
    Rect r = slotRect(i);
    bool ok = data_.valid[m];
    uint8_t lv = ok ? levelOf(cfg, m, data_.v[m]) : 0;
    bool pressed = (pressSlot_ == i);
    uint32_t bg = pressed ? col::CARD_PRESS : col::CARD;
    uint32_t border = lv >= 2 ? col::BAD : (lv == 1 ? col::WARN : col::BORDER);
    g_->fillRect(r.x - 1, r.y - 1, r.w + 2, r.h + 2, col::BG);
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 11, bg);
    g_->drawRoundRect(r.x, r.y, r.w, r.h, 11, border);
    if (lv == 0 && !pressed) g_->drawFastHLine(r.x + 6, r.y + 1, r.w - 12, col::CARD_TOP);
    if (ok && data_.candidate[m]) g_->fillCircle(r.x + r.w - 6, r.y + 6, 3, col::WARN);
    char t[12];
    fmt(m, data_.v[m], ok, t, sizeof t);
    uint32_t vc = valueColor(m, lv, ok);
    const assets::Mask& unit = label(unitLabel(m));
    labelAt(g_, assets::METRIC_CARD1[m], r.x + 10, r.y + 7, col::MUTED, bg);
    iconAt(g_, assets::METRIC_ICON[m], r.x + r.w - 28, r.y + 6, col::DIM, bg);
    const assets::NumFont* f = &assets::NUM_M;
    int avail = r.w - 20 - unit.w - 4;
    if (numWidth(*f, t) > avail) f = &assets::NUM_S;
    int base = r.y + r.h - 7;
    num(g_, *f, t, r.x + 10, base - f->h, vc, bg);
    mask(g_, unit, r.x + 10 + numWidth(*f, t) + 4, base - unit.h, col::MUTED, bg);
  }

  // ---------------------------------------------------------------- chi tiết ----------
  void drawDetailChart(Metric m, Rect cr, float lo, float hi) {
    using namespace draw;
    g_->fillRoundRect(cr.x, cr.y, cr.w, cr.h, 11, col::CARD);
    g_->drawRoundRect(cr.x, cr.y, cr.w, cr.h, 11, col::BORDER);
    labelAt(g_, assets::L_DET_WINDOW, cr.x + 12, cr.y + 8, col::MUTED, col::CARD);
    for (int i = 1; i < 4; i++) g_->drawFastHLine(cr.x + 8, cr.y + cr.h * i / 4, cr.w - 72, col::TRACK);
    if (isnan(lo)) {
      labelC(g_, assets::L_DET_NODATA, cr.x + cr.w / 2, cr.y + cr.h / 2 - 8, col::DIM, col::CARD);
      return;
    }
    float span = INFO[m].mx - INFO[m].mn;
    float minSpan = span / 12.0f;
    float a = lo, b = hi;
    if (b - a < minSpan) { float c = (a + b) / 2; a = c - minSpan / 2; b = c + minSpan / 2; }
    float pad = (b - a) * 0.12f;
    a -= pad; b += pad;
    const int px0 = cr.x + 12, px1 = cr.x + cr.w - 66, py0 = cr.y + 28, py1 = cr.y + cr.h - 10;
    auto Y = [&](float v) { return py1 - (int)((v - a) / (b - a) * (py1 - py0)); };
    const Alarm& al = cfg.alarm[m];
    if (m != M_RPM) {
      float th[2] = {al.warnHi, al.alarmHi};
      uint32_t tc[2] = {col::WARN, col::BAD};
      for (int k = 0; k < 2; k++)
        if (!isnan(th[k]) && th[k] > a && th[k] < b)
          for (int x = px0; x < px1; x += 8) g_->drawFastHLine(x, Y(th[k]), 4, tc[k]);
    } else if (cfg.rpmRed > a && cfg.rpmRed < b) {
      for (int x = px0; x < px1; x += 8) g_->drawFastHLine(x, Y((float)cfg.rpmRed), 4, col::BAD);
    }
    const uint32_t fillc = draw::mix888(col::ACCENT, col::CARD, 0.16f);
    int prevx = -1, prevy = 0;
    for (int pass = 0; pass < 2; pass++) {
      prevx = -1;
      for (int i = 0; i < histN_; i++) {
        int idx = (histHead_ - histN_ + i + HIST * 2) % HIST;
        float v = hist_[m][idx];
        int x = px0 + (int)((long)(px1 - px0) * (HIST - histN_ + i) / (HIST - 1));
        if (isnan(v)) { prevx = -1; continue; }
        int y = Y(v);
        if (prevx >= 0 && x > prevx) {
          if (pass == 0) {
            for (int xx = prevx; xx <= x; xx++) {
              int yy = prevy + (y - prevy) * (xx - prevx) / (x - prevx);
              g_->drawFastVLine(xx, yy, py1 - yy + 1, fillc);
            }
          } else {
            g_->drawLine(prevx, prevy, x, y, col::ACCENT);
            g_->drawLine(prevx, prevy + 1, x, y + 1, col::ACCENT);
          }
        }
        prevx = x; prevy = y;
      }
    }
    if (prevx >= 0) g_->fillCircle(prevx, prevy, 3, col::TEXT);
    char ta[12], tb[12];
    fmt(m, b, true, tb, sizeof tb);
    fmt(m, a, true, ta, sizeof ta);
    numR(g_, assets::NUM_S, tb, cr.x + cr.w - 12, cr.y + 7, col::DIM, col::CARD);
    numR(g_, assets::NUM_S, ta, cr.x + cr.w - 12, cr.y + cr.h - 24, col::DIM, col::CARD);
  }

  void drawDetailP() {
    using namespace draw;
    Metric m = (Metric)detailMetric_;
    bool ok = data_.valid[m];
    uint8_t lv = ok ? levelOf(cfg, m, data_.v[m]) : 0;
    g_->fillScreen(col::BG);
    {   // nút quay lại chỉ có mũi tên (tên thông số dài, bản dọc hẹp)
      Rect r = {6, 2, 48, 31};
      g_->fillRoundRect(r.x, r.y, r.w, r.h, 10, col::CARD);
      g_->drawRoundRect(r.x, r.y, r.w, r.h, 10, col::BORDER);
      iconAt(g_, assets::I_BACK, r.x + (r.w - 20) / 2, r.y + (r.h - 20) / 2, col::TEXT, col::CARD);
    }
    labelC(g_, assets::METRIC_TITLE[m], 190, 9, col::TEXT, col::BG);
    g_->drawFastHLine(0, 35, PW, col::BORDER);
    char t[12];
    fmt(m, data_.v[m], ok, t, sizeof t);
    iconAt(g_, assets::METRIC_ICON[m], 16, 66, col::MUTED, col::BG);
    int tw = numWidth(assets::NUM_L, t);
    num(g_, assets::NUM_L, t, 50, 52, valueColor(m, lv, ok), col::BG);
    const assets::Mask& unit = label(unitLabel(m));
    mask(g_, unit, 50 + tw + 6, 52 + assets::NUM_L.h - unit.h, col::MUTED, col::BG);
    if (ok && data_.candidate[m]) {
      g_->fillCircle(22, 119, 3, col::WARN);
      labelAt(g_, assets::L_CAND_TAG, 32, 113, col::WARN, col::BG);
    }
    float lo = NAN, hi = NAN;
    for (int i = 0; i < histN_; i++) {
      float v = hist_[m][i];
      if (isnan(v)) continue;
      if (isnan(lo) || v < lo) lo = v;
      if (isnan(hi) || v > hi) hi = v;
    }
    char s[12];
    labelAt(g_, assets::L_DET_MAX, 20, 138, col::MUTED, col::BG);
    fmt(m, hi, !isnan(hi), s, sizeof s);
    num(g_, assets::NUM_S, s, 20, 155, col::TEXT, col::BG);
    labelAt(g_, assets::L_DET_MIN, 170, 138, col::MUTED, col::BG);
    fmt(m, lo, !isnan(lo), s, sizeof s);
    num(g_, assets::NUM_S, s, 170, 155, col::TEXT, col::BG);
    drawDetailChart(m, {10, 184, 300, 250}, lo, hi);
    labelC(g_, assets::L_DET_HINT, PW / 2, 448, col::DIM, col::BG);
    nh_ = 0;
    addHit({0, 0, PW, PH}, A_BACK);
  }

  // ---------------------------------------------------------------- Cài đặt (dọc) ----------







  // ---------------------------------------------------------------- màn hình mở đầu (dọc) ----------
  void drawNudgeP() {
    using namespace draw;
    Rect c = {8, 66, 304, 126};
    g_->fillRoundRect(c.x, c.y, c.w, c.h, 13, col::CARD_TOP);
    g_->drawRoundRect(c.x, c.y, c.w, c.h, 13, col::ACCENT);
    addHit(c, A_NONE);
    iconAt(g_, assets::I_WIFI, 16, 76, col::ACCENT, col::CARD_TOP);
    labelAt(g_, assets::L_NG_TEXT_P, 46, 76, col::TEXT, col::CARD_TOP);
    pillBtn({140, 150, 84, 32}, assets::L_NG_CONNECT, col::ACCENT, col::ACCENT, col::ON_ACCENT, A_NUDGE_GO);
    pillBtn({232, 150, 72, 32}, assets::L_NG_LATER, col::CARD_TOP, col::BORDER, col::TEXT, A_NUDGE_LATER);
  }

  // ---------------------------------------------------------------- màn chào (dọc) ----------
  void drawSplashP() {
    using namespace draw;
    nh_ = 0;
    g_->fillScreen((uint32_t)0x000000);
    const uint32_t lc[4] = {0xF5F8FA, 0x00C9FD, 0x414B57, 0xC6D0DB};
    cimg(g_, brand::MARK_HERO, PW / 2 - brand::MARK_HERO.w / 2, 170, lc, 0x000000);
    cimg(g_, brand::WORD_SMALL, PW / 2 - brand::WORD_SMALL.w / 2, 244, lc, 0x000000);
    splashBar(splashProgress(nowMs_ - splashAt_));
    splashDone_ = false;
  }
