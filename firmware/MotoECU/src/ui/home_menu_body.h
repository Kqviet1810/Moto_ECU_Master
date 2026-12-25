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
  void homeTile(Rect r, int i) {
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
    addHit(r, ACT[i], i == 4 ? NT_INFO : 0);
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

  // ---- trang chủ kiểu sáng (Apple): ảnh nền JPEG đã có logo, bóng xe, bốn ô (cả chữ, biểu tượng) và chữ chân trang (home_light_assets.h,
  // do gen_home_light.py sinh). Code chỉ vẽ phần động (viên thuốc trạng thái, WiFi, Bluetooth, giờ) và lớp phủ khi nhấn ô. ----
  // Phủ màu c (độ mờ alpha 0..255) lên hình chữ nhật bo góc rad, pha thẳng lên điểm ảnh đang có; ringA: cộng thêm độ mờ ở viền mảnh sát mép.
  void tintRound(Rect r, int rad, uint32_t c, int alpha, int ringA) {
    uint16_t* buf = draw::pixBuf();
    const int cr = (c >> 16) & 255, cg = (c >> 8) & 255, cb = c & 255;
    for (int y = 0; y < r.h; y++) {
      g_->readRect(r.x, r.y + y, r.w, 1, reinterpret_cast<lgfx::rgb565_t*>(buf));
      for (int x = 0; x < r.w; x++) {
        const float dx = x < rad ? rad - x - 0.5f : (x >= r.w - rad ? x - (r.w - rad) + 0.5f : 0.f);
        const float dy = y < rad ? rad - y - 0.5f : (y >= r.h - rad ? y - (r.h - rad) + 0.5f : 0.f);
        float edge, cov = 1.f;
        if (dx > 0 && dy > 0) {   // góc bo: khoảng cách tới cung tròn
          edge = rad - sqrtf(dx * dx + dy * dy);
          cov = edge + 0.5f;
          if (cov <= 0) continue;
          if (cov > 1) cov = 1;
        } else {
          const int ex = x < r.w - 1 - x ? x : r.w - 1 - x, ey = y < r.h - 1 - y ? y : r.h - 1 - y;
          edge = (float)(ex < ey ? ex : ey);
        }
        const float a = (alpha + (edge < 1.5f ? ringA : 0)) * cov / 255.f;
        const uint16_t p = buf[x];
        const int pr = (p >> 11) & 31, pg = (p >> 5) & 63, pb = p & 31;
        const int R = pr << 3 | pr >> 2, G = pg << 2 | pg >> 4, B = pb << 3 | pb >> 2;
        const int r2 = (int)(R + (cr - R) * a + 0.5f), g2 = (int)(G + (cg - G) * a + 0.5f), b2 = (int)(B + (cb - B) * a + 0.5f);
        buf[x] = (uint16_t)(((r2 & 0xF8) << 8) | ((g2 & 0xFC) << 3) | (b2 >> 3));
      }
      g_->pushImage(r.x, r.y + y, r.w, 1, reinterpret_cast<const lgfx::rgb565_t*>(buf));
    }
  }
  void drawHomeLight() {
    using namespace draw;
    nh_ = 0;
    sceneJpg(hl::JPG, hl::JPG_LEN);
    const uint32_t INK = 0x1F2A44, SOFT = 0xB7BFCD;
    // viên thuốc trạng thái: rộng theo chữ
    {
      static const uint16_t L[7] = {assets::L_ST_LOST, assets::L_ST_OK, assets::L_ST_DEMO, assets::L_ST_WARN, assets::L_ST_ALARM, assets::L_ST_PROBE, assets::L_ST_CAND};
      static const uint32_t DOT[7] = {0x9AA3B2, 0x22C55E, 0xF59E0B, 0xF59E0B, 0xEF4444, 0xF59E0B, 0xF59E0B};
      const uint8_t st = chipState();
      const assets::Mask& m = label(L[st]);
      g_->fillSmoothRoundRect(14, 6, 24 + m.w + 12, 21, 10, (uint32_t)0xF4F7FA);
      g_->fillSmoothCircle(26, 16, 4, (uint32_t)DOT[st]);
      mask(g_, m, 38, 6 + (21 - m.h) / 2, INK, 0xF4F7FA);
      addHit({10, 3, (int16_t)(24 + m.w + 20), 28}, A_LINK);
    }
    const bool wf = net_.present && (net_.wifiState == NWS_OK || net_.wifiState == NWS_AP);
    iconAt(g_, assets::I_WIFI, 368, 6, wf ? INK : SOFT, 0xFFFFFF);
    iconAt(g_, assets::I_BLUETOOTH, 400, 6, (net_.present && net_.ble) ? INK : SOFT, 0xFFFFFF);
    addHit({358, 2, 38, 30}, A_NET_OPEN, NT_WIFI);
    addHit({396, 2, 34, 30}, A_NET_OPEN, NT_LINKS);
    drawClockR(466, 7, INK);
    // bốn ô: vùng chạm khớp ô trong ảnh; nhấn giữ thì phủ lớp màu xanh nhạt + viền mảnh
    static const int16_t X[4] = {17, 131, 245, 359};
    static const Act ACT[4] = {A_M_READ, A_M_DTC, A_M_LIVE, A_SETTINGS};
    for (int i = 0; i < 4; i++) {
      const Rect r = {X[i], 205, 104, 77};
      addHit(r, ACT[i]);
      if (pressSlot_ == i) tintRound(r, 16, 0x2A5FD0, 30, 70);
    }
    if (nudgeVisible()) drawNudge();
    if (noticeVisible()) drawNotice();
    if (sheetVisible()) drawTermsSheet();
  }
  void drawHome() { drawHomeLight(); }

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

    const Rect c = portrait_ ? Rect{8, 184, 304, 178} : Rect{8, 48, 300, 180};
    card(c);
    labelAt(g_, assets::L_HM_STEPS, c.x + 14, c.y + 12, col::MUTED, col::CARD);
    static const uint16_t S[3] = {assets::L_HM_S1, assets::L_HM_S2, assets::L_HM_S3};
    const int step = portrait_ ? 36 : 38, y0 = c.y + 48;
    g_->fillRect(c.x + 25, y0, 3, 2 * step, (uint32_t)col::TRACK);
    for (int i = 0; i < 3; i++) {
      int cy = y0 + i * step;
      g_->fillSmoothCircle(c.x + 26, cy, 11, (uint32_t)col::ACCENT);
      char d[2] = {(char)('1' + i), 0};
      asciiC(g_, assets::ASC_M, d, c.x + 26, cy - assets::ASC_M.h / 2, col::ON_ACCENT, col::ACCENT);
      const assets::Mask& m = label(S[i]);
      mask(g_, m, c.x + 46, cy - m.h / 2, col::TEXT, col::CARD);
    }
    labelAt(g_, assets::L_HM_SAFE, c.x + 14, c.y + c.h - 26, col::DIM, col::CARD);

    const int lx = portrait_ ? PW / 2 : 394, ly = portrait_ ? 40 : 58;
    const uint32_t lc[4] = {col::TEXT, col::ACCENT, col::SIL, col::MUTED};
    ocimg(g_, oc::GHOST, lx - oc::GHOST.w / 2, ly + 10, col::BG, 0.5f);   // logo ỐC mờ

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
