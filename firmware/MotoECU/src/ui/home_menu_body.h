// home_menu_body.h - phần THÂN của class ui::App (include trong ui.h): màn hình chính (logo + 5 ô), trang "Đọc ECU" và nút chức năng.
// Thanh tiêu đề dùng chung với màn số liệu; home_assets.h chỉ chứa logo, đầu xe, biểu tượng và chữ.

  // đầu xe, tâm ngang tại cx. Giao diện tối: cộng phần sáng lên nền. Giao diện sáng: thân xe thành nét xám (lấy theo kênh đỏ nên
  // quầng sáng xanh quanh đèn tự mất), chỉ riêng lõi đèn giữ màu xanh thương hiệu.
  void drawBike(bool small, int cx, int y) {
    const home::Pic& p = small ? home::BIKE_S : home::BIKE;
    drawPic(p, cx - p.w / 2, y);
  }
  // ảnh 256 màu lấy từ bản thiết kế (p.w <= 480)
  void drawPic(const home::Pic& p, int x, int y) {
    using namespace draw;
    static uint16_t lut[256];
    const uint32_t bg = col::BG;
    for (int i = 0; i < 256; i++) {
      const uint32_t c = p.pal[i];
      const int r = (c >> 16) & 255, gg = (c >> 8) & 255, b = c & 255;
      if (!col::isLight) {
        const int R = (int)((bg >> 16) & 255) + r, G = (int)((bg >> 8) & 255) + gg, B = (int)(bg & 255) + b;
        lut[i] = to565(((uint32_t)(R > 255 ? 255 : R) << 16) | ((uint32_t)(G > 255 ? 255 : G) << 8) | (uint32_t)(B > 255 ? 255 : B));
      } else {
        float lamp = (b - 175) / 60.0f;          // lõi đèn: rất sáng và ngả xanh
        if (b - r < 50) lamp = 0;
        const uint32_t ink = mix888(col::MUTED, bg, (r - 3) / 62.0f);
        lut[i] = to565(mix888(col::ACCENT, ink, lamp));
      }
    }
    uint8_t* unz = unzBuf();
    uint16_t* buf = pixBuf();
    for (int k = 0; k < p.nb; k++) {
      const brand::Band& bd = p.b[k];
      if (inf::inflateRaw(bd.a, bd.z, unz, UNZ_BYTES) != (int)p.w * bd.h) continue;
      for (int row = 0; row < bd.h; row++) {
        for (int i = 0; i < p.w; i++) buf[i] = lut[unz[row * p.w + i]];
        g_->pushImage(x, y + bd.y + row, p.w, 1, reinterpret_cast<const lgfx::rgb565_t*>(buf));
      }
    }
  }
  void homeTile(Rect r, int i, bool hit = true) {
    using namespace draw;
    static const assets::Mask* const ICO[5] = {&home::IC_ECU, &home::IC_DTC, &home::IC_LIVE, &home::IC_SET, &home::IC_DEV};
    static const assets::Mask* const TXT[5] = {&home::T_READ, &home::T_DTC, nullptr, &home::T_SET, nullptr};
    static const Act ACT[5] = {A_M_READ, A_M_DTC, A_M_LIVE, A_SETTINGS, A_NET_OPEN};
    const bool down = (pressSlot_ == i), lit = down || (i == 0 && pressSlot_ < 0);   // ô chính luôn có viền nhấn; nhấn thì thêm quầng
    const uint32_t fill = down ? col::CARD_PRESS : col::CARD;
    if (lit)
      for (int k = 3; k >= 1; k--)
        g_->fillSmoothRoundRect(r.x - k, r.y - k, r.w + 2 * k, r.h + 2 * k, 10 + k, mix888(col::ACCENT, col::BG, 0.16f * (4 - k)));
    g_->fillSmoothRoundRect(r.x, r.y, r.w, r.h, 10, (uint32_t)(lit ? col::ACCENT : col::BORDER));
    g_->fillSmoothRoundRect(r.x + 1 + lit, r.y + 1 + lit, r.w - 2 - 2 * lit, r.h - 2 - 2 * lit, 9 - lit, fill);
    const int cx = r.x + r.w / 2, ty = r.y + r.h - 50;
    mask(g_, *ICO[i], cx - ICO[i]->w / 2, r.y + (ty - r.y - ICO[i]->h) / 2 + 3, col::TEXT, fill);
    if (i == 2) {
      mask(g_, home::T_LIVE1, cx - home::T_LIVE1.w / 2, ty, col::TEXT, fill);
      mask(g_, home::T_LIVE2, cx - home::T_LIVE2.w / 2, ty + 14, col::TEXT, fill);
    } else if (i == 4) {
      mask(g_, home::T_INFO1, cx - home::T_INFO1.w / 2, ty, col::TEXT, fill);
      mask(g_, home::T_INFO2, cx - home::T_INFO2.w / 2, ty + 14, col::TEXT, fill);
    } else {
      mask(g_, *TXT[i], cx - TXT[i]->w / 2, ty + 7, col::TEXT, fill);
    }
    g_->fillSmoothRoundRect(cx - 19, r.y + r.h - 11, 38, 4, 2, (uint32_t)(lit ? col::ACCENT : col::BORDER));
    if (hit) addHit(r, ACT[i], i == 4 ? NT_INFO : 0);
  }
  // vị trí 4 ô ở màn hình chính (ngang: một hàng; dọc: lưới 2x2)
  Rect homeTileRect(int i) const {
    if (portrait_) return {(int16_t)(12 + (i % 2) * 150), (int16_t)(208 + (i / 2) * 124), 146, 116};
    return {(int16_t)(14 + i * 116), 166, 108, 134};
  }
  // chỉ vẽ lại bốn ô (khi nhấn/nhả/kéo ra ngoài): không giải nén lại logo, đầu xe, và chỉ đẩy vùng hàng ô ra panel
  void drawHomeTiles() {
    using namespace draw;
    for (int i = 0; i < 4; i++) {
      const Rect r = homeTileRect(i);
      const Rect z = {(int16_t)(r.x - 4), (int16_t)(r.y - 4), (int16_t)(r.w + 8), (int16_t)(r.h + 8)};   // gồm cả quầng sáng quanh ô chính
      g_->fillRect(z.x, z.y, z.w, z.h, (uint32_t)col::BG);
      homeTile(r, i, false);
      addDirty(z);
    }
  }
  // nhấn/nhả ô: vẽ lại bốn ô; nếu đang có hộp nhắc nổi lên trên màn hình thì vẽ lại cả trang cho đúng lớp
  void homeTilesChanged() {
    if (sheetVisible() || nudgeVisible() || noticeVisible()) needFull_ = true; else tilesDirty_ = true;
  }

  void homeTagline(int cx, int y) {
    using namespace draw;
    const assets::Mask& m = home::T_TAG;
    mask(g_, m, cx - m.w / 2, y, col::MUTED, col::BG);
    int gap = m.w / 2 + 8, len = curW() / 2 - gap - 12;
    if (len > 8) {
      g_->drawFastHLine(cx - gap - len, y + 7, len, (uint32_t)col::BORDER);
      g_->drawFastHLine(cx + gap, y + 7, len, (uint32_t)col::BORDER);
    }
  }
  void drawHome() {
    using namespace draw;
    nh_ = 0;
    g_->fillScreen((uint32_t)col::BG);
    if (portrait_) ocimg(g_, oc::HOME, (PW - oc::HOME.w) / 2, 70, col::BG);
    else {
      // đầu xe mờ tan dần ở mép (nền trùng nền màn hình), logo ốc lớn, khẩu hiệu giữa hai vạch mảnh
      ocimg(g_, oc::BIKEG, SCR_W - oc::BIKEG.w, 38, col::BG);
      const int lx = 60;
      ocimg(g_, oc::LOGOL, lx, 40, col::BG);
      const assets::Mask& tg = home::T_TAG;
      const int tcx = lx + oc::LOGOL.w / 2, ty = 144;
      mask(g_, tg, tcx - tg.w / 2, ty, col::MUTED, col::BG);
      const int gap = tg.w / 2 + 10, len = 26;
      g_->drawFastHLine(tcx - gap - len, ty + 7, len, (uint32_t)col::BORDER);
      g_->drawFastHLine(tcx + gap, ty + 7, len, (uint32_t)col::BORDER);
    }
    // V1.1.1: bốn ô — Đọc ECU (chính), Chẩn đoán lỗi, Dữ liệu thời gian thực, Cài đặt (bỏ ô Thiết bị & kết nối: vào Cài đặt → Kết nối).
    // Ngang: một hàng bốn ô; dọc: lưới 2x2.
    for (int i = 0; i < 4; i++) homeTile(homeTileRect(i), i);
    drawHeaderDash();   // vẽ sau cùng: đầu xe không lấn lên thanh tiêu đề
    addHit(chipHit(), A_LINK);
    if (nudgeVisible()) { if (portrait_) drawNudgeP(); else drawNudge(); }
    if (noticeVisible() && !portrait_) drawNotice();
    if (sheetVisible()) { if (portrait_) drawTermsSheetP(); else drawTermsSheet(); }
  }

  // trang "Đọc ECU": ba bước chuẩn bị và nút bắt đầu; dòng xe do máy tự nhận diện
  void drawRead() {
    using namespace draw;
    nh_ = 0;
    g_->fillScreen((uint32_t)col::BG);
    drawBackBtn();
    addHit({0, 0, 124, 40}, A_BACK);
    mask(g_, home::TITLE_READ, (curW() - home::TITLE_READ.w) / 2, 18 - home::TITLE_READ.h / 2, col::TEXT, col::BG);
    if (!portrait_) drawClockR(470, 10, col::MUTED);
    g_->drawFastHLine(0, 35, curW(), (uint32_t)col::BORDER);

    const Rect c = portrait_ ? Rect{8, 184, 304, 178} : Rect{8, 48, 250, 180};   // ngang: thẻ hẹp lại để nhường chỗ cho logo to
    card(c);
    labelAt(g_, assets::L_HM_STEPS, c.x + 14, c.y + 12, col::MUTED, col::CARD);
    static const uint16_t S[3] = {assets::L_HM_S1, assets::L_HM_S2, assets::L_HM_S3};
    const int step = portrait_ ? 36 : 38, y0 = c.y + 48;
    const int dx = portrait_ ? 26 : 21, tx = portrait_ ? 46 : 38;   // cột số bước và cột chữ (ngang: sát trái hơn cho vừa thẻ hẹp)
    g_->fillRect(c.x + dx - 1, y0, 3, 2 * step, (uint32_t)col::TRACK);
    for (int i = 0; i < 3; i++) {
      int cy = y0 + i * step;
      g_->fillSmoothCircle(c.x + dx, cy, portrait_ ? 11 : 10, (uint32_t)col::ACCENT);
      char d[2] = {(char)('1' + i), 0};
      asciiC(g_, assets::ASC_M, d, c.x + dx, cy - assets::ASC_M.h / 2, col::ON_ACCENT, col::ACCENT);
      const assets::Mask& m = label(S[i]);
      mask(g_, m, c.x + tx, cy - m.h / 2, col::TEXT, col::CARD);
    }
    labelAt(g_, assets::L_HM_SAFE, c.x + 14, c.y + c.h - 26, col::DIM, col::CARD);

    // logo ỐC rõ nét, cỡ lớn: ngang nằm bên phải thẻ (căn giữa dọc giữa tiêu đề và nút), dọc nằm giữa phía trên thẻ
    if (portrait_) ocimg(g_, oc::READ, (PW - oc::READ.w) / 2, 44 + (140 - oc::READ.h) / 2, col::BG);
    else ocimg(g_, oc::READ, curW() - oc::READ.w - 2, 40 + (196 - oc::READ.h) / 2, col::BG);

    const Rect b = portrait_ ? Rect{8, 372, 304, 72} : Rect{8, 242, 464, 68};
    g_->fillSmoothRoundRect(b.x, b.y, b.w, b.h, 14, (uint32_t)col::ACCENT);
    const assets::Mask& m = label(assets::L_HM_START);
    int x0 = b.x + (b.w - (30 + m.w)) / 2;
    iconAt(g_, assets::I_PLAY, x0, b.y + (b.h - 20) / 2, col::ON_ACCENT, col::ACCENT);
    mask(g_, m, x0 + 30, b.y + (b.h - m.h) / 2, col::ON_ACCENT, col::ACCENT);
    addHit(b, A_START);
  }

  // ---- nút chức năng (SW1). Bấm nhanh = việc chính của trang đang mở; giữ = về màn hình chính (ở màn chính: mã QR ghép nối) ----
  void doAct(Act a, int arg, uint32_t now) {
    Hit h = {{0, 0, 0, 0}, (uint8_t)a, (int16_t)arg};
    act(h, 0, now);
  }
  void funcButton(bool longPress, uint32_t now) {
    nowMs_ = now;
    homeIdleMs_ = now;
    if (rebooting_) return;
    if (page_ == P_SPLASH) { sp_ = 0; gotoPage(P_HOME); return; }
    pressSlot_ = -1;
    phv_ = false;
    const bool linked = link_.present && link_.state == LS_CONNECTED;
    if (longPress) {
      if (page_ != P_HOME) doAct(A_HOMEGO, 0, now);
      else if (termsOk()) doAct(A_NET_OPEN, NT_PAIR, now);
      return;
    }
    switch (page_) {
      case P_HOME:
        if (sheetVisible()) doAct(A_SHEET_READ, 0, now);
        else if (nudgeVisible()) doAct(A_NUDGE_LATER, 0, now);
        else if (noticeVisible()) doAct(A_NTC_LATER, 0, now);
        else doAct(A_M_READ, 0, now);
        break;
      case P_READ: doAct(A_START, 0, now); break;
      case P_LINK:
        if (dtcSel_ >= 0) doAct(A_DTC_CLOSE, 0, now);
        else if (cfg.demo) navBack();
        else if (link_.present && link_.state == LS_PROBING) doAct(A_LCANCEL, 0, now);
        else if (!linked) doAct(A_LCONNECT, 0, now);
        else if (ltab_ == LT_DTC) doAct(A_LREAD, 0, now);
        else doAct(A_LSHOW, 0, now);
        break;
      case P_DASH: doAct(A_LINK, 0, now); break;   // sang trang Kết nối ECU
      case P_DETAIL:
        detailMetric_ = (uint8_t)((detailMetric_ + 1) % M_COUNT);
        needFull_ = true;
        break;
      case P_TERMS:   // chỉ lật trang; đồng ý điều khoản vẫn phải chạm
        if (termsPg_ + 1 < TERMS_PAGES) doAct(A_TERMS_PG, 1, now); else navBack();
        break;
      default: navBack(); break;
    }
  }
