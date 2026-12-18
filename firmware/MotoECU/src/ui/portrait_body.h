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
    for (int i = 1; i < 4; i++) g_->drawFastHLine(cr.x + 8, cr.y + cr.h * i / 4, cr.w - 16, col::TRACK);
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
    const int px0 = cr.x + 12, px1 = cr.x + cr.w - 12, py0 = cr.y + 28, py1 = cr.y + cr.h - 10;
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
  void drawSettingsP() {
    if (cat_ < 0) { drawSettingsHomeP(); return; }
    switch (cat_) {
      case C_SCREEN: drawCatScreenP(); break;
      case C_GENERAL: drawCatGeneral(); break;   // dùng chung: vị trí điều khiển tính theo chiều màn hình
      case C_SLOTS: drawCatSlotsP(); break;
      case C_ALARM: drawCatAlarmP(); break;
      case C_GAUGE: drawCatGaugeP(); break;
      case C_SENSOR: drawCatSensorP(); break;
      default: drawSettingsHomeP(); break;
    }
  }

  void drawSettingsHomeP() {
    using namespace draw;
    setHeader(assets::L_SET_TITLE);
    static const uint16_t TT[C_COUNT] = {assets::L_CAT_SCREEN, assets::L_CAT_GENERAL, assets::L_CAT_SLOTS, assets::L_CAT_ALARM,
                                         assets::L_CAT_GAUGE, assets::L_CAT_SENSOR, assets::L_CAT_NET, assets::L_CAT_INFO};
    static const uint16_t TS[C_COUNT] = {assets::L_CAT_SCREEN_S, assets::L_CAT_GENERAL_S, assets::L_CAT_SLOTS_S, assets::L_CAT_ALARM_S,
                                         assets::L_CAT_GAUGE_S, assets::L_CAT_SENSOR_S, assets::L_CAT_NET_S, assets::L_CAT_INFO_S};
    static const uint8_t IC[C_COUNT] = {assets::I_EYE, assets::I_GEAR, assets::I_BARS, assets::I_WARN,
                                        assets::I_SPEED, assets::I_THROTTLE, assets::I_WIFI, assets::I_INFO};
    for (int i = 0; i < C_COUNT; i++) {
      Rect r = {8, (int16_t)(52 + i * 53), 304, 49};
      g_->fillRoundRect(r.x, r.y, r.w, r.h, 12, col::CARD);
      g_->drawRoundRect(r.x, r.y, r.w, r.h, 12, col::BORDER);
      iconAt(g_, IC[i], r.x + 14, r.y + (r.h - 20) / 2, col::ACCENT, col::CARD);
      labelAt(g_, TT[i], r.x + 46, r.y + 5, col::TEXT, col::CARD);
      labelAt(g_, TS[i], r.x + 46, r.y + 28, col::MUTED, col::CARD);
      const assets::Mask& ch = icon(assets::I_CHEV);
      mask(g_, ch, r.x + r.w - 12 - ch.w, r.y + (r.h - ch.h) / 2, col::DIM, col::CARD);
      addHit(r, A_CAT, i);
    }
  }

  void drawCatScreenP() {
    using namespace draw;
    static const uint16_t THL[2] = {assets::L_THEME_DARK, assets::L_THEME_LIGHT};
    static const uint16_t ROTL[2] = {assets::L_ROT_0, assets::L_ROT_180};
    static const uint16_t ORL[2] = {assets::L_ORI_LAND, assets::L_ORI_PORT};
    setHeader(assets::L_CAT_SCREEN);
    int y = 52;
    // độ sáng: tên + số ở dòng trên, thanh trượt ở dòng dưới
    labelAt(g_, assets::L_SET_BRIGHT, 14, y + 4, col::TEXT, col::BG);
    {
      char s[8];
      snprintf(s, sizeof s, "%d", cfg.brightness);
      numR(g_, assets::NUM_S, s, 290, y + 4, col::TEXT, col::BG);
      labelAt(g_, assets::L_UNIT_PCT, 293, y + 4, col::MUTED, col::BG);
      int x0 = 26, x1 = 294, ty = y + 42;
      g_->fillRoundRect(x0, ty - 4, x1 - x0, 8, 4, col::TRACK);
      int kx = x0 + (cfg.brightness - 10) * (x1 - x0) / 90;
      g_->fillRoundRect(x0, ty - 4, kx - x0, 8, 4, col::ACCENT);
      g_->fillCircle(kx, ty, 13, col::TEXT);
      sliderX0_ = x0; sliderX1_ = x1;
      addHit({8, (int16_t)(y + 24), 304, 40}, A_BRIGHT);
    }
    y += 68; rowLine(y - 2);
    labelRow(assets::L_SET_THEME, y, 52);
    segmentedN({170, (int16_t)(y + 8), 136, 36}, THL, 2, cfg.light ? 1 : 0, A_THEME);
    y += 52; rowLine(y - 1);
    labelRow(assets::L_SET_ORIENT, y, 52);
    segmentedN({170, (int16_t)(y + 8), 136, 36}, ORL, 2, cfg.port ? 1 : 0, A_PORT);
    y += 52; rowLine(y - 1);
    labelRow(assets::L_SET_ROT, y, 52);
    segmentedN({170, (int16_t)(y + 8), 136, 36}, ROTL, 2, cfg.rot ? 1 : 0, A_ROT);
    y += 52; rowLine(y - 1);
    bigButton({14, (int16_t)(y + 8), 292, 40}, assets::L_SET_CALIB, col::ACCENT, A_CALIB);
    y += 58;
    labelAt(g_, assets::L_SET_ROTNOTE_P, 14, y, col::DIM, col::BG);
    labelAt(g_, assets::L_SET_ORINOTE, 14, y + 38, col::DIM, col::BG);
  }

  void drawCatSlotsP() {
    using namespace draw;
    setHeader(assets::L_CAT_SLOTS);
    labelC(g_, assets::L_SLOT_HINT, PW / 2, 53, col::MUTED, col::BG);
    // bản đồ thu nhỏ của màn hình số liệu dọc: đồng hồ ở trên, rồi 2 cột x 3 hàng + một ô rộng
    Rect c = {8, 76, 304, 56};
    g_->drawRoundRect(c.x, c.y, c.w, c.h, 12, col::TRACK);
    iconAt(g_, assets::I_SPEED, c.x + 100, c.y + 18, col::DIM, col::BG);
    labelAt(g_, assets::L_SLOT_GAUGE, c.x + 128, c.y + (c.h - label(assets::L_SLOT_GAUGE).h) / 2, col::DIM, col::BG);
    const Rect cell[NSLOT] = {{8, 138, 150, 64}, {162, 138, 150, 64}, {8, 206, 150, 64}, {162, 206, 150, 64},
                              {8, 274, 150, 64}, {162, 274, 150, 64}, {8, 342, 304, 64}};
    for (int i = 0; i < NSLOT; i++) {
      Rect r = cell[i];
      Metric m = (Metric)cfg.slot[i];
      g_->fillRoundRect(r.x, r.y, r.w, r.h, 12, col::CARD);
      g_->drawRoundRect(r.x, r.y, r.w, r.h, 12, col::BORDER);
      iconAt(g_, assets::METRIC_ICON[m], r.x + (r.w - 20) / 2, r.y + 8, col::ACCENT, col::CARD);
      const assets::Mask& lb = label(assets::METRIC_CARD1[m]);
      mask(g_, lb, r.x + (r.w - lb.w) / 2, r.y + 36, col::TEXT, col::CARD);
      addHit(r, A_SLOT, i);
    }
  }

  void drawCatAlarmP() {
    using namespace draw;
    setHeader(assets::L_CAT_ALARM);
    Metric m = (Metric)alMetric_;
    {
      Rect lb = {8, 52, 50, 40}, rb = {262, 52, 50, 40};
      g_->fillRoundRect(lb.x, lb.y, lb.w, lb.h, 10, col::TRACK);
      g_->fillRoundRect(rb.x, rb.y, rb.w, rb.h, 10, col::TRACK);
      g_->fillTriangle(lb.x + 31, lb.y + 11, lb.x + 31, lb.y + 29, lb.x + 19, lb.y + 20, col::TEXT);
      g_->fillTriangle(rb.x + 21, rb.y + 11, rb.x + 21, rb.y + 29, rb.x + 33, rb.y + 20, col::TEXT);
      addHit(grow(lb, 0, 3), A_AL_SEL, -1);
      addHit(grow(rb, 0, 3), A_AL_SEL, 1);
      const assets::Mask& tl = label(assets::METRIC_TITLE[m]);
      int tw = 28 + tl.w, x = 160 - tw / 2;
      if (tw <= 200) iconAt(g_, assets::METRIC_ICON[m], x, 62, col::MUTED, col::BG);   // tên dài: bỏ biểu tượng cho khỏi đè mũi tên
      labelAt(g_, assets::METRIC_TITLE[m], tw <= 200 ? x + 28 : 160 - tl.w / 2, 52 + (40 - tl.h) / 2, col::TEXT, col::BG);
    }
    if (m == M_RPM) {
      labelC(g_, assets::L_AL_NONE, PW / 2, 160, col::MUTED, col::BG);
      labelC(g_, assets::L_GA_RED, PW / 2, 190, col::DIM, col::BG);
      return;
    }
    static const uint16_t LB[4] = {assets::L_AL_WARN_HI, assets::L_AL_ALARM_HI, assets::L_AL_WARN_LO, assets::L_AL_ALARM_LO};
    const uint32_t LC[4] = {col::WARN, col::BAD, col::WARN, col::BAD};
    Alarm& a = cfg.alarm[m];
    float* F[4] = {&a.warnHi, &a.alarmHi, &a.warnLo, &a.alarmLo};
    int y = 100;
    for (int i = 0; i < 4; i++) {
      g_->fillCircle(22, y + 11, 6, LC[i]);
      labelAt(g_, LB[i], 36, y + (22 - label(LB[i]).h) / 2, col::TEXT, col::BG);
      char s[12];
      bool off = isnan(*F[i]);
      if (off) snprintf(s, sizeof s, "--");
      else snprintf(s, sizeof s, "%.*f", INFO[m].dec, toDisp(m, *F[i]));
      stepper(312 - 92 - 88, y + 24, 36, 92, s, off, A_AL_ADJ, i * 2, i * 2 + 1, A_AL_TOGGLE, i);
      rowLine(y + 64);
      y += 67;
    }
    bigButton({14, 372, 150, 38}, assets::L_AL_RESET, col::ACCENT, A_AL_RESET);
    labelAt(g_, unitLabel(m), 178, 372 + (38 - label(unitLabel(m)).h) / 2, col::MUTED, col::BG);
  }

  void drawCatGaugeP() {
    using namespace draw;
    setHeader(assets::L_CAT_GAUGE);
    char s[8];
    int y = 56;
    labelAt(g_, assets::L_GA_MAX, 14, y + 4, col::TEXT, col::BG);
    snprintf(s, sizeof s, "%u", cfg.rpmMax);
    stepper(312 - 96 - 88, y + 30, 36, 96, s, false, A_RPMMAX, -1, 1);
    rowLine(y + 72);
    y += 78;
    labelAt(g_, assets::L_GA_RED, 14, y + 4, col::TEXT, col::BG);
    snprintf(s, sizeof s, "%u", cfg.rpmRed);
    stepper(312 - 96 - 88, y + 30, 36, 96, s, false, A_REDLINE, -1, 1);
    rowLine(y + 72);
    y += 90;
    int bx = 14, bw = 292, by = y + 8;
    g_->fillRoundRect(bx, by, bw, 14, 7, col::TRACK);
    int rx = bx + (int)((long)bw * cfg.rpmRed / cfg.rpmMax);
    g_->fillRoundRect(bx, by, rx - bx, 14, 7, col::ACCENT);
    g_->fillRoundRect(rx, by, bx + bw - rx, 14, 7, col::BAD);
    labelAt(g_, assets::L_GA_NOTE_P, 14, by + 28, col::DIM, col::BG);
  }

  void drawCatSensorP() {
    using namespace draw;
    setHeader(assets::L_CAT_SENSOR);
    labelAt(g_, assets::L_SN_TPS, 14, 54, col::TEXT, col::BG);
    labelAt(g_, assets::L_SN_TPS_NOTE_P, 14, 80, col::DIM, col::BG);
    bool live = !isnan(data_.tpsRaw);
    char s[12];
    labelAt(g_, assets::L_SN_NOW, 14, 142, col::MUTED, col::BG);
    if (live) {
      snprintf(s, sizeof s, "%.2f", data_.tpsRaw);
      num(g_, assets::NUM_M, s, 104, 128, col::TEXT, col::BG);
      labelAt(g_, assets::L_UNIT_V, 104 + numWidth(assets::NUM_M, s) + 6, 128 + assets::NUM_M.h - 18, col::MUTED, col::BG);
    } else {
      labelAt(g_, assets::L_SN_NEEDLIVE, 104, 142, col::WARN, col::BG);
    }
    struct B { uint16_t lbl; float v; Act a; };
    B b[2] = {{assets::L_SN_CLOSED, cfg.tpsV0, A_TPS0}, {assets::L_SN_OPEN, cfg.tpsV1, A_TPS1}};
    for (int i = 0; i < 2; i++) {
      Rect r = {10, (int16_t)(184 + i * 58), 300, 50};
      g_->fillRoundRect(r.x, r.y, r.w, r.h, 10, col::CARD);
      g_->drawRoundRect(r.x, r.y, r.w, r.h, 10, live ? col::ACCENT : col::BORDER);
      labelAt(g_, b[i].lbl, r.x + 12, r.y + (r.h - label(b[i].lbl).h) / 2, live ? col::TEXT : col::DIM, col::CARD);
      if (msgUntil_ && msgWhich_ == i + 1) {
        labelAt(g_, assets::L_SN_SAVED, r.x + r.w - 12 - label(assets::L_SN_SAVED).w, r.y + (r.h - label(assets::L_SN_SAVED).h) / 2, col::GOOD, col::CARD);
      } else {
        snprintf(s, sizeof s, "%.2f", b[i].v);
        numR(g_, assets::NUM_S, s, r.x + r.w - 30, r.y + (r.h - assets::NUM_S.h) / 2, col::TEXT, col::CARD);
        labelAt(g_, assets::L_UNIT_V, r.x + r.w - 25, r.y + (r.h - label(assets::L_UNIT_V).h) / 2, col::MUTED, col::CARD);
      }
      if (live) addHit(r, b[i].a);
    }
  }

  // ---------------------------------------------------------------- màn hình mở đầu (dọc) ----------
  void drawHomeP() {
    using namespace draw;
    nh_ = 0;
    g_->fillScreen(col::BG);
    drawHeaderDash();
    addHit(grow(gearRect(), 8, 6), A_SETTINGS);
    addHit(chipHit(), A_LINK);
    // thẻ "Chuẩn bị"
    card({8, 70, 304, 116});
    labelAt(g_, assets::L_HM_STEPS, 20, 77, col::MUTED, col::CARD);
    static const uint16_t S[3] = {assets::L_HM_S1, assets::L_HM_S2, assets::L_HM_S3};
    for (int i = 0; i < 3; i++) {
      int cy = 105 + i * 25;
      g_->drawCircle(32, cy, 10, col::ACCENT);
      char d[2] = {(char)('1' + i), 0};
      asciiC(g_, assets::ASC_M, d, 32, cy - assets::ASC_M.h / 2, col::ACCENT, col::CARD);
      const assets::Mask& m = label(S[i]);
      mask(g_, m, 52, cy - m.h / 2, col::TEXT, col::CARD);
    }
    labelAt(g_, assets::L_HM_SAFE, 20, 168, col::DIM, col::CARD);
    {
      Rect b = {8, 194, 304, 52};
      g_->fillRoundRect(b.x, b.y, b.w, b.h, 13, col::ACCENT);
      const assets::Mask& m = label(assets::L_HM_START);
      int total = 20 + 10 + m.w, x0 = b.x + (b.w - total) / 2;
      iconAt(g_, assets::I_PLAY, x0, b.y + (b.h - 20) / 2, col::ON_ACCENT, col::ACCENT);
      mask(g_, m, x0 + 30, b.y + (b.h - m.h) / 2, col::ON_ACCENT, col::ACCENT);
      addHit(b, A_START);
    }
    {
      Rect b = {8, 252, 304, 38};
      card(b);
      labelIn(g_, assets::L_HM_DEMO, b, col::MUTED, col::CARD);
      addHit(b, A_DEMOGO);
    }
    {   // chọn xe
      Rect r = {8, 296, 304, 44};
      card(r);
      labelAt(g_, assets::L_HM_CAR, r.x + 14, r.y + 6, col::MUTED, col::CARD);
      drawVehValue(r.x + 14, r.y + 23, col::TEXT, col::CARD);
      iconAt(g_, assets::I_CHEV, r.x + r.w - 28, r.y + 12, col::DIM, col::CARD);
      addHit(r, A_VEH_OPEN);
    }
    labelAt(g_, assets::L_HM_SRC, 10, 346, col::MUTED, col::BG);
    segmented({8, 362, 304, 30}, assets::L_SRC_SIM, assets::L_SRC_REAL, cfg.realKline, A_SRC);
    static const uint8_t PILL_ICO[3] = {assets::I_BLUETOOTH, assets::I_WIFI, assets::I_USB};
    for (int i = 0; i < 3; i++) {
      Rect r = {(int16_t)(8 + i * 104), 398, 96, 34};
      bool on = net_.present && (i == 0 ? net_.ble : (i == 1 ? net_.wifi != NWM_OFF : true));
      card(r);
      iconAt(g_, PILL_ICO[i], r.x + 8, r.y + 7, on ? col::ACCENT : col::DIM, col::CARD);
      uint32_t tc = on ? col::TEXT : col::DIM;
      int tx = r.x + 34, ty = r.y + (r.h - assets::ASC_M.h) / 2;
      if (!net_.present) ascii(g_, assets::ASC_M, "--", tx, ty, col::DIM, col::CARD);
      else if (i == 0) { const assets::Mask& m = label(net_.ble ? assets::L_NT_ON : assets::L_NT_OFF); mask(g_, m, tx, r.y + (r.h - m.h) / 2, tc, col::CARD); }
      else if (i == 1) {
        if (net_.wifi == NWM_OFF) { const assets::Mask& m = label(assets::L_NT_OFF); mask(g_, m, tx, r.y + (r.h - m.h) / 2, tc, col::CARD); }
        else ascii(g_, assets::ASC_M, net_.wifi == NWM_AP ? "AP" : "STA", tx, ty, tc, col::CARD);
      } else ascii(g_, assets::ASC_M, net_.usb == NUM_NET ? "NET" : (net_.usb == NUM_MIDI ? "MIDI" : "COM"), tx, ty, tc, col::CARD);
      addHit(r, A_NET_OPEN, NT_LINKS);
    }
    {
      Rect r = {8, 438, 304, 36};
      card(r, col::ACCENT);
      iconAt(g_, assets::I_QR, r.x + 12, r.y + 8, col::ACCENT, col::CARD);
      const assets::Mask& m = label(assets::L_HM_QR);
      mask(g_, m, r.x + 42, r.y + (r.h - m.h) / 2, col::TEXT, col::CARD);
      addHit(r, A_NET_OPEN, NT_PAIR);
    }
    if (nudgeVisible()) drawNudgeP();
    if (sheetVisible()) drawTermsSheetP();
  }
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
