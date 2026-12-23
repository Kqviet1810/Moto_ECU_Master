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
  // ---- trang chủ 2 tông màu (ht::TH[0] xanh ngọc, ht::TH[1] xanh dương; home_teal_assets.h do gen_home_teal.py sinh) ----
  // Ảnh nền JPEG đúng 480x240 do nhà thiết kế đưa (vẽ thẳng ra màn, không thu nhỏ, không ghép lớp). Code chỉ vẽ phần động:
  // chấm trạng thái, chữ trạng thái, bánh răng và 5 ô (màu ô là bảng theo hàng đo từ thiết kế).
  const ht::Theme& th() const { return ht::TH[col::tint ? 1 : 0]; }
  // tô hình chữ nhật bo góc với màu từng hàng lấy từ bảng prof[h]
  void tealGrad(int x, int y, int w, int h, int r, const uint32_t* prof, bool press = false) {
    for (int row = 0; row < h; row++) {
      int inset = 0;
      const int d = row < r ? r - row : (row >= h - r ? row - (h - r) + 1 : 0);
      if (d > 0) inset = (int)(r - sqrtf((float)(r * r - (d - 0.5f) * (d - 0.5f))) + 0.5f);
      uint32_t c = prof[row];
      if (press) c = draw::mix888(0xFFFFFFu, c, 0.12f);
      g_->drawFastHLine(x + inset, y + row, w - 2 * inset, c);
    }
  }
  // màu nền ô chính tại điểm (px,py) trong ô (rộng w, cao h): lưới 12 x 13 màu, nội suy song tuyến
  uint32_t tealGridAt(int px, int py, int w, int h) {
    using namespace draw;
    const int GX = 12, GY = 13;
    const uint32_t* G = th().grid;
    const float fy = py / (float)(h - 1) * (GY - 1), fx = px / (float)(w - 1) * (GX - 1);
    int j = (int)fy, i = (int)fx;
    if (j < 0) j = 0; if (j > GY - 2) j = GY - 2; if (i < 0) i = 0; if (i > GX - 2) i = GX - 2;
    float ty = fy - j, tx = fx - i;
    ty = ty < 0 ? 0 : (ty > 1 ? 1 : ty); tx = tx < 0 ? 0 : (tx > 1 ? 1 : tx);
    const uint32_t a = mix888(G[j * GX + i + 1], G[j * GX + i], tx);
    const uint32_t b = mix888(G[(j + 1) * GX + i + 1], G[(j + 1) * GX + i], tx);
    return mix888(b, a, ty);
  }
  void tealGrid(int x, int y, int w, int h, int r, bool press) {
    using namespace draw;
    for (int row = 0; row < h; row++) {
      int inset = 0;
      const int d = row < r ? r - row : (row >= h - r ? row - (h - r) + 1 : 0);
      if (d > 0) inset = (int)(r - sqrtf((float)(r * r - (d - 0.5f) * (d - 0.5f))) + 0.5f);
      for (int px = inset; px < w - inset; px += 4) {
        const int n = (w - inset - px < 4) ? (w - inset - px) : 4;
        uint32_t c = tealGridAt(px + n / 2, row, w, h);
        if (press) c = mix888(0xFFFFFFu, c, 0.12f);
        g_->drawFastHLine(x + px, y + row, n, c);
      }
    }
  }
  void tealTile(Rect r, int i) {
    static const Act ACT[5] = {A_M_READ, A_M_DTC, A_M_LIVE, A_SETTINGS, A_NET_OPEN};
    const bool down = (pressSlot_ == i), lit = false;   // không tô sáng ô nào, 5 ô đồng bộ
    const ht::Theme& T = th();
    tealGrad(r.x, r.y, r.w, r.h, 12, lit ? T.bordL : T.bordN, down);
    if (lit) tealGrid(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 11, down); else tealGrad(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 11, T.fillN, down);
    if (lit) g_->fillSmoothRoundRect(r.x + r.w / 2 - 17, r.y + r.h - 11, 34, 4, 2, T.misc[1]);
    addHit(r, ACT[i], i == 4 ? NT_INFO : 0);
  }
  // chữ/biểu tượng (mặt nạ trắng) trên ô thường: pha với đúng màu nền của từng hàng
  void tealItemG(const ht::Item& it, const uint32_t* prof, int ty, bool press) {
    using namespace draw;
    uint16_t* buf = pixBuf();
    for (int r = 0; r < it.m.h; r++) {
      int k = it.y + r - ty;
      k = k < 0 ? 0 : (k > 91 ? 91 : k);
      uint32_t bg = prof[k];
      if (press) bg = mix888(0xFFFFFFu, bg, 0.12f);
      for (int i = 0; i < it.m.w; i++) buf[i] = blend565(0xFFFFFF, bg, it.m.a[r * it.m.w + i]);
      g_->pushImage(it.x, it.y + r, it.m.w, 1, reinterpret_cast<const lgfx::rgb565_t*>(buf));
    }
  }
  // chữ/biểu tượng trên ô chính (nền hai chiều): pha theo từng điểm
  void tealItemLit(const ht::Item& it, bool press) {
    using namespace draw;
    uint16_t* buf = pixBuf();
    for (int r = 0; r < it.m.h; r++) {
      for (int i = 0; i < it.m.w; i++) {
        uint32_t bg = tealGridAt(it.x + i - 11, it.y + r - 204, 89, 92);
        if (press) bg = mix888(0xFFFFFFu, bg, 0.12f);
        buf[i] = blend565(0xFFFFFF, bg, it.m.a[r * it.m.w + i]);
      }
      g_->pushImage(it.x, it.y + r, it.m.w, 1, reinterpret_cast<const lgfx::rgb565_t*>(buf));
    }
  }
  void tealItem(const ht::Item& it, uint32_t fg, uint32_t bg) { draw::mask(g_, it.m, it.x, it.y, fg, bg); }
  // ảnh nền JPEG 480 x 240 đúng như thiết kế (núi, đường, logo ỐC, khẩu hiệu, khung viên thuốc + chữ OC); dưới đó là nền phẳng
  void tealScene() { g_->drawJpg(th().jpg, th().jpgLen, 0, 0); }
  void drawHomeTeal() {
    using namespace draw;
    const ht::Theme& T = th();
    nh_ = 0;
    g_->fillScreen(T.misc[3]);
    tealScene();
    if (pressSlot_ == -3) g_->drawRoundRect(10, 8, 460, 33, 16, T.misc[1]);      // bấm vào viên thuốc: viền nhấn
    {
      const uint8_t st = chipState();
      const uint32_t dot[7] = {T.misc[0], T.misc[0], 0xF5B83Du, 0xF5B83Du, 0xF0533Du, 0xF5B83Du, 0xF5B83Du};
      g_->fillSmoothCircle(32, 24, 4, dot[st]);
      if (st == 0) tealItem(ht::T_NOECU, 0xFFFFFFu, T.misc[2]);
      else {
        static const uint16_t L[7] = {assets::L_ST_LOST, assets::L_ST_OK, assets::L_ST_DEMO, assets::L_ST_WARN, assets::L_ST_ALARM, assets::L_ST_PROBE, assets::L_ST_CAND};
        const assets::Mask& m = label(L[st]);
        mask(g_, m, 50, 24 - m.h / 2, 0xFFFFFFu, T.misc[2]);
      }
    }
    tealItem(ht::I_GEAR, (pressSlot_ == -2) ? T.misc[1] : 0xFFFFFFu, T.misc[4]);
    addHit({10, 8, 150, 33}, A_LINK);
    addHit({418, 6, 60, 36}, A_SETTINGS);
    // năm ô, độ rộng khác nhau như thiết kế
    static const int16_t X[5] = {10, 106, 198, 288, 381}, W[5] = {91, 87, 85, 89, 89};
    for (int i = 0; i < 5; i++) tealTile({X[i], 203, W[i], 94}, i);
    static const ht::Item* const IT[5][2] = {{&ht::I_CHIP, &ht::T_READ}, {&ht::I_WARN, &ht::T_DTC}, {&ht::I_BARS, &ht::T_LIVE}, {&ht::I_SET, &ht::T_SET}, {&ht::I_NET, &ht::T_NET}};
    for (int i = 0; i < 5; i++) {
      const bool dn = (pressSlot_ == i);
      for (int k = 0; k < 2; k++)
        tealItemG(*IT[i][k], T.fillN, 204, dn);
    }
    if (nudgeVisible()) drawNudge();
    if (noticeVisible()) drawNotice();
    if (sheetVisible()) drawTermsSheet();
  }
  void drawHome() { drawHomeTeal(); }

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
