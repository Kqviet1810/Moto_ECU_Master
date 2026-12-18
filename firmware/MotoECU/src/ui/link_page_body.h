// link_page_body.h - phần THÂN của class ui::App (được #include bên trong class ở ui.h; KHÔNG include ở nơi khác, nên không có #pragma once).
// (Đuôi .h thay vì .inc vì Arduino IDE chỉ chép các đuôi .h/.cpp vào thư mục build.)
// Trang "Kết nối ECU": 5 tab (Tổng quan · Bảng · Bố cục · Mã lỗi · Phân tích). Chỉ đọc LinkInfo (link_), không biết lõi giao thức.
// Nguyên tắc hiển thị: số liệu có nguồn từ bố cục chưa kiểm trên xe luôn gắn nhãn "ứng viên" (màu vàng); chỉ tô xanh "đã đối chiếu" khi bố cục có mức CONFIRMED (log xe thật).

  // ---- nút chữ ----
  void linkButton(Rect r, uint16_t lbl, Act a, int arg, uint32_t edge, bool enabled) {
    using namespace draw;
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 10, col::CARD);
    g_->drawRoundRect(r.x, r.y, r.w, r.h, 10, enabled ? edge : col::BORDER);
    labelIn(g_, lbl, r, enabled ? col::TEXT : col::DIM, col::CARD);
    if (enabled) addHit(r, a, arg);
  }
  void asciiBox(Rect r, const char* txt, bool dim) {
    using namespace draw;
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 10, col::CARD);
    asciiC(g_, assets::ASC_M, txt, r.x + r.w / 2, r.y + (r.h - assets::ASC_M.h) / 2, dim ? col::DIM : col::TEXT, col::CARD);
  }
  void toggleSwitch(int x, int y, bool on) {
    g_->fillRoundRect(x, y, 56, 26, 13, on ? col::ACCENT : col::TRACK);
    g_->fillCircle(on ? x + 56 - 13 : x + 13, y + 13, 9, on ? col::ON_ACCENT : col::MUTED);
  }
  // hàng "nhãn : giá trị ASCII" – nhãn là mặt nạ, giá trị là chữ ASCII
  void kvText(int lx, int vx, int y, uint16_t lbl, const char* val, uint32_t vc) {
    using namespace draw;
    labelAt(g_, lbl, lx, y + 1, col::MUTED, col::BG);
    ascii(g_, assets::ASC_M, val, vx, y, vc, col::BG);
  }

  void drawLink() {
    using namespace draw;
    linkDrawn_ = link_;
    nh_ = 0;
    g_->fillScreen(col::BG);
    drawBackBtn();
    addHit({6, 3, 78, 29}, A_BACK);
    labelC(g_, assets::L_LK_TITLE, 240, 8, col::TEXT, col::BG);
    char t[8];
    int cm = clockMinutes();
    snprintf(t, sizeof t, "%02d:%02d", cm / 60, cm % 60);
    numR(g_, assets::NUM_S, t, 470, 10, col::MUTED, col::BG);
    g_->drawFastHLine(0, 35, SCR_W, col::BORDER);
    static const uint16_t TL[LT_COUNT] = {assets::L_LK_T_OVER, assets::L_LK_T_TABLES, assets::L_LK_T_LAYOUT,
                                        assets::L_LK_T_DTC, assets::L_LK_T_ANALYZE};
    for (int i = 0; i < LT_COUNT; i++) {
      Rect r = {(int16_t)(7 + i * 94), 41, 90, 30};
      bool on = (ltab_ == i);
      labelIn(g_, TL[i], r, on ? col::TEXT : col::MUTED, col::BG);
      if (on) g_->fillRect(r.x + 14, r.y + r.h - 1, r.w - 28, 2, col::ACCENT);
      addHit(r, A_LTAB, i);
    }
    g_->drawFastHLine(0, 73, SCR_W, col::BORDER);
    switch (ltab_) {
      case LT_OVER: drawLinkOverview(); break;
      case LT_TABLES: drawLinkTables(); break;
      case LT_LAYOUT: drawLinkLayout(); break;
      case LT_DTC: drawLinkDtc(); break;
      case LT_ANALYZE: drawLinkAnalyze(); break;
      default: break;
    }
  }

  // ---------------------------------------------------------------- Tổng quan ----------
  void drawLinkOverview() {
    using namespace draw;
    const LinkInfo& L = link_;
    const uint8_t st = L.present ? L.state : (uint8_t)LS_IDLE;

    // biểu ngữ trạng thái
    static const uint16_t SL[5] = {assets::L_LS_IDLE, assets::L_LS_PROBING, assets::L_LS_CONN, assets::L_LS_LOST,
                                  assets::L_LS_FAILED};
    const uint32_t SC[5] = {col::DIM, col::WARN, col::GOOD, col::WARN, col::BAD};
    g_->fillCircle(22, 91, 6, SC[st]);
    labelAt(g_, SL[st], 36, 82, col::TEXT, col::BG);
    if (L.present && L.simulated) {
      labelAt(g_, assets::L_LS_SIM, 14, 104, col::WARN, col::BG);
    } else if (st == LS_IDLE && cfg.demo) {
      labelAt(g_, assets::L_LS_DEMO, 14, 104, col::WARN, col::BG);
    } else if (st == LS_CONNECTED && L.layoutId[0]) {
      if (L.nConfirmed > 0 && L.nCandidate == 0) labelAt(g_, assets::L_VD_VERIF, 14, 102, col::MUTED, col::BG);
      else {
        g_->fillCircle(18, 110, 3, col::WARN);
        labelAt(g_, L.nConfirmed > 0 ? assets::L_VD_MIXED : assets::L_VD_CONF, 28, 102, col::WARN, col::BG);
      }
    } else if (st == LS_CONNECTED && L.verdict == LV_NONE) {
      labelAt(g_, assets::L_VD_NONE, 14, 102, col::BAD, col::BG);
    } else if (st == LS_FAILED || st == LS_LOST) {
      static const uint16_t FL[6] = {assets::L_FR_NORESP, assets::L_FR_STUCK, assets::L_FR_BUSY, assets::L_FR_NORESP,
                                    assets::L_FR_ABORT, assets::L_FR_BLOCK};
      labelAt(g_, FL[L.fail < 6 ? L.fail : 0], 14, 104, col::MUTED, col::BG);
    }

    // danh sách giai đoạn
    static const uint16_t GL[5] = {assets::L_SG_PRE, assets::L_SG_WAKE, assets::L_SG_ID, assets::L_SG_TBL, assets::L_SG_LAYOUT};
    for (int i = 0; i < 5; i++) {
      int y = 126 + i * 21, cy = y + 7;
      int stage = i + 1;  // LG_PRE..LG_LAYOUT
      enum { PEND, RUN, DONE, FAIL } k = PEND;
      if (st != LS_IDLE || L.stage != LG_NONE) {
        if (stage < L.stage) k = DONE;
        else if (stage == L.stage) k = (st == LS_PROBING) ? RUN : (st == LS_FAILED ? FAIL : DONE);
      }
      uint32_t tc = (k == PEND) ? col::DIM : col::TEXT;
      if (k == DONE) { g_->fillCircle(22, cy, 6, col::GOOD); g_->drawLine(19, cy, 21, cy + 2, col::ON_ACCENT); g_->drawLine(21, cy + 2, 25, cy - 2, col::ON_ACCENT); }
      else if (k == RUN) { g_->drawCircle(22, cy, 6, col::WARN); g_->fillCircle(22, cy, 3, col::WARN); }
      else if (k == FAIL) { g_->fillCircle(22, cy, 6, col::BAD); g_->drawLine(19, cy - 3, 25, cy + 3, col::TEXT); g_->drawLine(19, cy + 3, 25, cy - 3, col::TEXT); }
      else g_->drawCircle(22, cy, 6, col::DIM);
      labelAt(g_, GL[i], 38, y + (14 - label(GL[i]).h) / 2, tc, col::BG);
    }

    // thanh tiến độ (hoặc gợi ý kiểm tra khi dò không được)
    if (st == LS_FAILED) {
      static const uint16_t FH[3] = {assets::L_FH_1, assets::L_FH_2, assets::L_FH_3};
      for (int i = 0; i < 3; i++) {
        int yy = 232 + i * 15;
        g_->fillCircle(18, yy + 6, 2, col::WARN);
        labelAt(g_, FH[i], 28, yy, col::MUTED, col::BG);
      }
    } else
    {
      int bx = 14, bw = 218, by = 236;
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

    // cột giá trị
    const int LX = 250, VX = 330, RS = 19;
    int y = 82;
    char b[32];
    labelAt(g_, assets::L_KV_WAKE, LX, y + 1, col::MUTED, col::BG);
    if (L.wakeVariant == 0xFF) snprintf(b, sizeof b, "--");
    else snprintf(b, sizeof b, "%c  timing %u", 'A' + (L.wakeVariant % 3), (unsigned)L.timing + 1);
    ascii(g_, assets::ASC_M, b, VX, y, col::TEXT, col::BG);
    y += RS;
    labelAt(g_, assets::L_KV_ECHO, LX, y + 1, col::MUTED, col::BG);
    {
      uint16_t lb = L.echo == 1 ? assets::L_V_YES : (L.echo == 2 ? assets::L_V_NO : assets::L_V_UNK);
      labelAt(g_, lb, VX, y + 1, col::TEXT, col::BG);
    }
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
    snprintf(b, sizeof b, "%lu", (unsigned long)L.framesRx);
    kvText(LX, VX, y, assets::L_KV_FRAMES, b, col::TEXT);
    y += RS;
    snprintf(b, sizeof b, "%lu", (unsigned long)L.reconnects);
    kvText(LX, VX, y, assets::L_KV_RECON, b, col::TEXT);
    y += RS;
    snprintf(b, sizeof b, "%lu s", (unsigned long)L.elapsedSec);
    kvText(LX, VX, y, assets::L_KV_TIME, b, col::TEXT);

    // nguồn dữ liệu ECU (áp dụng ở lần kết nối kế tiếp)
    labelAt(g_, assets::L_SRC_TITLE, 250, 258, col::MUTED, col::BG);
    segmented({250, 278, 216, 32}, assets::L_SRC_SIM, assets::L_SRC_REAL, cfg.realKline, A_SRC);

    // nút
    if (st == LS_PROBING) linkButton({14, 278, 150, 32}, assets::L_BT_CANCEL, A_LCANCEL, 0, col::BAD, true);
    else if (st == LS_CONNECTED) {
      linkButton({14, 278, 104, 32}, assets::L_BT_DISC, A_LDISC, 0, col::BAD, true);
      linkButton({126, 278, 106, 32}, assets::L_BT_SHOWDATA, A_LSHOW, 0, col::ACCENT, true);
    } else {
      linkButton({14, 278, 106, 32}, (st == LS_IDLE && !cfg.demo && L.stage == LG_NONE) || cfg.demo ? assets::L_BT_CONNECT : assets::L_BT_RECONNECT,
                 A_LCONNECT, 0, col::ACCENT, true);
      linkButton({128, 278, 104, 32}, assets::L_BT_HOME, A_LHOME, 0, col::BORDER, true);
    }
  }

  // ---------------------------------------------------------------- Bảng ----------
  void drawLinkTables() {
    using namespace draw;
    const LinkInfo& L = link_;
    struct Cn { uint16_t lbl; uint16_t n; uint32_t c; };
    const Cn C[4] = {{assets::L_TB_DATA, L.nData, col::GOOD}, {assets::L_TB_EMPTY, L.nEmpty, col::MUTED},
                     {assets::L_TB_SILENT, L.nSilent, col::WARN}, {assets::L_TB_BAD, L.nBad, col::BAD}};
    for (int i = 0; i < 4; i++) {
      Rect r = {(int16_t)(14 + i * 114), 80, 108, 46};
      g_->fillRoundRect(r.x, r.y, r.w, r.h, 11, col::CARD);
      g_->drawRoundRect(r.x, r.y, r.w, r.h, 11, col::BORDER);
      g_->fillCircle(r.x + 12, r.y + 12, 4, C[i].c);
      labelAt(g_, C[i].lbl, r.x + 22, r.y + 6, col::MUTED, col::CARD);
      char s[8];
      snprintf(s, sizeof s, "%u", C[i].n);
      num(g_, assets::NUM_S, s, r.x + 12, r.y + 22, col::TEXT, col::CARD);
    }
    labelAt(g_, assets::L_TB_LIST, 14, 134, col::MUTED, col::BG);
    if (L.nList == 0) {
      labelC(g_, assets::L_TB_NONE, 240, 176, col::DIM, col::BG);
    } else {
      const int per = 18;
      int shown = L.nList < per ? L.nList : per;
      for (int i = 0; i < shown; i++) {
        Rect r = {(int16_t)(8 + (i % 6) * 78), (int16_t)(152 + (i / 6) * 28), 74, 24};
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
        asciiR(g_, assets::ASC_M, s, 466, 134, col::MUTED, col::BG);
      }
    }
    // tùy chọn cho lần dò sau
    int y = 232;
    g_->drawFastHLine(14, y - 4, SCR_W - 28, col::TRACK);
    labelAt(g_, assets::L_YR_HINT, 14, y + (32 - label(assets::L_YR_HINT).h) / 2, col::TEXT, col::BG);
    {
      char s[8];
      if (cfg.hintYear == 0) snprintf(s, sizeof s, "Auto"); else snprintf(s, sizeof s, "%u", cfg.hintYear);
      btnSquare({282, (int16_t)(y + 2), 34, 28}, false, A_YEAR, -1);
      asciiBox({322, (int16_t)(y + 2), 88, 28}, s, cfg.hintYear == 0);
      btnSquare({416, (int16_t)(y + 2), 34, 28}, true, A_YEAR, 1);
    }
    y += 36;
    labelAt(g_, assets::L_TB_TECH, 14, y + (26 - label(assets::L_TB_TECH).h) / 2, col::TEXT, col::BG);
    toggleSwitch(404, y, cfg.techMode);
    addHit({396, (int16_t)(y - 4), 72, 34}, A_TECH);
    labelAt(g_, assets::L_TB_TECHNOTE, 14, y + 31, col::DIM, col::BG);
  }

  // ---------------------------------------------------------------- Bố cục ----------
  void drawLinkLayout() {
    using namespace draw;
    const LinkInfo& L = link_;
    const bool have = L.nRank > 0;
    uint16_t vl = assets::L_VD_WAIT, note = 0;
    uint32_t vc = col::DIM;
    if (have) {
      if (L.verdict == LV_CONFIDENT && L.nConfirmed > 0 && L.nCandidate == 0) { vl = assets::L_VD_VERIF; note = assets::L_VD_NOTE_VERIF; vc = col::GOOD; }
      else if (L.verdict == LV_CONFIDENT && L.nConfirmed > 0) { vl = assets::L_VD_MIXED; note = assets::L_VD_NOTE_MIXED; vc = col::WARN; }
      else if (L.verdict == LV_CONFIDENT) { vl = assets::L_VD_CONF; note = assets::L_VD_NOTE_CONF; vc = col::WARN; }
      else if (L.verdict == LV_AMBIGUOUS) { vl = assets::L_VD_AMB; note = assets::L_VD_NOTE_AMB; vc = col::WARN; }
      else { vl = assets::L_VD_NONE; note = assets::L_VD_NOTE_NONE; vc = col::BAD; }
    }
    Rect br = {14, 80, 452, 32};
    g_->fillRoundRect(br.x, br.y, br.w, br.h, 11, col::CARD);
    g_->fillRoundRect(br.x, br.y, 5, br.h, 2, vc);
    labelAt(g_, vl, br.x + 16, br.y + (br.h - label(vl).h) / 2, col::TEXT, col::CARD);
    if (note) labelAt(g_, note, 14, 118, col::MUTED, col::BG);

    if (have) {
      labelAt(g_, assets::L_LY_RANK, 14, 144, col::MUTED, col::BG);
      for (int i = 0; i < L.nRank && i < kLinkRank; i++) {
        int y = 164 + i * 30;
        const LinkRank& rk = L.rank[i];
        bool used = (i == 0) && L.layoutId[0];
        ascii(g_, assets::ASC_M, rk.id, 14, y + 3, used ? col::TEXT : col::MUTED, col::BG);
        int sc = rk.score < 0 ? 0 : (rk.score > 100 ? 100 : rk.score);
        g_->fillRoundRect(160, y + 4, 210, 10, 5, col::TRACK);
        if (sc > 0) g_->fillRoundRect(160, y + 4, 4 + (210 - 4) * sc / 100, 10, 5, used ? vc : col::DIM);
        char s[8];
        snprintf(s, sizeof s, "%d", rk.score);
        asciiR(g_, assets::ASC_M, s, 408, y + 3, col::TEXT, col::BG);
        snprintf(s, sizeof s, "%u", rk.viol);
        ascii(g_, assets::ASC_M, s, 418, y + 3, rk.viol ? col::BAD : col::MUTED, col::BG);
        labelAt(g_, assets::L_LY_VIOL, 418 + asciiW(assets::ASC_M, s) + 4, y + 4, col::DIM, col::BG);
      }
      char b[16];
      snprintf(b, sizeof b, "0x%02X", L.primaryTable);
      kvText(14, 100, 264, assets::L_KV_TABLE, b, col::TEXT);
      snprintf(b, sizeof b, "%u", L.framesScored);
      kvText(14, 100, 284, assets::L_KV_SCORED, b, col::TEXT);
      kvText(250, 330, 264, assets::L_KV_LAYOUT, L.layoutId[0] ? L.layoutId : "--", L.layoutId[0] ? col::TEXT : col::DIM);
    }
  }

  // ---------------------------------------------------------------- Mã lỗi ----------
  void drawLinkDtc() {
    using namespace draw;
    const LinkInfo& L = link_;
    const bool live = (L.present && L.state == LS_CONNECTED);
    for (int c = 0; c < 2; c++) {
      Rect r = {(int16_t)(14 + c * 234), 80, 218, 152};
      g_->fillRoundRect(r.x, r.y, r.w, r.h, 11, col::CARD);
      g_->drawRoundRect(r.x, r.y, r.w, r.h, 11, col::BORDER);
      labelAt(g_, c == 0 ? assets::L_DT_CUR : assets::L_DT_STO, r.x + 14, r.y + 10, col::MUTED, col::CARD);
      uint8_t n = c == 0 ? L.nDtcCur : L.nDtcSto;
      if (!L.dtcRead || !live) {
        labelC(g_, assets::L_DT_NOTREAD, r.x + r.w / 2, r.y + 68, col::DIM, col::CARD);
      } else if (n == 0) {
        labelC(g_, assets::L_DT_NONE, r.x + r.w / 2, r.y + 68, col::GOOD, col::CARD);
      } else {
        for (int i = 0; i < n && i < kLinkDtc; i++) {
          const uint8_t* d = (c == 0) ? L.dtcCur[i] : L.dtcSto[i];
          char s[12];
          snprintf(s, sizeof s, "%u-%u", d[0], d[1]);
          num(g_, assets::NUM_M, s, r.x + 14, r.y + 34 + i * 38, c == 0 ? col::BAD : col::WARN, col::CARD);
        }
      }
    }
    linkButton({14, 244, 150, 32}, assets::L_BT_REREAD, A_LREAD, 0, col::ACCENT, live);
    labelAt(g_, assets::L_DT_NOTE, 14, 290, col::DIM, col::BG);
  }

  // ---------------------------------------------------------------- Phân tích ----------
  void drawLinkAnalyze() {
    using namespace draw;
    const LinkInfo& L = link_;
    const bool live = (L.present && L.state == LS_CONNECTED);
    uint16_t sl = !live ? assets::L_AN_NEEDCONN : (L.calState == 1 ? assets::L_AN_CAPTURING : (L.calState == 2 ? assets::L_AN_DONE : assets::L_AN_IDLE));
    labelAt(g_, sl, 14, 80, L.calState == 1 ? col::WARN : col::TEXT, col::BG);
    if (L.calState != 0) {
      char s[16];
      snprintf(s, sizeof s, "%u", L.calFrames);
      int x = 466 - label(assets::L_AN_FRAMES).w;
      labelAt(g_, assets::L_AN_FRAMES, x, 82, col::MUTED, col::BG);
      asciiR(g_, assets::ASC_M, s, x - 6, 80, col::TEXT, col::BG);
      snprintf(s, sizeof s, "%lu s", (unsigned long)L.calSec);
      asciiR(g_, assets::ASC_M, s, x - 6 - asciiW(assets::ASC_M, s) - 18, 80, col::MUTED, col::BG);
    }
    labelAt(g_, assets::L_AN_HOWTO1, 14, 100, col::MUTED, col::BG);
    labelAt(g_, assets::L_AN_HOWTO2, 14, 116, col::MUTED, col::BG);

    // lưới byte d0..d23
    const int CW = 36, CH = 40, GAP = 2;
    for (int i = 0; i < kLinkBytes; i++) {
      Rect r = {(int16_t)(13 + (i % 12) * (CW + GAP)), (int16_t)(138 + (i / 12) * (CH + GAP)), CW, CH};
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
    // chú giải
    struct Lg { uint16_t lbl; uint32_t c; };
    const Lg G[4] = {{assets::L_CL_FOLLOW, mix888(col::GOOD, col::CARD, 0.38f)}, {assets::L_CL_ANTI, mix888(col::WARN, col::CARD, 0.38f)},
                     {assets::L_CL_CONST, col::CARD}, {assets::L_CL_VARY, mix888(col::ACCENT, col::CARD, 0.32f)}};
    int x = 14;
    for (int i = 0; i < 4; i++) {
      g_->fillRoundRect(x, 228, 10, 10, 2, G[i].c);
      g_->drawRoundRect(x, 228, 10, 10, 2, col::BORDER);
      labelAt(g_, G[i].lbl, x + 15, 227, col::MUTED, col::BG);
      x += 15 + label(G[i].lbl).w + 22;
    }
    // nút
    linkButton({14, 252, 150, 32}, L.calState == 1 ? assets::L_BT_STOP : assets::L_BT_START, A_LCAL, 0,
               L.calState == 1 ? col::WARN : col::ACCENT, live);
    linkButton({262, 252, 96, 32}, assets::L_BT_LOGSAVE, A_LLOGSAVE, 0, col::BORDER, true);
    linkButton({364, 252, 102, 32}, assets::L_BT_LOGDUMP, A_LLOGDUMP, 0, col::BORDER, true);
    if (toast_ != TOAST_NONE) {
      uint16_t tl = toast_ == TOAST_LOG_SAVED ? assets::L_LG_SAVED : (toast_ == TOAST_LOG_FAIL ? assets::L_LG_FAIL : assets::L_LG_SENT);
      labelAt(g_, tl, 262, 292, toast_ == TOAST_LOG_FAIL ? col::BAD : col::GOOD, col::BG);
    }
  }
