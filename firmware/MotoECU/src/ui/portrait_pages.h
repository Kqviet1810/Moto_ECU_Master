// portrait_pages.h - phần THÂN của class ui::App (được #include bên trong class ở ui.h; KHÔNG include ở nơi khác, nên không có #pragma once).
// Bản màn hình DỌC (320x480) của các trang còn lại: Kết nối ECU (5 tab), Thiết bị và kết nối (5 tab), chọn xe, điều khoản, đồng ý dữ liệu,
// bàn phím, hộp nhắc điều khoản, hộp xác nhận. Cùng dữ liệu và cùng hành động với bản ngang; chỉ khác bố cục.
// Đoạn chữ dài dùng nhãn *_P đã ngắt dòng sẵn (gen_ui_assets.py: PORTRAIT_WRAPS).

  // ---------------------------------------------------------------- Kết nối ECU (dọc) ----------
  void drawLinkP() {
    using namespace draw;
    linkDrawn_ = link_;
    nh_ = 0;
    g_->fillScreen(col::BG);
    drawBackBtn();
    addHit({0, 0, 124, 40}, A_BACK);
    labelC(g_, assets::L_LK_TITLE, 200, 8, col::TEXT, col::BG);
    g_->drawFastHLine(0, 35, PW, col::BORDER);
    static const uint16_t TL[LT_COUNT] = {assets::L_LK_T_OVER, assets::L_LK_T_TABLES,
                                        assets::L_LK_T_DTC, assets::L_LK_T_ANALYZE};
    int sum = 0;
    for (int i = 0; i < LT_COUNT; i++) sum += label(TL[i]).w;
    const int pad = (PW - 12 - sum) / LT_COUNT;
    int x = 6;
    for (int i = 0; i < LT_COUNT; i++) {
      Rect r = {(int16_t)x, 41, (int16_t)(label(TL[i]).w + pad), 30};
      bool on = (ltab_ == i);
      labelIn(g_, TL[i], r, on ? col::TEXT : col::MUTED, col::BG);
      if (on) g_->fillRect(r.x + 6, r.y + r.h - 1, r.w - 12, 2, col::ACCENT);
      addHit(r, A_LTAB, i);
      x += r.w;
    }
    g_->drawFastHLine(0, 73, PW, col::BORDER);
    switch (ltab_) {
      case LT_OVER: drawLinkOverviewP(); break;
      case LT_TABLES: drawLinkTablesP(); break;
      case LT_DTC: drawLinkDtcP(); break;
      case LT_ANALYZE: drawLinkAnalyzeP(); break;
      default: break;
    }
  }

  void drawLinkOverviewP() {
    using namespace draw;
    const LinkInfo& L = link_;
    const uint8_t st = L.present ? L.state : (uint8_t)LS_IDLE;
    static const uint16_t SL[5] = {assets::L_LS_IDLE, assets::L_LS_PROBING, assets::L_LS_CONN, assets::L_LS_LOST, assets::L_LS_FAILED};
    const uint32_t SC[5] = {col::DIM, col::WARN, col::GOOD, col::WARN, col::BAD};
    g_->fillCircle(20, 92, 6, SC[st]);
    labelAt(g_, SL[st], 34, 83, col::TEXT, col::BG);
    int ny = 106;   // dòng ghi chú dưới trạng thái (cao tùy nhãn)
    auto note = [&](uint16_t id, uint32_t c) { labelAt(g_, id, 8, ny, c, col::BG); ny += label(id).h + 4; };
    if (L.present && L.simulated) note(assets::L_LS_SIM, col::WARN);
    else if (st == LS_IDLE && cfg.demo) { mask(g_, home::V_TRYING, 8, ny, col::WARN, col::BG); ny += home::V_TRYING.h + 4; }
    else if (st == LS_CONNECTED && L.layoutId[0]) {
      if (L.nConfirmed > 0 && L.nCandidate == 0) note(assets::L_VD_VERIF, col::MUTED);
      else {
        g_->fillCircle(12, ny + 8, 3, col::WARN);
        labelAt(g_, L.nConfirmed > 0 ? assets::L_VD_MIXED : assets::L_VD_CONF, 22, ny, col::WARN, col::BG);
        ny += 22;
      }
    } else if (st == LS_CONNECTED && L.verdict == LV_NONE) note(assets::L_VD_NONE, col::BAD);
    else if (st == LS_FAILED || st == LS_LOST) {
      static const uint16_t FL[6] = {assets::L_FR_NORESP, assets::L_FR_STUCK, assets::L_FR_BUSY_P, assets::L_FR_NORESP,
                                    assets::L_FR_ABORT, assets::L_FR_BLOCK};
      note(FL[L.fail < 6 ? L.fail : 0], col::MUTED);
    }

    // giai đoạn: 2 cột (3 + 2)
    static const uint16_t GL[5] = {assets::L_SG_PRE, assets::L_SG_WAKE, assets::L_SG_ID, assets::L_SG_TBL, assets::L_SG_LAYOUT};
    const int y0 = 148;
    for (int i = 0; i < 5; i++) {
      int cx = (i < 3) ? 16 : 160, y = y0 + (i % 3) * 22, cy = y + 7;
      int stage = i + 1;
      enum { PEND, RUN, DONE, FAIL } k = PEND;
      if (st != LS_IDLE || L.stage != LG_NONE) {
        if (stage < L.stage) k = DONE;
        else if (stage == L.stage) k = (st == LS_PROBING) ? RUN : (st == LS_FAILED ? FAIL : DONE);
      }
      uint32_t tc = (k == PEND) ? col::DIM : col::TEXT;
      if (k == DONE) { g_->fillCircle(cx, cy, 6, col::GOOD); g_->drawLine(cx - 3, cy, cx - 1, cy + 2, col::ON_ACCENT); g_->drawLine(cx - 1, cy + 2, cx + 3, cy - 2, col::ON_ACCENT); }
      else if (k == RUN) { g_->drawCircle(cx, cy, 6, col::WARN); g_->fillCircle(cx, cy, 3, col::WARN); }
      else if (k == FAIL) { g_->fillCircle(cx, cy, 6, col::BAD); g_->drawLine(cx - 3, cy - 3, cx + 3, cy + 3, col::TEXT); g_->drawLine(cx - 3, cy + 3, cx + 3, cy - 3, col::TEXT); }
      else g_->drawCircle(cx, cy, 6, col::DIM);
      labelAt(g_, GL[i], cx + 16, y + (14 - label(GL[i]).h) / 2, tc, col::BG);
    }

    // tiến độ hoặc gợi ý khi dò không được
    const int py = 220;
    if (st == LS_FAILED) {
      static const uint16_t FH[3] = {assets::L_FH_1, assets::L_FH_2, assets::L_FH_3};
      for (int i = 0; i < 3; i++) {
        int yy = py + i * 17;
        g_->fillCircle(12, yy + 6, 2, col::WARN);
        labelAt(g_, FH[i], 22, yy, col::MUTED, col::BG);
      }
    } else {
      int bx = 8, bw = 304, by = py + 4;
      float f = 0;
      uint16_t lbl = 0;
      char s[16] = "";
      if (st == LS_PROBING) {
        if (L.stage == LG_TABLES && L.tblTotal) { f = (float)L.tblDone / L.tblTotal; lbl = assets::L_LK_T_TABLES; snprintf(s, sizeof s, "%u/%u", L.tblDone, L.tblTotal); }
        else if (L.stage <= LG_WAKE && L.attemptMax) { f = (float)L.attempt / L.attemptMax; lbl = assets::L_KV_ATTEMPT; snprintf(s, sizeof s, "%u/%u", L.attempt, L.attemptMax); }
        else f = 0.05f * L.stage;
      } else if (st == LS_CONNECTED) f = 1;
      f = f < 0 ? 0 : (f > 1 ? 1 : f);
      g_->fillRoundRect(bx, by, bw, 8, 4, col::TRACK);
      if (f > 0) g_->fillRoundRect(bx, by, (int)(bw * f) < 8 ? 8 : (int)(bw * f), 8, 4, st == LS_PROBING ? col::WARN : col::GOOD);
      if (lbl) {
        labelAt(g_, lbl, bx, by + 14, col::MUTED, col::BG);
        ascii(g_, assets::ASC_M, s, bx + label(lbl).w + 8, by + 13, col::TEXT, col::BG);
      }
    }

    // các giá trị
    const int LX = 8, VX = 108, RS = 19;
    int y = 280;
    char b[32];
    labelAt(g_, assets::L_KV_WAKE, LX, y + 1, col::MUTED, col::BG);
    if (L.wakeVariant == 0xFF) snprintf(b, sizeof b, "--");
    else snprintf(b, sizeof b, "%c  timing %u", 'A' + (L.wakeVariant % 3), (unsigned)L.timing + 1);
    ascii(g_, assets::ASC_M, b, VX, y, col::TEXT, col::BG);
    y += RS;
    labelAt(g_, assets::L_KV_ECHO, LX, y + 1, col::MUTED, col::BG);
    labelAt(g_, L.echo == 1 ? assets::L_V_YES : (L.echo == 2 ? assets::L_V_NO : assets::L_V_UNK), VX, y + 1, col::TEXT, col::BG);
    y += RS;
    labelAt(g_, assets::L_KV_ECM, LX, y + 1, col::MUTED, col::BG);
    if (L.ecmValid) {
      snprintf(b, sizeof b, "%02X %02X %02X %02X %02X", L.ecm[0], L.ecm[1], L.ecm[2], L.ecm[3], L.ecm[4]);
      ascii(g_, assets::ASC_M, b, VX, y, col::TEXT, col::BG);
      y += RS;
      if (L.ecmLabel[0]) ascii(g_, assets::ASC_M, L.ecmLabel, VX, y, col::MUTED, col::BG);
      else labelAt(g_, assets::L_V_NODB, VX, y + 1, col::MUTED, col::BG);
    } else {
      ascii(g_, assets::ASC_M, "--", VX, y, col::DIM, col::BG);
      y += RS;
    }
    y += RS;
    kvText(LX, VX, y, assets::L_KV_PROFILE, L.profileId[0] ? L.profileId : "--", L.profileId[0] ? col::TEXT : col::DIM);
    y += RS;
    kvText(LX, VX, y, assets::L_KV_LAYOUT, L.layoutId[0] ? L.layoutId : "--",
           L.layoutId[0] ? (L.verdict == LV_CONFIDENT ? col::TEXT : col::WARN) : col::DIM);
    y += RS;
    // khung nhận · nối lại · thời gian trên một dòng
    {
      int x = LX;
      snprintf(b, sizeof b, "%lu", (unsigned long)L.framesRx);
      labelAt(g_, assets::L_KV_FRAMES, x, y + 1, col::MUTED, col::BG); x += label(assets::L_KV_FRAMES).w + 5;
      ascii(g_, assets::ASC_M, b, x, y, col::TEXT, col::BG); x += asciiW(assets::ASC_M, b) + 14;
      snprintf(b, sizeof b, "%lu", (unsigned long)L.reconnects);
      labelAt(g_, assets::L_KV_RECON, x, y + 1, col::MUTED, col::BG); x += label(assets::L_KV_RECON).w + 5;
      ascii(g_, assets::ASC_M, b, x, y, col::TEXT, col::BG); x += asciiW(assets::ASC_M, b) + 14;
      snprintf(b, sizeof b, "%lu s", (unsigned long)L.elapsedSec);
      labelAt(g_, assets::L_KV_TIME, x, y + 1, col::MUTED, col::BG); x += label(assets::L_KV_TIME).w + 5;
      ascii(g_, assets::ASC_M, b, x, y, col::TEXT, col::BG);
    }

    // nút (hàng dưới cùng)
    const int by = 438;
    if (st == LS_PROBING) linkButton({8, (int16_t)by, 304, 34}, assets::L_BT_CANCEL, A_LCANCEL, 0, col::BAD, true);
    else if (st == LS_CONNECTED) {
      linkButton({8, (int16_t)by, 140, 34}, assets::L_BT_DISC, A_LDISC, 0, col::BAD, true);
      linkButton({156, (int16_t)by, 156, 34}, assets::L_BT_SHOWDATA, A_LSHOW, 0, col::ACCENT, true);
    } else {
      linkButton({8, (int16_t)by, 156, 34}, (st == LS_IDLE && !cfg.demo && L.stage == LG_NONE) || cfg.demo ? assets::L_BT_CONNECT : assets::L_BT_RECONNECT,
                 A_LCONNECT, 0, col::ACCENT, true);
      linkButton({172, (int16_t)by, 140, 34}, assets::L_BT_HOME, A_LHOME, 0, col::BORDER, true);
    }
  }




  void drawLinkAnalyzeP() {
    using namespace draw;
    const LinkInfo& L = link_;
    const bool live = (L.present && L.state == LS_CONNECTED);
    uint16_t sl = !live ? assets::L_AN_NEEDCONN : (L.calState == 1 ? assets::L_AN_CAPTURING : (L.calState == 2 ? assets::L_AN_DONE : assets::L_AN_IDLE));
    labelAt(g_, sl, 8, 82, L.calState == 1 ? col::WARN : col::TEXT, col::BG);
    if (L.calState != 0) {
      char s[16];
      snprintf(s, sizeof s, "%u", L.calFrames);
      int x = 312 - label(assets::L_AN_FRAMES).w;
      labelAt(g_, assets::L_AN_FRAMES, x, 84, col::MUTED, col::BG);
      asciiR(g_, assets::ASC_M, s, x - 6, 82, col::TEXT, col::BG);
      snprintf(s, sizeof s, "%lu s", (unsigned long)L.calSec);
      asciiR(g_, assets::ASC_M, s, x - 6 - asciiW(assets::ASC_M, s) - 18, 82, col::MUTED, col::BG);
    }
    labelAt(g_, assets::L_AN_HOWTO_P, 8, 106, col::MUTED, col::BG);

    // lưới byte d0..d23: 8 cột x 3 hàng
    const int CW = 36, CH = 40, GAP = 2;
    for (int i = 0; i < kLinkBytes; i++) {
      Rect r = {(int16_t)(8 + (i % 8) * (CW + GAP)), (int16_t)(176 + (i / 8) * (CH + GAP)), CW, CH};
      bool have = (i < L.nCal) && L.calState != 0;
      uint32_t bg = col::BG, edge = col::TRACK;
      char top[8], bot[8];
      snprintf(top, sizeof top, "d%d", i);
      bot[0] = 0;
      if (have) {
        const LinkByte& c = L.cal[i];
        edge = col::BORDER;
        switch (c.cls) {
          case LC_FOLLOWS: bg = mix888(col::GOOD, col::CARD, 0.38f); snprintf(bot, sizeof bot, "%+d", c.corr100); break;
          case LC_ANTI: bg = mix888(col::WARN, col::CARD, 0.38f); snprintf(bot, sizeof bot, "%+d", c.corr100); break;
          case LC_VARIES: bg = mix888(col::ACCENT, col::CARD, 0.32f); snprintf(bot, sizeof bot, "~"); break;
          default: bg = col::CARD; snprintf(bot, sizeof bot, "%02X", c.mn); break;
        }
      }
      g_->fillRoundRect(r.x, r.y, r.w, r.h, 9, bg);
      g_->drawRoundRect(r.x, r.y, r.w, r.h, 9, edge);
      asciiC(g_, assets::ASC_S, top, r.x + r.w / 2, r.y + 5, have ? col::MUTED : col::DIM, bg);
      if (bot[0]) asciiC(g_, assets::ASC_S, bot, r.x + r.w / 2, r.y + 22, col::TEXT, bg);
    }
    struct Lg { uint16_t lbl; uint32_t c; };
    const Lg G[4] = {{assets::L_CL_FOLLOW, mix888(col::GOOD, col::CARD, 0.38f)}, {assets::L_CL_ANTI, mix888(col::WARN, col::CARD, 0.38f)},
                     {assets::L_CL_CONST, col::CARD}, {assets::L_CL_VARY, mix888(col::ACCENT, col::CARD, 0.32f)}};
    for (int i = 0; i < 4; i++) {
      int x = 8 + (i % 2) * 150, y = 310 + (i / 2) * 20;
      g_->fillRoundRect(x, y + 1, 10, 10, 2, G[i].c);
      g_->drawRoundRect(x, y + 1, 10, 10, 2, col::BORDER);
      labelAt(g_, G[i].lbl, x + 15, y, col::MUTED, col::BG);
    }
    linkButton({8, 358, 136, 34}, L.calState == 1 ? assets::L_BT_STOP : assets::L_BT_START, A_LCAL, 0,
               L.calState == 1 ? col::WARN : col::ACCENT, live);
    linkButton({150, 358, 68, 34}, assets::L_BT_LOGSAVE, A_LLOGSAVE, 0, col::BORDER, true);
    linkButton({224, 358, 88, 34}, assets::L_BT_LOGDUMP, A_LLOGDUMP, 0, col::BORDER, true);
    if (toast_ != TOAST_NONE) {
      uint16_t tl = toast_ == TOAST_LOG_SAVED ? assets::L_LG_SAVED : (toast_ == TOAST_LOG_FAIL ? assets::L_LG_FAIL : assets::L_LG_SENT);
      labelAt(g_, tl, 8, 402, toast_ == TOAST_LOG_FAIL ? col::BAD : col::GOOD, col::BG);
    }
  }

  // ---------------------------------------------------------------- chọn xe (dọc) ----------

  // ---------------------------------------------------------------- thiết bị và kết nối (dọc) ----------











  // ---------------------------------------------------------------- điều khoản, đồng ý dữ liệu, hộp nhắc (dọc) ----------
  void drawTermsP() {
    using namespace draw;
    drawSubHeader(assets::L_TM_TITLE);
    static const uint16_t T[TERMS_N] = {assets::L_TM_T1, assets::L_TM_T2_P, assets::L_TM_T3_P, assets::L_TM_T4, assets::L_TM_T5,
                                        assets::L_TM_T6_P, assets::L_TM_T7, assets::L_TM_T8, assets::L_TM_T9_P};
    static const uint16_t B[TERMS_N] = {assets::L_TM_B1_P, assets::L_TM_B2_P, assets::L_TM_B3_P, assets::L_TM_B4_P, assets::L_TM_B5_P,
                                        assets::L_TM_B6_P, assets::L_TM_B7_P, assets::L_TM_B8_P, assets::L_TM_B9_P};
    if (termsPg_ >= TERMS_PAGES) termsPg_ = 0;
    if (termsPg_ > termsSeen_) termsSeen_ = termsPg_;
    for (int k = 0; k < TERMS_PER; k++) {
      int i = termsPg_ * TERMS_PER + k, y = 46 + k * 106;
      char n[4];
      snprintf(n, sizeof n, "%d", i + 1);
      g_->drawCircle(22, y + 12, 12, col::ACCENT);
      asciiC(g_, assets::ASC_M, n, 22, y + 12 - assets::ASC_M.h / 2, col::ACCENT, col::BG);
      labelAt(g_, T[i], 46, y, col::TEXT, col::BG);
      labelAt(g_, B[i], 46, y + label(T[i]).h + 6, col::MUTED, col::BG);
      if (k < TERMS_PER - 1) g_->drawFastHLine(8, y + 101, PW - 16, col::TRACK);
    }
    const bool all = termsSeen_ + 1 >= TERMS_PAGES;
    if (termsFirst_) {
      if (!all) labelAt(g_, assets::L_TM_SCROLL, 8, 394, col::WARN, col::BG);
      pillBtn({8, 412, 304, 32}, assets::L_TM_ACCEPT, all ? col::ACCENT : col::CARD, all ? col::ACCENT : col::BORDER,
              all ? col::ON_ACCENT : col::DIM, A_TERMS_OK, 0, all);
    }
    char p[8];
    snprintf(p, sizeof p, "%d/%d", termsPg_ + 1, TERMS_PAGES);
    asciiC(g_, assets::ASC_M, p, 200, 460 - assets::ASC_M.h / 2 + 1, col::MUTED, col::BG);
    smallBtn({238, 448, 34, 26}, 0, "<", col::BORDER, A_TERMS_PG, -1, termsPg_ > 0);
    smallBtn({278, 448, 34, 26}, 0, ">", col::BORDER, A_TERMS_PG, 1, termsPg_ + 1 < TERMS_PAGES);
  }

  void drawConsentP() {
    using namespace draw;
    drawSubHeader(assets::L_CS_TITLE);
    labelAt(g_, assets::L_CS_ONE_P, 14, 54, col::TEXT, col::BG);
    Rect mr = {8, 116, 304, 40};
    card(mr, col::BORDER, 12);
    labelAt(g_, assets::L_CS_MORE, mr.x + 16, mr.y + (mr.h - label(assets::L_CS_MORE).h) / 2, col::ACCENT, col::CARD);
    iconAt(g_, assets::I_CHEV, mr.x + mr.w - 32, mr.y + 10, col::MUTED, col::CARD);
    addHit(mr, A_CONSENT_MORE);
    Rect bx = {14, 176, 24, 24};
    g_->fillRoundRect(bx.x, bx.y, bx.w, bx.h, 8, consentTick_ ? col::ACCENT : col::TRACK);
    g_->drawRoundRect(bx.x, bx.y, bx.w, bx.h, 8, consentTick_ ? col::ACCENT : col::BORDER);
    if (consentTick_) iconAt(g_, assets::I_CHECK, bx.x + 2, bx.y + 2, col::ON_ACCENT, col::ACCENT);
    labelAt(g_, assets::L_CS_TICK, 48, bx.y + (bx.h - label(assets::L_CS_TICK).h) / 2, col::TEXT, col::BG);
    addHit({8, 172, 304, 32}, A_CONSENT_TICK);
    pillBtn({8, 216, 304, 40}, assets::L_CS_GO1, consentTick_ ? col::ACCENT : col::CARD, consentTick_ ? col::ACCENT : col::BORDER,
            consentTick_ ? col::ON_ACCENT : col::DIM, A_CONSENT_GO, 1, consentTick_);
    pillBtn({8, 264, 304, 38}, assets::L_CS_GO2, col::CARD, col::BORDER, col::TEXT, A_CONSENT_GO, 0);
    pillBtn({8, 310, 304, 38}, assets::L_NG_LATER, col::CARD, col::BORDER, col::TEXT, A_CONSENT_LATER);
    labelAt(g_, assets::L_CS_NOTE_P, 8, 360, col::DIM, col::BG);
    if (consentMore_) drawConsentDetailP();
  }
  void drawConsentDetailP() {
    using namespace draw;
    g_->fillRectAlpha(0, 0, PW, PH, 170, col::BG);
    addHit({0, 0, PW, PH}, A_NONE);
    Rect b = {10, 70, 300, 326};
    g_->fillRoundRect(b.x, b.y, b.w, b.h, 16, col::CARD_TOP);
    g_->drawRoundRect(b.x, b.y, b.w, b.h, 16, col::BORDER);
    labelAt(g_, assets::L_CS_D_TITLE, b.x + 18, b.y + 16, col::TEXT, col::CARD_TOP);
    static const uint16_t D[5] = {assets::L_CS_D1_P, assets::L_CS_D2_P, assets::L_CS_D3_P, assets::L_CS_D4_P, assets::L_CS_D5_P};
    int y = b.y + 48;
    for (int i = 0; i < 5; i++) { labelAt(g_, D[i], b.x + 18, y, col::MUTED, col::CARD_TOP); y += label(D[i]).h + 9; }
    pillBtn({(int16_t)(b.x + b.w - 16 - 110), (int16_t)(b.y + b.h - 14 - 36), 110, 36}, assets::L_CS_D_OK, col::ACCENT, col::ACCENT, col::ON_ACCENT, A_CONSENT_MORE_OK);
  }
  void drawTermsSheetP() {
    using namespace draw;
    g_->fillRectAlpha(0, 0, PW, PH, 170, col::BG);
    addHit({0, 0, PW, PH}, A_NONE);
    Rect b = {12, 150, 296, 176};
    g_->fillRoundRect(b.x, b.y, b.w, b.h, 16, col::CARD_TOP);
    g_->drawRoundRect(b.x, b.y, b.w, b.h, 16, col::BORDER);
    iconAt(g_, assets::I_INFO, b.x + 18, b.y + 18, col::ACCENT, col::CARD_TOP);
    labelAt(g_, assets::L_FR_TITLE, b.x + 50, b.y + 18, col::TEXT, col::CARD_TOP);
    labelAt(g_, assets::L_FR_TEXT_P, b.x + 18, b.y + 52, col::MUTED, col::CARD_TOP);
    pillBtn({(int16_t)(b.x + b.w - 16 - 170), (int16_t)(b.y + b.h - 16 - 38), 170, 38}, assets::L_FR_READ, col::ACCENT, col::ACCENT, col::ON_ACCENT, A_SHEET_READ);
  }

  // ---------------------------------------------------------------- bàn phím (dọc) ----------
  void drawKeysP() {
    using namespace draw;
    nh_ = 0;
    g_->fillScreen(col::BG);
    linkButton({6, 3, 78, 29}, assets::L_BT_CANCEL, A_BACK, 0, col::BORDER, true);
    linkButton({236, 3, 78, 29}, assets::L_BT_DONE, A_KEY_OK, 0, col::ACCENT, true);
    labelC(g_, kbTarget_ ? assets::L_KB_T_PASS : assets::L_KB_T_SSID, PW / 2, 8, col::TEXT, col::BG);
    g_->drawFastHLine(0, 35, PW, col::BORDER);
    Rect f = {8, 46, 304, 44};
    card(f, col::ACCENT, 11);
    char b[70];
    size_t n = strlen(kb_);
    if (kbTarget_ && !kbShow_) { memset(b, '*', n); b[n] = 0; }
    else snprintf(b, sizeof b, "%s", kb_);
    // chữ dài hơn ô thì chỉ hiện phần cuối (đang gõ ở cuối)
    const char* shown = b;
    const int room = f.w - 12 - (kbTarget_ ? 72 : 20);
    while (*shown && asciiW(assets::ASC_M, shown) > room) shown++;
    int tx = f.x + 12;
    ascii(g_, assets::ASC_M, shown, tx, f.y + (f.h - assets::ASC_M.h) / 2, col::TEXT, col::CARD);
    int cx = tx + asciiW(assets::ASC_M, shown) + 1;
    if (cx < f.x + f.w - 8) g_->fillRect(cx, f.y + 10, 2, f.h - 20, col::ACCENT);
    if (kbTarget_) {
      Rect e = {(int16_t)(f.x + f.w - 62), (int16_t)(f.y + 8), 56, 28};
      g_->fillRoundRect(e.x, e.y, e.w, e.h, 10, col::TRACK);
      labelIn(g_, kbShow_ ? assets::L_KB_HIDE : assets::L_KB_SHOW, e, col::MUTED, col::TRACK);
      addHit(e, A_KEY_SHOW);
    }
    // phím: nằm sát đáy cho dễ chạm bằng ngón cái
    const int KW = 28, GAP = 3, KH = 54;
    static const int ROWY[5] = {188, 246, 304, 362, 420};
    for (int row = 0; row < 3; row++) {
      const char* k = kbRow(kbLayer_, row);
      int cnt = (int)strlen(k);
      int x0 = (PW - (cnt * KW + (cnt - 1) * GAP)) / 2;
      for (int i = 0; i < cnt; i++) {
        char s[2] = {k[i], 0};
        keyBtn({(int16_t)(x0 + i * (KW + GAP)), (int16_t)ROWY[row], KW, KH}, s, 0xFF, false, A_KEY, (uint8_t)k[i]);
      }
    }
    {
      const char* k = kbRow(kbLayer_, 3);
      int cnt = (int)strlen(k);
      const int SW = 42;
      int total = SW + GAP + cnt * KW + (cnt - 1) * GAP + GAP + SW;
      int x = (PW - total) / 2;
      keyBtn({(int16_t)x, (int16_t)ROWY[3], SW, KH}, "", assets::I_SHIFT, true, A_KEY_SHIFT, 0);
      x += SW + GAP;
      for (int i = 0; i < cnt; i++) {
        char s[2] = {k[i], 0};
        keyBtn({(int16_t)x, (int16_t)ROWY[3], KW, KH}, s, 0xFF, false, A_KEY, (uint8_t)k[i]);
        x += KW + GAP;
      }
      keyBtn({(int16_t)x, (int16_t)ROWY[3], SW, KH}, "", assets::I_BACKSPACE, true, A_KEY_BS, 0);
    }
    keyBtn({6, (int16_t)ROWY[4], 58, KH}, kbLayer_ == 2 ? "abc" : "?123", 0xFF, true, A_KEY_SYM, 0);
    {
      Rect sp = {68, (int16_t)ROWY[4], 158, KH};
      g_->fillRoundRect(sp.x, sp.y, sp.w, sp.h, 11, col::TRACK);
      labelIn(g_, assets::L_KB_SPACE, sp, col::DIM, col::TRACK);
      addHit(sp, A_KEY, ' ');
    }
    keyBtn({230, (int16_t)ROWY[4], 40, KH}, ".", 0xFF, false, A_KEY, '.');
    keyBtn({274, (int16_t)ROWY[4], 40, KH}, "-", 0xFF, false, A_KEY, '-');
  }

  void drawRebootP() {
    using namespace draw;
    g_->fillScreen(col::BG);
    iconAt(g_, assets::I_GEAR, PW / 2 - 10, 190, col::MUTED, col::BG);
    labelC(g_, assets::L_NT_REBOOT, PW / 2, 224, col::TEXT, col::BG);
    labelC(g_, assets::L_NT_NOTE, PW / 2, 254, col::DIM, col::BG);
  }
