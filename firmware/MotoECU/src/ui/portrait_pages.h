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
    static const uint16_t TL[LT_COUNT] = {assets::L_LK_T_OVER, assets::L_LK_T_TABLES, assets::L_LK_T_LAYOUT,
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
      case LT_LAYOUT: drawLinkLayoutP(); break;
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
    else if (st == LS_IDLE && cfg.demo) note(assets::L_LS_DEMO_P, col::WARN);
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

  void drawLinkTablesP() {
    using namespace draw;
    const LinkInfo& L = link_;
    struct Cn { uint16_t lbl; uint16_t n; uint32_t c; };
    const Cn C[4] = {{assets::L_TB_DATA, L.nData, col::GOOD}, {assets::L_TB_EMPTY, L.nEmpty, col::MUTED},
                     {assets::L_TB_SILENT, L.nSilent, col::WARN}, {assets::L_TB_BAD, L.nBad, col::BAD}};
    for (int i = 0; i < 4; i++) {
      Rect r = {(int16_t)(8 + (i % 2) * 154), (int16_t)(82 + (i / 2) * 52), 150, 46};
      g_->fillRoundRect(r.x, r.y, r.w, r.h, 11, col::CARD);
      g_->drawRoundRect(r.x, r.y, r.w, r.h, 11, col::BORDER);
      g_->fillCircle(r.x + 12, r.y + 12, 4, C[i].c);
      labelAt(g_, C[i].lbl, r.x + 22, r.y + 6, col::MUTED, col::CARD);
      char s[8];
      snprintf(s, sizeof s, "%u", C[i].n);
      num(g_, assets::NUM_S, s, r.x + 12, r.y + 22, col::TEXT, col::CARD);
    }
    labelAt(g_, assets::L_TB_LIST, 8, 188, col::MUTED, col::BG);
    if (L.nList == 0) {
      labelC(g_, assets::L_TB_NONE, PW / 2, 240, col::DIM, col::BG);
    } else {
      const int per = 20;
      int shown = L.nList < per ? L.nList : per;
      for (int i = 0; i < shown; i++) {
        Rect r = {(int16_t)(8 + (i % 4) * 77), (int16_t)(208 + (i / 4) * 28), 73, 24};
        bool prim = (L.listId[i] == L.primaryTable) && L.primaryTable != 0;
        g_->fillRoundRect(r.x, r.y, r.w, r.h, 10, col::CARD);
        g_->drawRoundRect(r.x, r.y, r.w, r.h, 10, prim ? col::ACCENT : col::BORDER);
        char s[12];
        snprintf(s, sizeof s, "%02X : %u", L.listId[i], L.listLen[i]);
        asciiC(g_, assets::ASC_M, s, r.x + r.w / 2, r.y + (r.h - assets::ASC_M.h) / 2, col::TEXT, col::CARD);
      }
      if (L.nData > shown) {
        char s[12];
        snprintf(s, sizeof s, "+%u", L.nData - shown);
        asciiR(g_, assets::ASC_M, s, 312, 188, col::MUTED, col::BG);
      }
    }
    int y = 362;
    g_->drawFastHLine(8, y - 6, PW - 16, col::TRACK);
    labelAt(g_, assets::L_YR_HINT, 8, y + (32 - label(assets::L_YR_HINT).h) / 2, col::TEXT, col::BG);
    {
      char s[8];
      if (cfg.hintYear == 0) snprintf(s, sizeof s, "Auto"); else snprintf(s, sizeof s, "%u", cfg.hintYear);
      btnSquare({170, (int16_t)(y + 2), 34, 28}, false, A_YEAR, -1);
      asciiBox({208, (int16_t)(y + 2), 64, 28}, s, cfg.hintYear == 0);
      btnSquare({276, (int16_t)(y + 2), 34, 28}, true, A_YEAR, 1);
    }
    y += 42;
    labelAt(g_, assets::L_TB_TECH, 8, y + (26 - label(assets::L_TB_TECH).h) / 2, col::TEXT, col::BG);
    toggleSwitch(252, y, cfg.techMode);
    addHit({240, (int16_t)(y - 4), 72, 34}, A_TECH);
    labelAt(g_, assets::L_TB_TECHNOTE_P, 8, y + 34, col::DIM, col::BG);
  }

  void drawLinkLayoutP() {
    using namespace draw;
    const LinkInfo& L = link_;
    const bool have = L.nRank > 0;
    uint16_t vl = assets::L_VD_WAIT, nt = 0;
    uint32_t vc = col::DIM;
    if (have) {
      if (L.verdict == LV_CONFIDENT && L.nConfirmed > 0 && L.nCandidate == 0) { vl = assets::L_VD_VERIF; nt = assets::L_VD_NOTE_VERIF_P; vc = col::GOOD; }
      else if (L.verdict == LV_CONFIDENT && L.nConfirmed > 0) { vl = assets::L_VD_MIXED; nt = assets::L_VD_NOTE_MIXED_P; vc = col::WARN; }
      else if (L.verdict == LV_CONFIDENT) { vl = assets::L_VD_CONF; nt = assets::L_VD_NOTE_CONF_P; vc = col::WARN; }
      else if (L.verdict == LV_AMBIGUOUS) { vl = assets::L_VD_AMB_P; nt = assets::L_VD_NOTE_AMB_P; vc = col::WARN; }
      else { vl = assets::L_VD_NONE; nt = assets::L_VD_NOTE_NONE_P; vc = col::BAD; }
    }
    Rect br = {8, 82, 304, 44};
    g_->fillRoundRect(br.x, br.y, br.w, br.h, 11, col::CARD);
    g_->fillRoundRect(br.x, br.y, 5, br.h, 2, vc);
    labelAt(g_, vl, br.x + 16, br.y + (br.h - label(vl).h) / 2, col::TEXT, col::CARD);
    if (nt) labelAt(g_, nt, 8, 132, col::MUTED, col::BG);

    if (have) {
      labelAt(g_, assets::L_LY_RANK, 8, 182, col::MUTED, col::BG);
      for (int i = 0; i < L.nRank && i < kLinkRank; i++) {
        int y = 204 + i * 28;
        const LinkRank& rk = L.rank[i];
        bool used = (i == 0) && L.layoutId[0];
        ascii(g_, assets::ASC_M, rk.id, 8, y + 3, used ? col::TEXT : col::MUTED, col::BG);
        int sc = rk.score < 0 ? 0 : (rk.score > 100 ? 100 : rk.score);
        g_->fillRoundRect(112, y + 4, 100, 10, 5, col::TRACK);
        if (sc > 0) g_->fillRoundRect(112, y + 4, 4 + (100 - 4) * sc / 100, 10, 5, used ? vc : col::DIM);
        char s[8];
        snprintf(s, sizeof s, "%d", rk.score);
        asciiR(g_, assets::ASC_M, s, 244, y + 3, col::TEXT, col::BG);
        snprintf(s, sizeof s, "%u", rk.viol);
        ascii(g_, assets::ASC_M, s, 254, y + 3, rk.viol ? col::BAD : col::MUTED, col::BG);
        labelAt(g_, assets::L_LY_VIOL, 254 + asciiW(assets::ASC_M, s) + 4, y + 4, col::DIM, col::BG);
      }
      char b[16];
      int y = 204 + kLinkRank * 28 + 8;
      snprintf(b, sizeof b, "0x%02X", L.primaryTable);
      kvText(8, 100, y, assets::L_KV_TABLE, b, col::TEXT);
      snprintf(b, sizeof b, "%u", L.framesScored);
      kvText(8, 100, y + 20, assets::L_KV_SCORED, b, col::TEXT);
      kvText(8, 100, y + 40, assets::L_KV_LAYOUT, L.layoutId[0] ? L.layoutId : "--", L.layoutId[0] ? col::TEXT : col::DIM);
    }
  }

  void drawLinkDtcP() {
    using namespace draw;
    const LinkInfo& L = link_;
    const bool live = (L.present && L.state == LS_CONNECTED);
    for (int c = 0; c < 2; c++) {
      Rect r = {(int16_t)(8 + c * 154), 82, 150, 170};
      g_->fillRoundRect(r.x, r.y, r.w, r.h, 11, col::CARD);
      g_->drawRoundRect(r.x, r.y, r.w, r.h, 11, col::BORDER);
      labelAt(g_, c == 0 ? assets::L_DT_CUR : assets::L_DT_STO, r.x + 14, r.y + 10, col::MUTED, col::CARD);
      uint8_t n = c == 0 ? L.nDtcCur : L.nDtcSto;
      if (!L.dtcRead || !live) {
        labelC(g_, assets::L_DT_NOTREAD, r.x + r.w / 2, r.y + 76, col::DIM, col::CARD);
      } else if (n == 0) {
        labelC(g_, assets::L_DT_NONE, r.x + r.w / 2, r.y + 76, col::GOOD, col::CARD);
      } else {
        for (int i = 0; i < n && i < kLinkDtc; i++) {
          const uint8_t* d = (c == 0) ? L.dtcCur[i] : L.dtcSto[i];
          char s[12];
          snprintf(s, sizeof s, "%u-%u", d[0], d[1]);
          num(g_, assets::NUM_M, s, r.x + 14, r.y + 34 + i * 38, c == 0 ? col::BAD : col::WARN, col::CARD);
        }
      }
    }
    linkButton({8, 264, 150, 34}, assets::L_BT_REREAD, A_LREAD, 0, col::ACCENT, live);
    labelAt(g_, assets::L_DT_NOTE, 8, 312, col::DIM, col::BG);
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
  void drawVehicleP() {
    using namespace draw;
    drawSubHeader(assets::L_VP_TITLE);
    bool autoSel = (cfg.hintModel == 0 && cfg.hintYear == 0);
    Rect a = {8, 46, 304, 66};
    card(a, autoSel ? col::ACCENT : col::BORDER);
    g_->drawCircle(28, 79, 9, autoSel ? col::ACCENT : col::DIM);
    if (autoSel) g_->fillCircle(28, 79, 5, col::ACCENT);
    labelAt(g_, assets::L_VP_AUTO_T, 48, 54, col::TEXT, col::CARD);
    labelAt(g_, assets::L_VP_AUTO_N_P, 48, 76, col::MUTED, col::CARD);
    addHit(a, A_VEH_AUTO);
    labelAt(g_, assets::L_VP_MANUAL, 8, 124, col::MUTED, col::BG);
    labelAt(g_, assets::L_VP_MODEL, 8, 152, col::MUTED, col::BG);
    for (int i = 0; i < 3; i++) {
      Rect r = {(int16_t)(8 + i * 104), 172, 96, 34};
      bool sel = (cfg.hintModel == i + 1);
      if (i < 2) chip(r, modelName((uint8_t)(i + 1)), 0, sel, A_VEH_MODEL, i + 1);
      else chip(r, nullptr, assets::L_VP_OTHER, sel, A_VEH_MODEL, 3);
    }
    labelAt(g_, assets::L_VP_YEAR, 8, 220, col::MUTED, col::BG);
    for (int i = 0; i < 13; i++) {
      Rect r = {(int16_t)(8 + (i % 4) * 78), (int16_t)(242 + (i / 4) * 42), 72, 36};
      if (i == 0) { chip(r, nullptr, assets::L_VP_ANY, cfg.hintYear == 0, A_VEH_YEAR, 0); continue; }
      char s[6];
      snprintf(s, sizeof s, "%d", 2014 + i);
      chip(r, s, 0, cfg.hintYear == 2014 + i, A_VEH_YEAR, 2014 + i);
    }
    labelAt(g_, assets::L_VP_NOTE_P, 8, 420, col::DIM, col::BG);
  }

  // ---------------------------------------------------------------- thiết bị và kết nối (dọc) ----------
  // một mục: biểu tượng + tên + gợi ý ở trên, nút chọn nằm dưới (rộng cả chiều ngang cho dễ chạm)
  void netRowP(int y, uint16_t ico, const char* titleAscii, uint16_t titleLbl, uint16_t hintLbl) {
    using namespace draw;
    iconAt(g_, ico, 10, y + 2, col::MUTED, col::BG);
    if (titleAscii) ascii(g_, assets::ASC_M, titleAscii, 40, y + 2, col::TEXT, col::BG);
    else labelAt(g_, titleLbl, 40, y + 1, col::TEXT, col::BG);
    labelAt(g_, hintLbl, 40, y + 22, col::DIM, col::BG);
    g_->drawFastHLine(8, y + 71, PW - 16, col::TRACK);
  }
  void netButtonsP() {
    using namespace draw;
    bool dirty = netDirty(), ok = dirty && netValid();
    linkButton({8, 438, 110, 34}, assets::L_NT_REVERT, A_N_REVERT, 0, col::BORDER, dirty);
    Rect r = {124, 438, 188, 34};
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 10, ok ? col::ACCENT : col::CARD);
    g_->drawRoundRect(r.x, r.y, r.w, r.h, 10, ok ? col::ACCENT : col::BORDER);
    labelIn(g_, netNeedsReboot() ? assets::L_NT_APPLY : assets::L_NT_APPLY_NOW, r, ok ? col::ON_ACCENT : col::DIM, ok ? col::ACCENT : col::CARD);
    if (ok) addHit(r, A_N_APPLY);
  }

  void drawNetP() {
    using namespace draw;
    drawSubHeader(assets::L_NT_TITLE);
    static const uint16_t TL[NT_COUNT] = {assets::L_NT_T_LINKS, assets::L_NT_T_WIFI, assets::L_NT_T_PAIR, assets::L_NT_T_INFO, assets::L_ST_TAB};
    for (int i = 0; i < NT_COUNT; i++) {   // 5 tab xếp 2 hàng (3 + 2)
      Rect r = (i < 3) ? Rect{(int16_t)(8 + i * 104), 42, 96, 30} : Rect{(int16_t)(8 + (i - 3) * 156), 76, 148, 30};
      chip(r, nullptr, TL[i], netTab_ == i, A_NTAB, i);
    }
    if (resetAsk_ && netTab_ == NT_INFO) { drawResetConfirmP(); return; }
    switch (netTab_) {
      case NT_LINKS: drawNetLinksP(); break;
      case NT_WIFI: drawNetWifiP(); break;
      case NT_PAIR: drawNetPairP(); break;
      case NT_STORE: drawNetStoreP(); break;
      default: drawNetInfoP(); break;
    }
  }

  void drawNetLinksP() {
    using namespace draw;
    int y = 118;
    netRowP(y, assets::I_BLUETOOTH, "Bluetooth", 0, assets::L_NT_H_BLE);
    { const SegOpt o[2] = {{assets::L_NT_OFF, nullptr}, {assets::L_NT_ON, nullptr}}; segN({8, (int16_t)(y + 40), 304, 28}, o, 2, dBle_, A_N_BLE); }
    y += 74;
    netRowP(y, assets::I_WIFI, "WiFi", 0, dWifi_ == NWM_AP ? assets::L_NT_H_WAP : (dWifi_ == NWM_STA ? assets::L_NT_H_WSTA : assets::L_NT_H_WOFF));
    { const SegOpt o[3] = {{assets::L_NT_OFF, nullptr}, {assets::L_NT_AP, nullptr}, {assets::L_NT_STA, nullptr}}; segN({8, (int16_t)(y + 40), 304, 28}, o, 3, dWifi_, A_N_WIFI); }
    y += 74;
    netRowP(y, assets::I_USB, nullptr, assets::L_NT_USB, dUsb_ == NUM_NET ? assets::L_NT_H_USBN : (dUsb_ == NUM_MIDI ? assets::L_NT_H_USBM : assets::L_NT_H_USBS));
    { const SegOpt o[3] = {{0, "Serial"}, {assets::L_NT_NET, nullptr}, {0, "MIDI"}}; segN({8, (int16_t)(y + 40), 304, 28}, o, 3, dUsb_, A_N_USB); }
    y += 74;
    netRowP(y, assets::I_CHIP, nullptr, assets::L_NT_DEV, assets::L_NT_H_DEV);
    { const SegOpt o[2] = {{assets::L_NT_OFF, nullptr}, {assets::L_NT_ON, nullptr}}; segN({8, (int16_t)(y + 40), 304, 28}, o, 2, dDev_, A_N_DEV); }
    labelAt(g_, assets::L_NT_NOTE, 8, 418, col::DIM, col::BG);
    netButtonsP();
  }

  void drawNetWifiP() {
    using namespace draw;
    static const uint16_t SL[5] = {assets::L_NT_W_OFF, assets::L_NT_W_AP, assets::L_NT_W_CONN, assets::L_NT_W_OK, assets::L_NT_W_FAIL};
    const uint32_t SC[5] = {col::DIM, col::GOOD, col::WARN, col::GOOD, col::BAD};
    uint8_t st = net_.wifiState < 5 ? net_.wifiState : 0;
    if (dWifi_ != NWM_STA) {
      g_->fillCircle(20, 126, 6, SC[st]);
      labelAt(g_, SL[st], 34, 118, col::TEXT, col::BG);
      if (net_.wifiState == NWS_AP) {
        kvText(8, 120, 148, assets::L_NT_SSID, net_.name, col::TEXT);
        kvText(8, 120, 172, assets::L_NT_I_ADDR, net_.ip[0] ? net_.ip : "--", col::TEXT);
      }
      labelAt(g_, assets::L_NT_NEEDSTA_P, 8, 212, col::MUTED, col::BG);
      netButtonsP();
      return;
    }
    labelAt(g_, assets::L_NT_SSID, 8, 118, col::MUTED, col::BG);
    { Rect r = {8, 138, 304, 36}; fieldBox(r, dSsidSet_? dSsid_ : net_.ssid, false, false); addHit(r, A_WF_SSID); }
    labelAt(g_, assets::L_NT_PASS, 8, 186, col::MUTED, col::BG);
    { Rect r = {8, 206, 304, 36}; fieldBox(r, dPassSet_ ? dPass_ : "", true, !dPassSet_ && net_.passSet); addHit(r, A_WF_PASS); }
    g_->fillCircle(20, 266, 6, SC[st]);
    labelAt(g_, SL[st], 34, 258, col::TEXT, col::BG);
    if (net_.wifiState == NWS_OK && net_.ip[0]) ascii(g_, assets::ASC_M, net_.ip, 34, 282, col::MUTED, col::BG);
    if (dPassSet_ && strlen(dPass_) < 8) labelAt(g_, assets::L_NT_PASSMIN, 8, 314, col::BAD, col::BG);
    else labelAt(g_, assets::L_NT_IPHONE_P, 8, 314, col::DIM, col::BG);
    netButtonsP();
  }

  void drawNetPairP() {
    using namespace draw;
    if (!net_.present || !net_.pairUrl[0]) { ascii(g_, assets::ASC_M, "--", 8, 124, col::DIM, col::BG); return; }
    const bool hasWifi = net_.wifiQr[0] && net_.localUrl[0];
    if (hasWifi || net_.localUrl[0]) {
      qrBox(hasWifi ? net_.wifiQr : net_.localUrl, 18, 130, 128);
      qrBox(hasWifi ? net_.localUrl : net_.pairUrl, 174, 130, 128);
      labelC(g_, hasWifi ? assets::L_NT_P_WIFI : assets::L_NT_P_SAME, 82, 280, col::MUTED, col::BG);
      labelC(g_, hasWifi ? assets::L_NT_P_LOCAL : assets::L_NT_P_BLE, 238, 280, col::MUTED, col::BG);
      char b[48];
      snprintf(b, sizeof b, "%s   %s", net_.name, net_.key);
      asciiC(g_, assets::ASC_M, b, PW / 2, 306, col::TEXT, col::BG);
    } else {
      qrBox(net_.pairUrl, 80, 130, 160);
      labelC(g_, assets::L_NT_P_TITLE, PW / 2, 312, col::TEXT, col::BG);
      labelC(g_, assets::L_NT_P_BLE, PW / 2, 336, col::MUTED, col::BG);
      char b[48];
      snprintf(b, sizeof b, "%s   %s", net_.name, net_.key);
      asciiC(g_, assets::ASC_M, b, PW / 2, 362, col::TEXT, col::BG);
    }
    if (pairConfirm_) labelAt(g_, assets::L_NT_P_CONF_P, 8, 392, col::WARN, col::BG);
    else labelAt(g_, assets::L_NT_P_WARN_P, 8, 396, col::DIM, col::BG);
    Rect r = {8, 432, 304, 36};
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 10, col::CARD);
    g_->drawRoundRect(r.x, r.y, r.w, r.h, 10, pairConfirm_ ? col::BAD : col::BORDER);
    labelIn(g_, assets::L_NT_P_NEWKEY, r, pairConfirm_ ? col::BAD : col::TEXT, col::CARD);
    addHit(r, A_N_NEWKEY);
  }

  void drawNetInfoP() {
    using namespace draw;
    {
      Rect r = {8, 378, 304, 40};
      card(r, col::BORDER, 11);
      labelAt(g_, assets::L_TM_BTN, r.x + 14, r.y + (r.h - label(assets::L_TM_BTN).h) / 2, col::TEXT, col::CARD);
      iconAt(g_, assets::I_CHEV, r.x + r.w - 30, r.y + (r.h - 20) / 2, col::MUTED, col::CARD);
      addHit(r, A_TERMS_OPEN);
      Rect q = {8, 426, 304, 40};
      card(q, col::BAD, 11);
      labelIn(g_, assets::L_TM_RESET, q, col::TEXT, col::CARD);
      addHit(q, A_RESET_ASK);
    }
    if (!net_.present) { ascii(g_, assets::ASC_M, "--", 8, 124, col::DIM, col::BG); return; }
    const int LX = 8, VX = 160;
    int y = 118;
    char b[40];
    kvText(LX, VX, y, assets::L_NT_I_NAME, net_.name, col::TEXT); y += 28;
    kvText(LX, VX, y, assets::L_NT_I_ADDR, net_.ip[0] ? net_.ip : "--", net_.ip[0] ? col::TEXT : col::DIM); y += 28;
    kvText(LX, VX, y, assets::L_NT_I_FW, net_.fw[0] ? net_.fw : "--", col::TEXT); y += 28;
    snprintf(b, sizeof b, "%u KB", (unsigned)(net_.heap / 1024));
    kvText(LX, VX, y, assets::L_NT_I_RAM, b, col::TEXT); y += 28;
    snprintf(b, sizeof b, "%u KB", (unsigned)(net_.heapMin / 1024));
    kvText(LX, VX, y, assets::L_NT_I_RAMMIN, b, col::TEXT); y += 28;
    snprintf(b, sizeof b, "%u / %u KB", (unsigned)(net_.psram / 1024), (unsigned)(net_.psramTotal / 1024));
    kvText(LX, VX, y, assets::L_NT_I_PSRAM, b, col::TEXT); y += 28;
    snprintf(b, sizeof b, "%u", (unsigned)net_.clients);
    kvText(LX, VX, y, assets::L_NT_I_CLIENTS, b, col::TEXT); y += 28;
    snprintf(b, sizeof b, "%02lu:%02lu:%02lu", (unsigned long)(net_.uptime / 3600), (unsigned long)(net_.uptime / 60 % 60), (unsigned long)(net_.uptime % 60));
    kvText(LX, VX, y, assets::L_NT_I_UP, b, col::TEXT);
  }

  void stPagerP(int y, bool hasPrev, bool more) {
    smallBtn({238, (int16_t)y, 34, 26}, 0, "<", col::BORDER, A_ST_PG, -1, hasPrev);
    smallBtn({278, (int16_t)y, 34, 26}, 0, ">", col::BORDER, A_ST_PG, 1, more);
  }

  void drawNetStoreP() {
    using namespace draw;
    if (!stv_.present || !stv_.ready) {
      labelAt(g_, stv_.present ? assets::L_ST_WAIT : assets::L_ST_NONE_HW, 8, 126, col::MUTED, col::BG);
      return;
    }
    if (stVid_[0]) drawStoreSessionsP(); else drawStoreHomeP();
    if (stConfirm_) drawStoreConfirmP();
  }

  void drawStoreHomeP() {
    using namespace draw;
    char b[40], c[24], t[56];
    card({8, 118, 304, 96});
    const uint16_t kind = stv_.onSd ? assets::L_ST_SD : assets::L_ST_FLASH;
    labelAt(g_, kind, 16, 124, col::TEXT, col::CARD);
    int lw = label(kind).w;
    if (stv_.saveFail) labelAt(g_, assets::L_ST_FAIL, 26 + lw, 126, col::BAD, col::CARD);
    else if (stv_.rec) {
      g_->fillCircle(32 + lw, 133, 4, col::BAD);
      labelAt(g_, assets::L_ST_REC, 42 + lw, 126, col::BAD, col::CARD);
    }
    fmtGb(b, sizeof b, stv_.freeMb);
    fmtGb(c, sizeof c, stv_.totalMb);
    ascii(g_, assets::ASC_M, b, 16, 148, col::TEXT, col::CARD);
    int fx = 16 + asciiW(assets::ASC_M, b) + 5;
    labelAt(g_, assets::L_ST_FREE, fx, 149, col::MUTED, col::CARD);
    fx += label(assets::L_ST_FREE).w + 6;
    snprintf(t, sizeof t, "/ %s", c);
    ascii(g_, assets::ASC_M, t, fx, 148, col::MUTED, col::CARD);
    snprintf(t, sizeof t, "%u", (unsigned)stv_.veh);
    int x = 16;
    ascii(g_, assets::ASC_M, t, x, 174, col::TEXT, col::CARD);
    x += asciiW(assets::ASC_M, t) + 5;
    labelAt(g_, assets::L_ST_VEH, x, 175, col::MUTED, col::CARD);
    x += label(assets::L_ST_VEH).w + 14;
    snprintf(t, sizeof t, "%u", (unsigned)stv_.ses);
    ascii(g_, assets::ASC_M, t, x, 174, col::TEXT, col::CARD);
    x += asciiW(assets::ASC_M, t) + 5;
    labelAt(g_, assets::L_ST_SES, x, 175, col::MUTED, col::CARD);
    smallBtn({228, 170, 76, 26}, assets::L_ST_FMT, nullptr, col::BAD, A_ST_FMT, 0, !stv_.rec);
    int pct = stv_.totalMb ? (int)((uint64_t)(stv_.totalMb - stv_.freeMb) * 100 / stv_.totalMb) : 0;
    g_->fillRoundRect(16, 202, 288, 6, 3, col::TRACK);
    if (pct > 0) g_->fillRoundRect(16, 202, 288 * pct / 100 < 6 ? 6 : 288 * pct / 100, 6, 3, pct > 90 ? col::BAD : (pct > 75 ? col::WARN : col::ACCENT));

    labelAt(g_, assets::L_ST_SIM, 8, 232, col::TEXT, col::BG);
    { const SegOpt o[2] = {{assets::L_NT_OFF, nullptr}, {assets::L_NT_ON, nullptr}}; segN({196, 226, 116, 30}, o, 2, stv_.recSim ? 1 : 0, A_ST_SIM); }

    labelAt(g_, assets::L_ST_VEHS, 8, 270, col::MUTED, col::BG);
    stPagerP(264, stVehSkip_ > 0, stv_.vehMore);
    if (!stv_.nVeh) { labelAt(g_, assets::L_ST_NOVEH_P, 8, 304, col::DIM, col::BG); return; }
    for (int i = 0; i < stv_.nVeh; i++) {
      Rect r = {8, (int16_t)(298 + i * 42), 304, 38};
      card(r, col::BORDER, 11);
      const StoreVehRow& v = stv_.vrow[i];
      if (v.id[0] == '-') labelAt(g_, assets::L_ST_UNM, 18, r.y + (r.h - label(assets::L_ST_UNM).h) / 2, col::WARN, col::CARD);
      else ascii(g_, assets::ASC_M, v.name[0] ? v.name : v.id, 18, r.y + (r.h - assets::ASC_M.h) / 2, col::TEXT, col::CARD);
      snprintf(t, sizeof t, "%u", (unsigned)v.sessions);
      int w = asciiW(assets::ASC_M, t) + 5 + label(assets::L_ST_SES).w;
      int rx = r.x + r.w - 40 - w;
      ascii(g_, assets::ASC_M, t, rx, r.y + (r.h - assets::ASC_M.h) / 2, col::TEXT, col::CARD);
      labelAt(g_, assets::L_ST_SES, rx + asciiW(assets::ASC_M, t) + 5, r.y + (r.h - label(assets::L_ST_SES).h) / 2, col::MUTED, col::CARD);
      iconAt(g_, assets::I_CHEV, r.x + r.w - 30, r.y + (r.h - 20) / 2, col::DIM, col::CARD);
      addHit(r, A_ST_OPEN, i);
    }
  }

  void drawStoreSessionsP() {
    using namespace draw;
    smallBtn({8, 116, 92, 26}, assets::L_ST_BACK, nullptr, col::BORDER, A_ST_BACK, 0);
    ascii(g_, assets::ASC_M, stVidName_[0] ? stVidName_ : stVid_, 108, 121, col::TEXT, col::BG);
    stPagerP(116, stSesSkip_ > 0, stv_.sesMore);
    if (stVid_[0] != '-') smallBtn({212, 150, 100, 26}, assets::L_ST_DELVEH, nullptr, col::BAD, A_ST_DELVEH, 0, !stv_.rec);
    if (!stv_.nSes) { labelAt(g_, assets::L_ST_NOSES, 8, 190, col::DIM, col::BG); return; }
    static const uint16_t RL[4] = {assets::L_ST_R_END, assets::L_ST_R_FAIL, assets::L_ST_R_LOST, assets::L_ST_R_CANC};
    for (int i = 0; i < stv_.nSes; i++) {
      const StoreSesRow& s = stv_.srow[i];
      Rect r = {8, (int16_t)(184 + i * 62), 304, 58};
      card(r, col::BORDER, 11);
      char t[24];
      snprintf(t, sizeof t, "#%lu", (unsigned long)s.seq);
      ascii(g_, assets::ASC_M, t, 18, r.y + 8, col::TEXT, col::CARD);
      int x = 18 + asciiW(assets::ASC_M, t) + 8;
      if (s.pinned) { g_->fillCircle(x, r.y + 8 + assets::ASC_M.h / 2, 3, col::ACCENT); x += 10; }
      if (s.simulated && x + label(assets::L_ST_SIMTAG).w <= 170) { labelAt(g_, assets::L_ST_SIMTAG, x, r.y + 9, col::WARN, col::CARD); x += label(assets::L_ST_SIMTAG).w + 8; }
      if (s.reduced && x + label(assets::L_ST_REDTAG).w <= 170) labelAt(g_, assets::L_ST_REDTAG, x, r.y + 9, col::DIM, col::CARD);
      uint32_t rc = s.result == SR_ENDED ? col::GOOD : (s.result == SR_FAILED ? col::BAD : (s.result == SR_LOST ? col::WARN : col::MUTED));
      labelAt(g_, RL[s.result % 4], 18, r.y + 33, rc, col::CARD);
      fmtDur(t, sizeof t, s.durS);
      ascii(g_, assets::ASC_M, t, 18 + label(RL[s.result % 4]).w + 10, r.y + 32, col::MUTED, col::CARD);
      if (stVid_[0] != '-') smallBtn({176, (int16_t)(r.y + 15), 62, 28}, s.pinned ? assets::L_ST_UNPIN : assets::L_ST_PIN, nullptr, col::BORDER, A_ST_PIN, i);
      smallBtn({244, (int16_t)(r.y + 15), 60, 28}, assets::L_ST_DEL, nullptr, col::BAD, A_ST_DEL, i, !stv_.rec);
    }
  }

  void drawStoreConfirmP() {
    using namespace draw;
    nh_ = 0;
    g_->fillRoundRect(20, 170, 280, 150, 14, col::CARD_TOP);
    g_->drawRoundRect(20, 170, 280, 150, 14, col::BAD);
    labelC(g_, stConfirm_ == 4 ? assets::L_ST_SURE2_P : (stConfirm_ == 3 ? assets::L_ST_SURE3_P : assets::L_ST_SURE_P), PW / 2, 190, col::TEXT, col::CARD_TOP);
    smallBtn({34, 266, 120, 38}, assets::L_BT_CANCEL, nullptr, col::BORDER, A_ST_NO, 0);
    smallBtn({166, 266, 120, 38}, stConfirm_ == 3 ? assets::L_ST_NEXT : assets::L_ST_DEL, nullptr, col::BAD, A_ST_YES, 0);
  }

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
      labelAt(g_, assets::L_TM_DRAFT, 8, 376, col::DIM, col::BG);
      if (!all) labelAt(g_, assets::L_TM_SCROLL, 8, 394, col::WARN, col::BG);
      pillBtn({8, 412, 304, 32}, assets::L_TM_ACCEPT, all ? col::ACCENT : col::CARD, all ? col::ACCENT : col::BORDER,
              all ? col::ON_ACCENT : col::DIM, A_TERMS_OK, 0, all);
    } else {
      labelAt(g_, assets::L_TM_DRAFT, 8, 412, col::DIM, col::BG);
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
  void drawResetConfirmP() {
    using namespace draw;
    Rect b = {10, 130, 300, 214};
    g_->fillRoundRect(b.x, b.y, b.w, b.h, 13, col::CARD_TOP);
    g_->drawRoundRect(b.x, b.y, b.w, b.h, 13, col::BAD);
    addHit(b, A_NONE);
    labelAt(g_, assets::L_RS_TITLE, b.x + 16, b.y + 12, col::TEXT, col::CARD_TOP);
    static const uint16_t B[3] = {assets::L_RS_B1_P, assets::L_RS_B2_P, assets::L_RS_B3_P};
    int y = b.y + 42;
    for (int i = 0; i < 3; i++) { labelAt(g_, B[i], b.x + 16, y, col::MUTED, col::CARD_TOP); y += label(B[i]).h + 8; }
    pillBtn({(int16_t)(b.x + 16), (int16_t)(b.y + b.h - 50), 110, 36}, assets::L_BT_CANCEL, col::CARD_TOP, col::BORDER, col::TEXT, A_RESET_NO);
    pillBtn({(int16_t)(b.x + b.w - 16 - 140), (int16_t)(b.y + b.h - 50), 140, 36}, assets::L_RS_YES, col::BAD, col::BAD, col::ON_ACCENT, A_RESET_YES);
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
