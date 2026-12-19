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
    if (portrait_) { drawLinkP(); return; }
    linkDrawn_ = link_;
    nh_ = 0;
    g_->fillScreen(col::BG);
    drawBackBtn();
    addHit({0, 0, 124, 40}, A_BACK);
    labelC(g_, assets::L_LK_TITLE, 240, 8, col::TEXT, col::BG);
    drawClockR(470, 10, col::MUTED);
    g_->drawFastHLine(0, 35, SCR_W, col::BORDER);
    static const uint16_t TL[LT_COUNT] = {assets::L_LK_T_OVER, assets::L_LK_T_TABLES,
                                        assets::L_LK_T_DTC, assets::L_LK_T_ANALYZE};
    for (int i = 0; i < LT_COUNT; i++) {
      Rect r = {(int16_t)(8 + i * 117), 41, 113, 30};
      bool on = (ltab_ == i);
      labelIn(g_, TL[i], r, on ? col::TEXT : col::MUTED, col::BG);
      if (on) g_->fillRect(r.x + 14, r.y + r.h - 1, r.w - 28, 2, col::ACCENT);
      addHit(r, A_LTAB, i);
    }
    g_->drawFastHLine(0, 73, SCR_W, col::BORDER);
    switch (ltab_) {
      case LT_OVER: drawLinkOverview(); break;
      case LT_TABLES: drawLinkTables(); break;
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
      draw::mask(g_, home::V_TRYING, 14, 104, col::WARN, col::BG);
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

  // ---------------------------------------------------------------- Bố cục ----------

  // ---------------------------------------------------------------- Mã lỗi ----------

  // ---------------------------------------------------------------- Phân tích ----------
