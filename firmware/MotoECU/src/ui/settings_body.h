// settings_body.h - phần THÂN của class ui::App: toàn bộ Cài đặt và Thiết bị & kết nối (cả bản ngang lẫn dọc).
// Một khung chung: bản ngang có cột mục bên trái, bản dọc có hàng biểu tượng trên cùng; nội dung vẽ trong vùng Area,
// nên mỗi trang chỉ viết một lần. Trang chỉ đọc cfg / net_ / stv_ / data_ và gắn vùng bấm.

  struct Area { int x, y, w, h; };
  struct NavItem { int ico; const assets::Mask* t; const assets::Mask* t2; Act act; int arg; };   // ico < 0: biểu tượng thiết bị
  static constexpr int SIDE_W = 128;

  void navIcon(int ico, int x, int y, uint32_t fg, uint32_t bg) {
    if (ico < 0) draw::mask(g_, home::IC_DEV_S, x, y, fg, bg);
    else draw::iconAt(g_, ico, x, y, fg, bg);
  }
  // tab bo góc: tab thường nổi nhẹ khỏi nền cột; tab đang chọn ngả sang màu nhấn, có viền nhấn
  uint32_t tabFill(bool on) const { return on ? draw::mix888(col::ACCENT, col::CARD_TOP, 0.22f) : (uint32_t)col::CARD_TOP; }
  void drawTabPill(int x, int y, int w, int h, bool on) {
    if (on) {
      g_->fillSmoothRoundRect(x, y, w, h, 11, (uint32_t)col::ACCENT);
      g_->fillSmoothRoundRect(x + 1, y + 1, w - 2, h - 2, 10, tabFill(true));
    } else {
      g_->fillSmoothRoundRect(x, y, w, h, 11, tabFill(false));
    }
  }
  // Khung trang; trả về vùng dành cho nội dung.
  Area drawShell(const NavItem* it, int n, int sel, const assets::Mask& title, const assets::Mask& header) {
    using namespace draw;
    nh_ = 0;
    g_->fillScreen(col::BG);
    if (!portrait_) {
      g_->fillRect(0, 0, SIDE_W, SCR_H, col::CARD);
      iconAt(g_, assets::I_BACK, 12, 10, col::TEXT, col::CARD);
      labelAt(g_, assets::L_SET_BACK, 42, (40 - label(assets::L_SET_BACK).h) / 2, col::TEXT, col::CARD);
      g_->drawFastHLine(0, 39, SIDE_W, col::BORDER);
      addHit({0, 0, SIDE_W, 40}, A_BACK);
      for (int i = 0; i < n; i++) {
        const int y = 40 + i * 40;
        const bool on = (i == sel);
        const uint32_t bg = tabFill(on), fg = on ? col::TEXT : col::MUTED;
        drawTabPill(4, y + 3, SIDE_W - 8, 34, on);
        navIcon(it[i].ico, 9, y + 10, on ? col::ACCENT : col::MUTED, bg);
        if (it[i].t2) {
          mask(g_, *it[i].t, 31, y + 5, fg, bg);
          mask(g_, *it[i].t2, 31, y + 20, fg, bg);
        } else {
          mask(g_, *it[i].t, 31, y + (40 - it[i].t->h) / 2, fg, bg);
        }
        addHit({0, (int16_t)y, SIDE_W, 40}, it[i].act, it[i].arg);
      }
      mask(g_, title, 134, (40 - title.h) / 2, col::TEXT, col::BG);
      drawClockR(470, 12, col::MUTED);
      g_->drawFastHLine(132, 39, 340, col::BORDER);
      return {132, 46, 340, 268};
    }
    Rect r = {6, 4, 44, 34};
    card(r, col::BORDER, 10);
    iconAt(g_, assets::I_BACK, r.x + 12, r.y + 7, col::TEXT, col::CARD);
    addHit({0, 0, 60, 42}, A_BACK);
    mask(g_, header, PW / 2 - header.w / 2 + 12, (42 - header.h) / 2, col::TEXT, col::BG);
    g_->fillRect(0, 43, PW, 44, col::CARD);
    const int cw = PW / n;
    for (int i = 0; i < n; i++) {
      const int x = (PW - cw * n) / 2 + i * cw;
      const bool on = (i == sel);
      drawTabPill(x + 2, 47, cw - 4, 36, on);
      navIcon(it[i].ico, x + (cw - 20) / 2, 55, on ? col::ACCENT : col::MUTED, tabFill(on));
      addHit({(int16_t)x, 43, (int16_t)cw, 44}, it[i].act, it[i].arg);
    }
    mask(g_, title, 10, 94, col::MUTED, col::BG);
    return {8, 118, 304, 356};
  }

  // thẻ gồm nhiều hàng, ngăn bằng đường mảnh
  void group(int x, int y, int w, int rows, int rh) {
    card({(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)(rows * rh)});
    for (int i = 1; i < rows; i++) g_->drawFastHLine(x + 10, y + i * rh, w - 20, col::TRACK);
  }
  void onCard(uint16_t id, int x, int y, uint32_t fg) { draw::labelAt(g_, id, x, y, fg, col::CARD); }
  void rowName(uint16_t id, int x, int y, int h) { onCard(id, x + 12, y + (h - draw::label(id).h) / 2, col::TEXT); }

  // ================================================================ Cài đặt ================
  void drawSettings() {
    // V1.1.1: Màn hình, Ô hiển thị, Vòng tua, Kết nối, Cập nhật, Thông tin
    static const uint8_t CATS[3] = {C_SCREEN, C_SLOTS, C_GAUGE};
    static const uint16_t TT[3] = {assets::L_CAT_SCREEN, assets::L_CAT_SLOTS, assets::L_CAT_GAUGE};
    static const uint8_t IC[3] = {assets::I_EYE, assets::I_BARS, assets::I_SPEED};
    NavItem it[6];
    for (int i = 0; i < 3; i++) it[i] = {IC[i], &draw::label(TT[i]), nullptr, A_CAT, CATS[i]};
    it[3] = {assets::I_GEAR, &draw::label(assets::L_CAT_NET), nullptr, A_CAT, C_NET};
    it[4] = {assets::I_UPDATE, &draw::label(assets::L_CAT_UPD), nullptr, A_CAT, C_UPD};
    it[5] = {assets::I_INFO, &draw::label(assets::L_CAT_INFO), nullptr, A_CAT, C_INFO};
    int si = 0;
    for (int i = 0; i < 3; i++) if (cat_ == CATS[i]) si = i;
    if (cat_ == C_UPD) si = 4;
    if (cat_ == C_INFO) si = 5;
    const assets::Mask& ttl = draw::label(si == 4 ? assets::L_CAT_UPD : (si == 5 ? assets::L_CAT_INFO : TT[si]));
    const Area a = drawShell(it, 6, si, ttl, draw::label(si == 4 ? assets::L_CAT_UPD : (si == 5 ? assets::L_CAT_INFO : assets::L_SET_TITLE)));
    if (si == 4) { setUpdate(a); return; }
    if (si == 5) { setInfo(a); return; }
    switch (CATS[si]) {
      case C_SLOTS: setSlots(a); break;
      case C_GAUGE: setGauge(a); break;
      default: setScreen(a); break;
    }
  }

  // ---- Thông tin: Điều khoản sử dụng + Chế độ thử (xem giao diện bằng số liệu mô phỏng) ----
  void setInfo(Area a) {
    using namespace draw;
    const int bh = portrait_ ? 56 : 52;
    tryButton({(int16_t)a.x, (int16_t)a.y, (int16_t)a.w, (int16_t)bh});
    linkButton({(int16_t)a.x, (int16_t)(a.y + bh + 10), (int16_t)a.w, (int16_t)bh}, assets::L_TM_BTN, A_TERMS_OPEN, 0, col::BORDER, true);
  }

  // ---- Cập nhật phần mềm ----
  static uint16_t updErrLabel(uint8_t e) {
    switch (e) {
      case 1: return assets::L_UPD_E_NOWIFI;
      case 2: return assets::L_UPD_E_NET;
      case 3: return assets::L_UPD_E_NOSD;
      case 4: return assets::L_UPD_E_NOFILE;
      case 5: return assets::L_UPD_E_FORMAT;
      case 6: return assets::L_UPD_E_SIG;
      case 7: return assets::L_UPD_E_OLD;
      case 8: return assets::L_UPD_E_SIZE;
      case 9: return assets::L_UPD_E_FLASH;
      case 10: return assets::L_UPD_E_HASH;
      default: return assets::L_UPD_E_MEM;
    }
  }
  // nút lớn: biểu tượng + tên + một dòng gợi ý
  void updChoice(Rect r, int ico, uint16_t name, uint16_t hint, int arg) {
    using namespace draw;
    card(r);
    iconAt(g_, ico, r.x + 14, r.y + (r.h - 20) / 2, col::ACCENT, col::CARD);
    labelAt(g_, name, r.x + 46, r.y + 9, col::TEXT, col::CARD);
    labelAt(g_, hint, r.x + 46, r.y + 32, col::DIM, col::CARD);
    addHit(r, A_UPD, arg);
  }
  void updButton(Rect r, uint16_t lbl, bool primary, int arg) {
    using namespace draw;
    if (primary) {
      g_->fillRoundRect(r.x, r.y, r.w, r.h, 10, col::ACCENT);
      labelIn(g_, lbl, r, col::ON_ACCENT, col::ACCENT);
    } else {
      card(r, col::BORDER, 10);
      labelIn(g_, lbl, r, col::TEXT, col::CARD);
    }
    addHit(r, A_UPD, arg);
  }
  void setUpdate(Area a) {
    using namespace draw;
    updDrawnSig_ = updSig();
    const UpdInfo& u = upd_;
    int y = a.y;
    // bản đang dùng (và bản mới nếu đã biết)
    card({(int16_t)a.x, (int16_t)y, (int16_t)a.w, 56});
    onCard(assets::L_UPD_CUR, a.x + 12, y + 8, col::MUTED);
    ascii(g_, assets::ASC_M, u.cur[0] ? u.cur : "-", a.x + 12, y + 30, col::TEXT, col::CARD);
    if (u.next[0] && u.state != UU_IDLE && u.state != UU_CHECKING && u.state != UU_BGLOAD) {
      onCard(assets::L_UPD_NEW, a.x + a.w / 2 + 12, y + 8, col::MUTED);
      ascii(g_, assets::ASC_M, u.next, a.x + a.w / 2 + 12, y + 30, (u.state == UU_AVAILABLE || u.state == UU_READY) ? col::GOOD : col::MUTED, col::CARD);
    }
    y += 64;
    const int bw = a.w;
    switch (u.state) {
      case UU_CHECKING:
        labelC(g_, assets::L_UPD_CHECKING, a.x + a.w / 2, y + 40, col::MUTED, col::BG);
        break;
      case UU_UPTODATE:
        iconAt(g_, assets::I_CHECK, a.x + a.w / 2 - 10, y + 18, col::GOOD, col::BG);
        labelC(g_, assets::L_UPD_UPTODATE, a.x + a.w / 2, y + 50, col::TEXT, col::BG);
        updButton({(int16_t)a.x, (int16_t)(y + 100), (int16_t)bw, 44}, assets::L_UPD_CLOSE, false, UQ_CLOSE);
        break;
      case UU_AVAILABLE:
        labelC(g_, assets::L_UPD_AVAIL, a.x + a.w / 2, y + 26, col::GOOD, col::BG);
        labelC(g_, assets::L_UPD_KEEP, a.x + a.w / 2, y + 54, col::DIM, col::BG);
        updButton({(int16_t)a.x, (int16_t)(y + 92), (int16_t)bw, 46}, assets::L_UPD_GO, true, UQ_INSTALL);
        updButton({(int16_t)a.x, (int16_t)(y + 146), (int16_t)bw, 40}, assets::L_UPD_CANCEL, false, UQ_CANCEL);
        break;
      case UU_READY:
        iconAt(g_, assets::I_CHECK, a.x + a.w / 2 - 10, y + 6, col::GOOD, col::BG);
        labelC(g_, assets::L_UPD_READY, a.x + a.w / 2, y + 38, col::GOOD, col::BG);
        labelC(g_, assets::L_UPD_READY_H, a.x + a.w / 2, y + 64, col::DIM, col::BG);
        updButton({(int16_t)a.x, (int16_t)(y + 92), (int16_t)bw, 46}, assets::L_UPD_GO, true, UQ_INSTALL);
        updButton({(int16_t)a.x, (int16_t)(y + 146), (int16_t)bw, 40}, assets::L_NG_LATER, false, UQ_LATER);
        break;
      case UU_BGLOAD: {
        labelC(g_, assets::L_UPD_BG, a.x + a.w / 2, y + 22, col::TEXT, col::BG);
        const int bx = a.x + 8, bwid = a.w - 16, by = y + 62;
        g_->fillRoundRect(bx, by, bwid, 12, 6, col::TRACK);
        const int fw = bwid * u.pct / 100;
        if (fw > 0) g_->fillRoundRect(bx, by, fw < 12 ? 12 : fw, 12, 6, col::ACCENT);
        char t[8];
        snprintf(t, sizeof t, "%d%%", u.pct);
        asciiC(g_, assets::ASC_M, t, a.x + a.w / 2, by + 24, col::TEXT, col::BG);
        updButton({(int16_t)a.x, (int16_t)(y + 168), (int16_t)bw, 36}, assets::L_UPD_CANCEL, false, UQ_CANCEL);
        break;
      }
      case UU_INSTALLING:
      case UU_DONE: {
        const bool done = u.state == UU_DONE;
        labelC(g_, done ? assets::L_UPD_DONE : assets::L_UPD_INSTALLING, a.x + a.w / 2, y + 22, done ? col::GOOD : col::TEXT, col::BG);
        const int bx = a.x + 8, bwid = a.w - 16, by = y + 62;
        g_->fillRoundRect(bx, by, bwid, 12, 6, col::TRACK);
        const int fw = bwid * (done ? 100 : u.pct) / 100;
        if (fw > 0) g_->fillRoundRect(bx, by, fw < 12 ? 12 : fw, 12, 6, done ? col::GOOD : col::ACCENT);
        char t[8];
        snprintf(t, sizeof t, "%d%%", done ? 100 : u.pct);
        asciiC(g_, assets::ASC_M, t, a.x + a.w / 2, by + 24, col::TEXT, col::BG);
        if (!done) labelC(g_, assets::L_UPD_KEEP, a.x + a.w / 2, by + 56, col::WARN, col::BG);
        if (!done) updButton({(int16_t)a.x, (int16_t)(y + 168), (int16_t)bw, 36}, assets::L_UPD_CANCEL, false, UQ_CANCEL);
        break;
      }
      case UU_ERROR:
        iconAt(g_, assets::I_WARN, a.x + a.w / 2 - 10, y + 14, col::WARN, col::BG);
        labelC(g_, updErrLabel(u.err), a.x + a.w / 2, y + 46, col::TEXT, col::BG);
        updButton({(int16_t)a.x, (int16_t)(y + 100), (int16_t)bw, 44}, assets::L_UPD_CLOSE, false, UQ_CLOSE);
        break;
      default:   // chưa làm gì: hai nguồn cập nhật
        updChoice({(int16_t)a.x, (int16_t)y, (int16_t)bw, 58}, assets::I_WIFI, assets::L_UPD_B_WIFI, assets::L_UPD_H_WIFI, UQ_CHECK_WIFI);
        updChoice({(int16_t)a.x, (int16_t)(y + 66), (int16_t)bw, 58}, assets::I_SDCARD, assets::L_UPD_B_SD, assets::L_UPD_H_SD, UQ_SCAN_SD);
        {   // công tắc tự kiểm tra + tải ngầm
          const Rect r = {(int16_t)a.x, (int16_t)(y + 132), (int16_t)bw, 58};
          card(r);
          onCard(assets::L_UPD_AUTO, r.x + 14, r.y + 9, col::TEXT);
          onCard(assets::L_UPD_AUTO_H, r.x + 14, r.y + 34, col::DIM);
          const Rect sw = {(int16_t)(r.x + r.w - 66), (int16_t)(r.y + 14), 58, 30};
          g_->fillRoundRect(sw.x, sw.y, sw.w, sw.h, 15, u.autoOn ? col::ACCENT : col::TRACK);
          g_->fillCircle(u.autoOn ? sw.x + sw.w - 15 : sw.x + 15, sw.y + 15, 11, u.autoOn ? col::ON_ACCENT : col::MUTED);
          addHit(r, A_UPD, u.autoOn ? UQ_AUTO_OFF : UQ_AUTO_ON);
        }
        break;
    }
  }

  // ---- Màn hình ----
  // thẻ độ sáng: vẽ riêng để kéo thanh chỉ vẽ lại và đẩy đúng thẻ này (hit = false: không thêm vùng bấm lần nữa)
  // phần động của thẻ: con số và dải thanh trượt (phần còn lại của thẻ giữ nguyên); dùng chung cho vẽ cả thẻ và vẽ lại khi kéo
  void brightNumber(const Area& a) {
    using namespace draw;
    char s[8];
    snprintf(s, sizeof s, "%d", cfg.brightness);
    g_->fillRect(a.x + a.w - 26 - 56, a.y + 5, 56, 20, (uint32_t)col::CARD);   // chừa chữ "%" bên phải
    numR(g_, assets::NUM_S, s, a.x + a.w - 26, a.y + 7, col::TEXT, col::CARD);
  }
  void brightSlider(const Area& a) {
    const int x0 = a.x + 24, x1 = a.x + a.w - 24, ty = a.y + 44;
    g_->fillRect(a.x + 10, a.y + 30, a.w - 20, 28, (uint32_t)col::CARD);   // chừa góc bo của thẻ (bán kính 10)
    g_->fillRoundRect(x0, ty - 4, x1 - x0, 8, 4, col::TRACK);
    const int kx = x0 + (cfg.brightness - 10) * (x1 - x0) / 90;
    g_->fillRoundRect(x0, ty - 4, kx - x0, 8, 4, col::ACCENT);
    g_->fillCircle(kx, ty, 12, col::TEXT);
    sliderX0_ = x0; sliderX1_ = x1;
  }
  void brightCard(Area a, bool hit) {
    using namespace draw;
    const int y = a.y;
    card({(int16_t)a.x, (int16_t)y, (int16_t)a.w, 64});
    onCard(assets::L_SET_BRIGHT, a.x + 12, y + 8, col::TEXT);
    brightNumber(a);
    onCard(assets::L_UNIT_PCT, a.x + a.w - 23, y + 9, col::MUTED);
    brightSlider(a);
    if (hit) addHit({(int16_t)a.x, (int16_t)(y + 26), (int16_t)a.w, 38}, A_BRIGHT);
  }
  // kéo thanh: chỉ vẽ lại con số và dải thanh trượt (~27 KB thay vì cả thẻ + viền ~60 KB)
  void redrawBrightCard() {
    const Area a = {scrArea_.x, scrArea_.y, scrArea_.w, scrArea_.h};
    brightNumber(a);
    brightSlider(a);
    addDirty({(int16_t)(a.x + a.w - 26 - 56), (int16_t)(a.y + 5), 56, 20});
    addDirty({(int16_t)(a.x + 10), (int16_t)(a.y + 30), (int16_t)(a.w - 20), 28});
  }
  void setScreen(Area a) {
    using namespace draw;
    static const uint16_t ROTL[2] = {assets::L_ROT_0, assets::L_ROT_180};
    int y = a.y;
    scrArea_ = {a.x, a.y, a.w, a.h};
    brightCard(a, true);
    y += 70;
    const int rh = portrait_ ? 48 : 44;
    static const uint16_t ORL[2] = {assets::L_ORI_LAND, assets::L_ORI_PORT};
    group(a.x, y, a.w, 2, rh);
    const struct { uint16_t name; const uint16_t* opt; int sel; Act act; } R[2] = {
        {assets::L_SET_ORIENT, ORL, cfg.port ? 1 : 0, A_PORT},
        {assets::L_SET_ROT, ROTL, cfg.rot ? 1 : 0, A_ROT}};
    for (int i = 0; i < 2; i++) {
      rowName(R[i].name, a.x, y + i * rh, rh);
      segmentedN({(int16_t)(a.x + a.w - 144), (int16_t)(y + i * rh + (rh - 30) / 2), 136, 30}, R[i].opt, 2, R[i].sel, R[i].act);
    }
    y += 2 * rh + 6;
    bigButton({(int16_t)a.x, (int16_t)y, (int16_t)a.w, 36}, assets::L_SET_CALIB, col::ACCENT, A_CALIB);
    y += 40;
    if (!portrait_) {
      labelAt(g_, assets::L_SET_ROTNOTE, a.x, y, col::DIM, col::BG);
    } else {
      labelAt(g_, assets::L_SET_ROTNOTE_P, a.x, y + 2, col::DIM, col::BG);
    }
  }

  // ---- Chung: đơn vị, đồng hồ ----
  void setGeneral(Area a) {
    using namespace draw;
    static const uint16_t TL[2] = {assets::L_UNIT_C, assets::L_UNIT_F};
    static const uint16_t SL[2] = {assets::L_UNIT_KMH, assets::L_UNIT_MPH};
    const int rh = 50;
    int y = a.y;
    group(a.x, y, a.w, 3, rh);
    rowName(assets::L_SET_TEMP, a.x, y, rh);
    segmentedN({(int16_t)(a.x + a.w - 144), (int16_t)(y + 9), 136, 32}, TL, 2, cfg.fahrenheit ? 1 : 0, A_TEMPU);
    rowName(assets::L_SET_SPEEDU, a.x, y + rh, rh);
    segmentedN({(int16_t)(a.x + a.w - 144), (int16_t)(y + rh + 9), 136, 32}, SL, 2, cfg.mph ? 1 : 0, A_SPEEDU);
    rowName(assets::L_SET_SHOWCLK, a.x, y + 2 * rh, rh);
    {
      Rect r = {(int16_t)(a.x + a.w - 66), (int16_t)(y + 2 * rh + 10), 58, 30};
      g_->fillRoundRect(r.x, r.y, r.w, r.h, 15, cfg.showClock ? col::ACCENT : col::TRACK);
      g_->fillCircle(cfg.showClock ? r.x + r.w - 15 : r.x + 15, r.y + 15, 11, cfg.showClock ? col::ON_ACCENT : col::MUTED);
      addHit({(int16_t)(r.x - 60), (int16_t)(y + 2 * rh), (int16_t)(r.w + 68), (int16_t)rh}, A_SHOWCLK);
    }
    y += 3 * rh + 8;
    clkSigDrawn_ = clkSig();
    card({(int16_t)a.x, (int16_t)y, (int16_t)a.w, 56});
    if (!cfg.showClock) {
      onCard(assets::L_CK_HINT, a.x + 12, y + 20, col::DIM);
    } else if (wallMin_ >= 0) {
      g_->fillCircle(a.x + 16, y + 28, 4, col::GOOD);
      onCard(assets::L_CK_OK, a.x + 28, y + 20, col::MUTED);
    } else if (net_.wifiState == NWS_OK) {
      g_->fillCircle(a.x + 16, y + 28, 4, col::WARN);
      onCard(assets::L_CK_WAIT, a.x + 28, y + 20, col::WARN);
    } else {
      g_->fillCircle(a.x + 16, y + 28, 4, col::WARN);
      onCard(assets::L_CK_NEED, a.x + 28, y + 19, col::WARN);
      Rect b = {(int16_t)(a.x + a.w - 90), (int16_t)(y + 12), 80, 32};
      card(b, col::ACCENT, 10);
      labelIn(g_, assets::L_CK_GO, b, col::ACCENT, col::CARD);
      addHit(b, A_CAT, C_NET);
    }
  }

  // ---- Ô hiển thị: bản đồ thu nhỏ của màn số liệu; chạm một ô để đổi thông số ----
  void slotCell(int i, Rect r) {
    using namespace draw;
    const Metric m = (Metric)cfg.slot[i];
    card(r);
    const assets::Mask& lb = label(assets::METRIC_CARD1[m]);
    const int top = r.y + (r.h - 20 - 6 - lb.h) / 2;
    iconAt(g_, assets::METRIC_ICON[m], r.x + (r.w - 20) / 2, top, col::ACCENT, col::CARD);
    mask(g_, lb, r.x + (r.w - lb.w) / 2, top + 26, col::TEXT, col::CARD);
    addHit(r, A_SLOT, i);
  }
  void setSlots(Area a) {
    using namespace draw;
    labelC(g_, assets::L_SLOT_HINT, a.x + a.w / 2, a.y, col::MUTED, col::BG);
    const int y = a.y + 20;
    if (!portrait_) {
      static const int8_t P[NSLOT][2] = {{0, 0}, {0, 1}, {2, 0}, {2, 1}, {0, 2}, {1, 2}, {2, 2}};
      for (int i = 0; i < NSLOT; i++)
        slotCell(i, {(int16_t)(a.x + P[i][0] * 116), (int16_t)(y + P[i][1] * 82), 108, 76});
      Rect c = {(int16_t)(a.x + 116), (int16_t)y, 108, 158};
      g_->drawRoundRect(c.x, c.y, c.w, c.h, 12, col::TRACK);
      iconAt(g_, assets::I_SPEED, c.x + (c.w - 20) / 2, c.y + 54, col::DIM, col::BG);
      mask(g_, home::V_GAUGE1, c.x + (c.w - home::V_GAUGE1.w) / 2, c.y + 82, col::DIM, col::BG);
      mask(g_, home::V_GAUGE2, c.x + (c.w - home::V_GAUGE2.w) / 2, c.y + 98, col::DIM, col::BG);
      return;
    }
    Rect c = {(int16_t)a.x, (int16_t)y, (int16_t)a.w, 48};
    g_->drawRoundRect(c.x, c.y, c.w, c.h, 12, col::TRACK);
    iconAt(g_, assets::I_SPEED, c.x + 84, c.y + 14, col::DIM, col::BG);
    labelAt(g_, assets::L_SLOT_GAUGE, c.x + 112, c.y + (c.h - label(assets::L_SLOT_GAUGE).h) / 2, col::DIM, col::BG);
    for (int i = 0; i < NSLOT - 1; i++) slotCell(i, {(int16_t)(a.x + (i % 2) * 156), (int16_t)(y + 54 + (i / 2) * 68), 148, 62});
    slotCell(NSLOT - 1, {(int16_t)a.x, (int16_t)(y + 54 + 3 * 68), (int16_t)a.w, 62});
  }

  // ---- Cảnh báo ----
  void setAlarm(Area a) {
    using namespace draw;
    const Metric m = (Metric)alMetric_;
    {
      Rect lb = {(int16_t)a.x, (int16_t)a.y, 46, 38}, rb = {(int16_t)(a.x + a.w - 46), (int16_t)a.y, 46, 38};
      g_->fillRoundRect(lb.x, lb.y, lb.w, lb.h, 10, col::TRACK);
      g_->fillRoundRect(rb.x, rb.y, rb.w, rb.h, 10, col::TRACK);
      g_->fillTriangle(lb.x + 28, lb.y + 10, lb.x + 28, lb.y + 28, lb.x + 16, lb.y + 19, col::TEXT);
      g_->fillTriangle(rb.x + 18, rb.y + 10, rb.x + 18, rb.y + 28, rb.x + 30, rb.y + 19, col::TEXT);
      addHit(grow(lb, 0, 3), A_AL_SEL, -1);
      addHit(grow(rb, 0, 3), A_AL_SEL, 1);
      const assets::Mask& tl = label(assets::METRIC_TITLE[m]);
      const bool ic = tl.w + 28 <= a.w - 108;
      int x = a.x + (a.w - tl.w - (ic ? 28 : 0)) / 2;
      if (ic) { iconAt(g_, assets::METRIC_ICON[m], x, a.y + 9, col::MUTED, col::BG); x += 28; }
      labelAt(g_, assets::METRIC_TITLE[m], x, a.y + (38 - tl.h) / 2, col::TEXT, col::BG);
    }
    if (m == M_RPM) {
      card({(int16_t)a.x, (int16_t)(a.y + 46), (int16_t)a.w, 90});
      labelC(g_, assets::L_AL_NONE, a.x + a.w / 2, a.y + 68, col::MUTED, col::CARD);
      labelC(g_, assets::L_GA_RED, a.x + a.w / 2, a.y + 96, col::DIM, col::CARD);
      return;
    }
    static const uint16_t LB[4] = {assets::L_AL_WARN_HI, assets::L_AL_ALARM_HI, assets::L_AL_WARN_LO, assets::L_AL_ALARM_LO};
    const uint32_t LC[4] = {col::WARN, col::BAD, col::WARN, col::BAD};
    Alarm& al = cfg.alarm[m];
    float* F[4] = {&al.warnHi, &al.alarmHi, &al.warnLo, &al.alarmLo};
    const int rh = portrait_ ? 66 : 44;
    int y = a.y + 44;
    group(a.x, y, a.w, 4, rh);
    for (int i = 0; i < 4; i++, y += rh) {
      const int cy = portrait_ ? y + 15 : y + rh / 2;
      g_->fillCircle(a.x + 14, cy, 5, LC[i]);
      onCard(LB[i], a.x + 26, cy - label(LB[i]).h / 2, col::TEXT);
      char s[12];
      const bool off = isnan(*F[i]);
      if (off) snprintf(s, sizeof s, "--");
      else snprintf(s, sizeof s, "%.*f", INFO[m].dec, toDisp(m, *F[i]));
      if (portrait_) stepper(a.x + a.w - 8 - 180, y + 26, 38, 92, s, off, A_AL_ADJ, i * 2, i * 2 + 1, A_AL_TOGGLE, i);
      else stepper(a.x + a.w - 6 - 156, y, rh, 68, s, off, A_AL_ADJ, i * 2, i * 2 + 1, A_AL_TOGGLE, i);
    }
    y += 6;
    bigButton({(int16_t)a.x, (int16_t)y, 150, 36}, assets::L_AL_RESET, col::ACCENT, A_AL_RESET);
    labelAt(g_, unitLabel(m), a.x + 164, y + (36 - label(unitLabel(m)).h) / 2, col::MUTED, col::BG);
  }

  // ---- Vòng tua ----
  void setGauge(Area a) {
    using namespace draw;
    char s[8];
    int y = a.y;
    group(a.x, y, a.w, 2, 74);
    onCard(assets::L_GA_MAX, a.x + 12, y + 8, col::TEXT);
    snprintf(s, sizeof s, "%u", cfg.rpmMax);
    stepper(a.x + a.w - 8 - 184, y + 30, 38, 96, s, false, A_RPMMAX, -1, 1);
    onCard(assets::L_GA_RED, a.x + 12, y + 82, col::TEXT);
    snprintf(s, sizeof s, "%u", cfg.rpmRed);
    stepper(a.x + a.w - 8 - 184, y + 104, 38, 96, s, false, A_REDLINE, -1, 1);
    y += 156;
    card({(int16_t)a.x, (int16_t)y, (int16_t)a.w, 72});
    const int bx = a.x + 12, bw = a.w - 24, by = y + 12;
    const int rx = bx + (int)((long)bw * cfg.rpmRed / cfg.rpmMax);
    g_->fillRoundRect(bx, by, bw, 14, 7, col::BAD);
    g_->fillRoundRect(bx, by, rx - bx, 14, 7, col::ACCENT);
    onCard(assets::L_GA_NOTE_P, a.x + 12, y + 33, col::DIM);
  }

  // ---- Cảm biến (TPS) ----
  void setSensor(Area a) {
    using namespace draw;
    const bool live = !isnan(data_.tpsRaw);
    char s[12];
    int y = a.y;
    card({(int16_t)a.x, (int16_t)y, (int16_t)a.w, 112});
    onCard(assets::L_SN_TPS, a.x + 12, y + 8, col::TEXT);
    onCard(assets::L_SN_TPS_NOTE_P, a.x + 12, y + 34, col::DIM);
    onCard(assets::L_SN_NOW, a.x + 12, y + 86, col::MUTED);
    if (live) {
      snprintf(s, sizeof s, "%.2f", data_.tpsRaw);
      num(g_, assets::NUM_M, s, a.x + 84, y + 74, col::TEXT, col::CARD);
      onCard(assets::L_UNIT_V, a.x + 84 + numWidth(assets::NUM_M, s) + 6, y + 74 + assets::NUM_M.h - 16, col::MUTED);
    } else {
      mask(g_, home::V_NEEDECU, a.x + 84, y + 86, col::WARN, col::CARD);
    }
    const struct { uint16_t lbl; float v; Act act; } b[2] = {{assets::L_SN_CLOSED, cfg.tpsV0, A_TPS0}, {assets::L_SN_OPEN, cfg.tpsV1, A_TPS1}};
    for (int i = 0; i < 2; i++) {
      Rect r = {(int16_t)a.x, (int16_t)(y + 120 + i * 52), (int16_t)a.w, 46};
      card(r, live ? col::ACCENT : col::BORDER, 10);
      onCard(b[i].lbl, r.x + 12, r.y + (r.h - label(b[i].lbl).h) / 2, live ? col::TEXT : col::DIM);
      if (msgUntil_ && msgWhich_ == i + 1) {
        onCard(assets::L_SN_SAVED, r.x + r.w - 12 - label(assets::L_SN_SAVED).w, r.y + (r.h - label(assets::L_SN_SAVED).h) / 2, col::GOOD);
      } else {
        snprintf(s, sizeof s, "%.2f", b[i].v);
        numR(g_, assets::NUM_S, s, r.x + r.w - 28, r.y + (r.h - assets::NUM_S.h) / 2, col::TEXT, col::CARD);
        onCard(assets::L_UNIT_V, r.x + r.w - 23, r.y + (r.h - label(assets::L_UNIT_V).h) / 2, col::MUTED);
      }
      if (live) addHit(r, b[i].act);
    }
  }

  // ================================================================ Thiết bị & kết nối ================
  void drawNet() {
    static const uint16_t TL[NT_COUNT] = {assets::L_NT_T_LINKS, assets::L_NT_T_WIFI, assets::L_NT_T_PAIR, assets::L_NT_T_INFO, assets::L_ST_TAB};
    static const uint8_t IC[NT_COUNT] = {assets::I_PLUG, assets::I_WIFI, assets::I_QR, assets::I_INFO, assets::I_CHIP};
    // V1.1: chỉ còn một trang liên lạc: Bluetooth và USB (máy tính); DevLink luôn bật
    NavItem it[2];
    for (int i = 0; i < 2; i++) it[i] = {IC[i], &draw::label(TL[i]), nullptr, A_NTAB, i};
    const int sel = netTab_ == NT_WIFI ? 1 : 0;
    const Area a = drawShell(it, 2, sel, draw::label(TL[sel]), home::T_DEVICE);
    if (sel == 1) netWifi(a); else netLinks(a);
  }

  // hàng nút cuối trang: Hủy thay đổi · Áp dụng
  void netButtons(Area a) {
    using namespace draw;
    const int y = a.y + (portrait_ ? 312 : 230);
    const bool dirty = netDirty(), ok = dirty && netValid();
    linkButton({(int16_t)a.x, (int16_t)y, 110, 34}, assets::L_NT_REVERT, A_N_REVERT, 0, col::BORDER, dirty);
    Rect r = {(int16_t)(a.x + 118), (int16_t)y, (int16_t)(a.w - 118), 34};
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 10, ok ? col::ACCENT : col::CARD);
    g_->drawRoundRect(r.x, r.y, r.w, r.h, 10, ok ? col::ACCENT : col::BORDER);
    labelIn(g_, netNeedsReboot() ? assets::L_NT_APPLY : assets::L_NT_APPLY_NOW, r, ok ? col::ON_ACCENT : col::DIM, ok ? col::ACCENT : col::CARD);
    if (ok) addHit(r, A_N_APPLY);
  }

  void netLinks(Area a) {
    using namespace draw;
    const int rh = portrait_ ? 76 : 56;
    group(a.x, a.y, a.w, 3, rh);
    dDev_ = 1;   // DevLink luôn bật
    const uint16_t hint[4] = {
        assets::L_NT_H_BLE,
        (uint16_t)(dWifi_ == NWM_AP ? assets::L_NT_H_WAP : (dWifi_ == NWM_STA ? assets::L_NT_H_WSTA : assets::L_NT_H_WOFF)),
        (uint16_t)(dUsb_ == NUM_NET ? assets::L_NT_H_USBN : (dUsb_ == NUM_MIDI ? assets::L_NT_H_USBM : assets::L_NT_H_USBS)),
        assets::L_NT_H_DEV};
    static const uint8_t IC[4] = {assets::I_BLUETOOTH, assets::I_WIFI, assets::I_USB, assets::I_CHIP};
    for (int ii = 0; ii < 3; ii++) {
      const int i = ii;   // Bluetooth (0), WiFi (1, để DevLink), USB (2)
      const int y = a.y + ii * rh;
      iconAt(g_, IC[i], a.x + 10, y + 7, col::MUTED, col::CARD);
      if (i == 0) ascii(g_, assets::ASC_M, "Bluetooth", a.x + 38, y + 10, col::TEXT, col::CARD);
      else if (i == 1) ascii(g_, assets::ASC_M, "WiFi", a.x + 38, y + 10, col::TEXT, col::CARD);
      else onCard(i == 2 ? assets::L_NT_USB : assets::L_NT_DEV, a.x + 38, y + 9, col::TEXT);
      onCard(hint[i], a.x + 12, y + (portrait_ ? 30 : 36), col::DIM);
      // ô chọn: bản ngang nằm cuối dòng tên, bản dọc nằm dưới, rộng cả thẻ
      const int sw = (i == 1 || i == 2) ? 196 : 96;
      const Rect r = portrait_ ? Rect{(int16_t)(a.x + 10), (int16_t)(y + 46), (int16_t)(a.w - 20), 26}
                               : Rect{(int16_t)(a.x + a.w - 8 - sw), (int16_t)(y + 5), (int16_t)sw, 28};
      if (i == 1) {
        const SegOpt o[3] = {{assets::L_NT_OFF, nullptr}, {assets::L_NT_AP, nullptr}, {assets::L_NT_STA, nullptr}};
        segN(r, o, 3, dWifi_, A_N_WIFI);
      } else if (i == 2) {
        dUsb_ = NUM_SERIAL;   // USB chỉ để nối máy tính
        ascii(g_, assets::ASC_S, "PC", r.x + r.w - 30, r.y + 8, col::MUTED, col::CARD);
      } else {
        const SegOpt o[2] = {{assets::L_NT_OFF, nullptr}, {assets::L_NT_ON, nullptr}};
        segN(r, o, 2, i == 0 ? dBle_ : dDev_, i == 0 ? A_N_BLE : A_N_DEV);
      }
    }
    netButtons(a);
  }

  void netWifi(Area a) {
    using namespace draw;
    static const uint16_t SL[5] = {assets::L_NT_W_OFF, assets::L_NT_W_AP, assets::L_NT_W_CONN, assets::L_NT_W_OK, assets::L_NT_W_FAIL};
    const uint32_t SC[5] = {col::DIM, col::GOOD, col::WARN, col::GOOD, col::BAD};
    const uint8_t st = net_.wifiState < 5 ? net_.wifiState : 0;
    const int x = a.x, y = a.y;
    if (dWifi_ != NWM_STA) {
      g_->fillCircle(x + 8, y + 14, 6, SC[st]);
      labelAt(g_, SL[st], x + 22, y + 6, col::TEXT, col::BG);
      if (net_.wifiState == NWS_AP) {
        kvText(x, x + 130, y + 40, assets::L_NT_SSID, net_.name, col::TEXT);
        kvText(x, x + 130, y + 66, assets::L_NT_I_ADDR, net_.ip[0] ? net_.ip : "--", col::TEXT);
      }
      labelAt(g_, assets::L_NT_NEEDSTA_P, x, y + 104, col::MUTED, col::BG);
      netButtons(a);
      return;
    }
    labelAt(g_, assets::L_NT_SSID, x, y, col::MUTED, col::BG);
    { Rect r = {(int16_t)x, (int16_t)(y + 18), (int16_t)a.w, 36}; fieldBox(r, dSsidSet_ ? dSsid_ : net_.ssid, false, false); addHit(r, A_WF_SSID); }
    labelAt(g_, assets::L_NT_PASS, x, y + 64, col::MUTED, col::BG);
    { Rect r = {(int16_t)x, (int16_t)(y + 84), (int16_t)a.w, 36}; fieldBox(r, dPassSet_ ? dPass_ : "", true, !dPassSet_ && net_.passSet); addHit(r, A_WF_PASS); }
    g_->fillCircle(x + 8, y + 140, 6, SC[st]);
    labelAt(g_, SL[st], x + 22, y + 132, col::TEXT, col::BG);
    if (net_.wifiState == NWS_OK && net_.ip[0]) ascii(g_, assets::ASC_M, net_.ip, x + 180, y + 132, col::MUTED, col::BG);
    if (dPassSet_ && strlen(dPass_) < 8) labelAt(g_, assets::L_NT_PASSMIN, x, y + 166, col::BAD, col::BG);
    else labelAt(g_, assets::L_NT_IPHONE_P, x, y + 166, col::DIM, col::BG);
    netButtons(a);
  }

  // mã QR ghép nối
  void netPair(Area a) {
    using namespace draw;
    if (!net_.present || !net_.pairUrl[0]) { ascii(g_, assets::ASC_M, "--", a.x, a.y + 6, col::DIM, col::BG); return; }
    const bool hasWifi = net_.wifiQr[0] && net_.localUrl[0];
    const bool two = hasWifi || net_.localUrl[0];
    const int y = a.y + (portrait_ ? 14 : 8), mid = a.x + a.w / 2;
    char b[48];
    snprintf(b, sizeof b, "%s   %s", net_.name, net_.key);
    int nameY;
    if (two) {
      const int gap = (a.w - 256) / 3, x1 = a.x + gap, x2 = a.x + 2 * gap + 128;
      qrBox(hasWifi ? net_.wifiQr : net_.localUrl, x1, y, 128);
      qrBox(hasWifi ? net_.localUrl : net_.pairUrl, x2, y, 128);
      labelC(g_, hasWifi ? assets::L_NT_P_WIFI : assets::L_NT_P_SAME, x1 + 64, y + 138, col::MUTED, col::BG);
      labelC(g_, hasWifi ? assets::L_NT_P_LOCAL : assets::L_NT_P_BLE, x2 + 64, y + 138, col::MUTED, col::BG);
      nameY = y + 160;
    } else {
      qrBox(net_.pairUrl, mid - 64, y, 128);
      labelC(g_, assets::L_NT_P_TITLE, mid, y + 138, col::TEXT, col::BG);
      labelC(g_, assets::L_NT_P_BLE, mid, y + 158, col::MUTED, col::BG);
      nameY = y + 178;
    }
    if (pairConfirm_) {
      labelAt(g_, assets::L_NT_P_CONF_P, a.x + (a.w - label(assets::L_NT_P_CONF_P).w) / 2, two ? y + 180 : y + 176, col::WARN, col::BG);
    } else {
      asciiC(g_, assets::ASC_M, b, mid, nameY, col::TEXT, col::BG);
      labelC(g_, assets::L_NT_P_WARN_P, mid, nameY + 22, col::DIM, col::BG);
    }
    Rect r = {(int16_t)a.x, (int16_t)(a.y + (portrait_ ? 312 : 230)), (int16_t)a.w, 34};
    card(r, pairConfirm_ ? col::BAD : col::BORDER, 10);
    labelIn(g_, assets::L_NT_P_NEWKEY, r, pairConfirm_ ? col::BAD : col::TEXT, col::CARD);
    addHit(r, A_N_NEWKEY);
  }

  void tryButton(Rect r) {   // một chỗ duy nhất để xem thử giao diện bằng dữ liệu mô phỏng
    g_->fillSmoothRoundRect(r.x, r.y, r.w, r.h, 10, (uint32_t)col::ACCENT);
    draw::mask(g_, home::V_TRY, r.x + (r.w - home::V_TRY.w) / 2, r.y + (r.h - home::V_TRY.h) / 2, col::ON_ACCENT, col::ACCENT);
    addHit(r, A_DEMOGO);
  }
  void netAbout(Area a) {
    using namespace draw;
    if (resetAsk_) { resetConfirm(a); return; }   // hộp xác nhận hiện riêng, không đè lên thông tin
    const int rh = portrait_ ? 28 : 22, ch = 8 * rh + 12;
    card({(int16_t)a.x, (int16_t)a.y, (int16_t)a.w, (int16_t)ch});
    if (net_.present) {
      static const uint16_t L[8] = {assets::L_NT_I_NAME, assets::L_NT_I_ADDR, assets::L_NT_I_FW, assets::L_NT_I_RAM,
                                    assets::L_NT_I_RAMMIN, assets::L_NT_I_PSRAM, assets::L_NT_I_CLIENTS, assets::L_NT_I_UP};
      char v[8][40];
      snprintf(v[0], 40, "%s", net_.name);
      snprintf(v[1], 40, "%s", net_.ip[0] ? net_.ip : "--");
      snprintf(v[2], 40, "%s", net_.fw[0] ? net_.fw : "--");
      snprintf(v[3], 40, "%u KB", (unsigned)(net_.heap / 1024));
      snprintf(v[4], 40, "%u KB", (unsigned)(net_.heapMin / 1024));
      snprintf(v[5], 40, "%u / %u KB", (unsigned)(net_.psram / 1024), (unsigned)(net_.psramTotal / 1024));
      snprintf(v[6], 40, "%u", (unsigned)net_.clients);
      snprintf(v[7], 40, "%02lu:%02lu:%02lu", (unsigned long)(net_.uptime / 3600), (unsigned long)(net_.uptime / 60 % 60), (unsigned long)(net_.uptime % 60));
      for (int i = 0; i < 8; i++) {
        const int y = a.y + 8 + i * rh;
        onCard(L[i], a.x + 12, y + 1, col::MUTED);
        asciiR(g_, assets::ASC_M, v[i], a.x + a.w - 12, y, col::TEXT, col::CARD);
      }
    }
    int y = a.y + ch + 8;
    tryButton({(int16_t)a.x, (int16_t)y, (int16_t)a.w, 34});
    y += 40;
    const int bw = (a.w - 8) / 2;
    linkButton({(int16_t)a.x, (int16_t)y, (int16_t)bw, 34}, assets::L_TM_BTN, A_TERMS_OPEN, 0, col::BORDER, true);
    linkButton({(int16_t)(a.x + bw + 8), (int16_t)y, (int16_t)bw, 34}, assets::L_TM_RESET, A_RESET_ASK, 0, col::BAD, true);
  }
  void resetConfirm(Area a) {
    using namespace draw;
    Rect b = {(int16_t)(a.x + (a.w - 300) / 2), (int16_t)(a.y + 20), 300, 214};
    card(b, col::BAD, 13);
    addHit(b, A_NONE);
    onCard(assets::L_RS_TITLE, b.x + 16, b.y + 12, col::TEXT);
    static const uint16_t B[3] = {assets::L_RS_B1_P, assets::L_RS_B2_P, assets::L_RS_B3_P};
    int y = b.y + 42;
    for (int i = 0; i < 3; i++) { onCard(B[i], b.x + 16, y, col::MUTED); y += label(B[i]).h + 8; }
    pillBtn({(int16_t)(b.x + 16), (int16_t)(b.y + b.h - 50), 110, 36}, assets::L_BT_CANCEL, col::CARD_TOP, col::BORDER, col::TEXT, A_RESET_NO);
    pillBtn({(int16_t)(b.x + b.w - 16 - 140), (int16_t)(b.y + b.h - 50), 140, 36}, assets::L_RS_YES, col::BAD, col::BAD, col::ON_ACCENT, A_RESET_YES);
  }

  // ---------------------------------------------------------------- Lưu trữ ----------
  void stPager(int x1, int y, bool hasPrev, bool more) {
    smallBtn({(int16_t)(x1 - 74), (int16_t)y, 34, 26}, 0, "<", col::BORDER, A_ST_PG, -1, hasPrev);
    smallBtn({(int16_t)(x1 - 34), (int16_t)y, 34, 26}, 0, ">", col::BORDER, A_ST_PG, 1, more);
  }
  void netStore(Area a) {
    using namespace draw;
    if (!stv_.present || !stv_.ready) {
      labelAt(g_, stv_.present ? assets::L_ST_WAIT : assets::L_ST_NONE_HW, a.x, a.y + 8, col::MUTED, col::BG);
      return;
    }
    if (stVid_[0]) storeSessions(a); else storeHome(a);
    if (stConfirm_) storeConfirm(a);
  }
  void storeHome(Area a) {
    using namespace draw;
    const int x = a.x, y = a.y, w = a.w;
    char b[40], c[24], t[56];
    card({(int16_t)x, (int16_t)y, (int16_t)w, 86});
    if (stv_.saveFail) onCard(assets::L_ST_FAIL, x + 10, y + 7, col::BAD);
    else onCard(stv_.onSd ? assets::L_ST_SD : assets::L_ST_FLASH, x + 10, y + 7, col::TEXT);
    fmtGb(b, sizeof b, stv_.freeMb);
    fmtGb(c, sizeof c, stv_.totalMb);
    ascii(g_, assets::ASC_M, b, x + 10, y + 28, col::TEXT, col::CARD);
    int tx = x + 10 + asciiW(assets::ASC_M, b) + 5;
    onCard(assets::L_ST_FREE, tx, y + 29, col::MUTED);
    tx += label(assets::L_ST_FREE).w + 6;
    snprintf(t, sizeof t, "/ %s", c);
    ascii(g_, assets::ASC_M, t, tx, y + 28, col::MUTED, col::CARD);
    if (stv_.rec && !stv_.saveFail) {
      const int rx = x + w - 10 - label(assets::L_ST_REC).w;
      g_->fillCircle(rx - 9, y + 35, 4, col::BAD);
      onCard(assets::L_ST_REC, rx, y + 29, col::BAD);
    }
    tx = x + 10;
    snprintf(t, sizeof t, "%u", (unsigned)stv_.veh);
    ascii(g_, assets::ASC_M, t, tx, y + 52, col::TEXT, col::CARD);
    tx += asciiW(assets::ASC_M, t) + 5;
    onCard(assets::L_ST_VEH, tx, y + 57, col::MUTED);   // chữ "xe" không có nét cao: hạ cho thẳng chân
    tx += label(assets::L_ST_VEH).w + 14;
    snprintf(t, sizeof t, "%u", (unsigned)stv_.ses);
    ascii(g_, assets::ASC_M, t, tx, y + 52, col::TEXT, col::CARD);
    tx += asciiW(assets::ASC_M, t) + 5;
    onCard(assets::L_ST_SES, tx, y + 53, col::MUTED);
    smallBtn({(int16_t)(x + w - 86), (int16_t)(y + 49), 76, 24}, assets::L_ST_FMT, nullptr, col::BAD, A_ST_FMT, 0, !stv_.rec);
    const int bw = w - 20;
    const int pct = stv_.totalMb ? (int)((uint64_t)(stv_.totalMb - stv_.freeMb) * 100 / stv_.totalMb) : 0;
    g_->fillRoundRect(x + 10, y + 77, bw, 5, 2, col::TRACK);
    if (pct > 0) g_->fillRoundRect(x + 10, y + 77, bw * pct / 100 < 6 ? 6 : bw * pct / 100, 5, 2, pct > 90 ? col::BAD : (pct > 75 ? col::WARN : col::ACCENT));

    labelAt(g_, assets::L_ST_SIM, x, y + 99, col::TEXT, col::BG);
    { const SegOpt o[2] = {{assets::L_NT_OFF, nullptr}, {assets::L_NT_ON, nullptr}}; segN({(int16_t)(x + w - 116), (int16_t)(y + 92), 116, 28}, o, 2, stv_.recSim ? 1 : 0, A_ST_SIM); }

    labelAt(g_, assets::L_ST_VEHS, x, y + 131, col::MUTED, col::BG);
    stPager(x + w, y + 125, stVehSkip_ > 0, stv_.vehMore);
    if (!stv_.nVeh) { labelAt(g_, assets::L_ST_NOVEH_P, x, y + 164, col::DIM, col::BG); return; }
    for (int i = 0; i < stv_.nVeh; i++) {
      Rect r = {(int16_t)x, (int16_t)(y + 156 + i * 37), (int16_t)w, 34};
      card(r, col::BORDER, 11);
      const StoreVehRow& v = stv_.vrow[i];
      if (v.id[0] == '-') onCard(assets::L_ST_UNM, r.x + 10, r.y + (r.h - label(assets::L_ST_UNM).h) / 2, col::WARN);
      else ascii(g_, assets::ASC_M, v.name[0] ? v.name : v.id, r.x + 10, r.y + (r.h - assets::ASC_M.h) / 2, col::TEXT, col::CARD);
      snprintf(t, sizeof t, "%u", (unsigned)v.sessions);
      const int rx = r.x + r.w - 36 - (asciiW(assets::ASC_M, t) + 5 + label(assets::L_ST_SES).w);
      ascii(g_, assets::ASC_M, t, rx, r.y + (r.h - assets::ASC_M.h) / 2, col::TEXT, col::CARD);
      onCard(assets::L_ST_SES, rx + asciiW(assets::ASC_M, t) + 5, r.y + (r.h - label(assets::L_ST_SES).h) / 2, col::MUTED);
      iconAt(g_, assets::I_CHEV, r.x + r.w - 28, r.y + (r.h - 20) / 2, col::DIM, col::CARD);
      addHit(r, A_ST_OPEN, i);
    }
  }
  void storeSessions(Area a) {
    using namespace draw;
    const int x = a.x, y = a.y, w = a.w;
    smallBtn({(int16_t)x, (int16_t)y, 92, 26}, assets::L_ST_BACK, nullptr, col::BORDER, A_ST_BACK, 0);
    ascii(g_, assets::ASC_M, stVidName_[0] ? stVidName_ : stVid_, x + 100, y + 5, col::TEXT, col::BG);
    stPager(x + w, y, stSesSkip_ > 0, stv_.sesMore);
    if (stVid_[0] != '-') smallBtn({(int16_t)(x + w - 100), (int16_t)(y + 30), 100, 24}, assets::L_ST_DELVEH, nullptr, col::BAD, A_ST_DELVEH, 0, !stv_.rec);
    if (!stv_.nSes) { labelAt(g_, assets::L_ST_NOSES, x, y + 66, col::DIM, col::BG); return; }
    static const uint16_t RL[4] = {assets::L_ST_R_END, assets::L_ST_R_FAIL, assets::L_ST_R_LOST, assets::L_ST_R_CANC};
    for (int i = 0; i < stv_.nSes; i++) {
      const StoreSesRow& s = stv_.srow[i];
      Rect r = {(int16_t)x, (int16_t)(y + 58 + i * 52), (int16_t)w, 48};
      card(r, col::BORDER, 11);
      char t[24];
      snprintf(t, sizeof t, "#%lu", (unsigned long)s.seq);
      ascii(g_, assets::ASC_M, t, r.x + 10, r.y + 6, col::TEXT, col::CARD);
      int tx = r.x + 10 + asciiW(assets::ASC_M, t) + 8;
      const int lim = r.x + r.w - 142;
      if (s.pinned) { g_->fillCircle(tx, r.y + 6 + assets::ASC_M.h / 2, 3, col::ACCENT); tx += 10; }
      if (s.simulated && tx + label(assets::L_ST_SIMTAG).w <= lim) { onCard(assets::L_ST_SIMTAG, tx, r.y + 7, col::WARN); tx += label(assets::L_ST_SIMTAG).w + 8; }
      if (s.reduced && tx + label(assets::L_ST_REDTAG).w <= lim) onCard(assets::L_ST_REDTAG, tx, r.y + 7, col::DIM);
      const uint32_t rc = s.result == SR_ENDED ? col::GOOD : (s.result == SR_FAILED ? col::BAD : (s.result == SR_LOST ? col::WARN : col::MUTED));
      onCard(RL[s.result % 4], r.x + 10, r.y + 27, rc);
      fmtDur(t, sizeof t, s.durS);
      ascii(g_, assets::ASC_M, t, r.x + 10 + label(RL[s.result % 4]).w + 10, r.y + 26, col::MUTED, col::CARD);
      if (stVid_[0] != '-') smallBtn({(int16_t)(r.x + r.w - 136), (int16_t)(r.y + 10), 62, 28}, s.pinned ? assets::L_ST_UNPIN : assets::L_ST_PIN, nullptr, col::BORDER, A_ST_PIN, i);
      smallBtn({(int16_t)(r.x + r.w - 68), (int16_t)(r.y + 10), 60, 28}, assets::L_ST_DEL, nullptr, col::BAD, A_ST_DEL, i, !stv_.rec);
    }
  }
  void storeConfirm(Area a) {
    using namespace draw;
    nh_ = 0;   // chỉ còn hai nút của hộp xác nhận
    Rect b = {(int16_t)(a.x + (a.w - 300) / 2), (int16_t)(a.y + 40), 300, 160};
    card(b, col::BAD, 14);
    const uint16_t q = stConfirm_ == 4 ? assets::L_ST_SURE2_P : (stConfirm_ == 3 ? assets::L_ST_SURE3_P : assets::L_ST_SURE_P);
    labelC(g_, q, b.x + b.w / 2, b.y + 36, col::TEXT, col::CARD);
    pillBtn({(int16_t)(b.x + 16), (int16_t)(b.y + b.h - 52), 120, 36}, assets::L_BT_CANCEL, col::CARD_TOP, col::BORDER, col::TEXT, A_ST_NO);
    pillBtn({(int16_t)(b.x + b.w - 16 - 120), (int16_t)(b.y + b.h - 52), 120, 36}, stConfirm_ == 3 ? assets::L_ST_NEXT : assets::L_ST_DEL, col::BAD, col::BAD, col::ON_ACCENT, A_ST_YES);
  }
