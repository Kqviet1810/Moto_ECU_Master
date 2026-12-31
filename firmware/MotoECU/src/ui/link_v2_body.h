// link_v2_body.h - phần THÂN của class ui::App: trang Kết nối ECU (tab Bảng, Mã lỗi, Phân tích).

  // ---- Bảng: các bảng ECU trả dữ liệu, nhiều byte xếp trước. Viền xanh = bảng nhiều dữ liệu (>= nửa bảng lớn nhất), vàng = ít hơn ----
  void drawTableGrid(int x0, int y0, int cols, int cw, int ch, int px, int py) {
    using namespace draw;
    const LinkInfo& L = link_;
    uint8_t ord[kLinkTables];
    const int n = L.nList < kLinkTables ? L.nList : kLinkTables;
    for (int i = 0; i < n; i++) ord[i] = (uint8_t)i;
    for (int i = 1; i < n; i++)   // xếp giảm dần theo số byte, cùng số byte thì theo mã bảng
      for (int j = i; j > 0 && (L.listLen[ord[j]] > L.listLen[ord[j - 1]] ||
                                (L.listLen[ord[j]] == L.listLen[ord[j - 1]] && L.listId[ord[j]] < L.listId[ord[j - 1]])); j--) {
        uint8_t t = ord[j]; ord[j] = ord[j - 1]; ord[j - 1] = t;
      }
    const int top = n ? L.listLen[ord[0]] : 0;
    for (int k = 0; k < n; k++) {
      const int i = ord[k];
      Rect r = {(int16_t)(x0 + (k % cols) * px), (int16_t)(y0 + (k / cols) * py), (int16_t)cw, (int16_t)ch};
      const uint32_t edge = (L.listLen[i] * 2 >= top) ? col::ACCENT : col::WARN;
      g_->fillSmoothRoundRect(r.x, r.y, r.w, r.h, 8, edge);
      g_->fillSmoothRoundRect(r.x + 2, r.y + 2, r.w - 4, r.h - 4, 6, (uint32_t)col::CARD);
      char s[12];
      snprintf(s, sizeof s, "%02X", L.listId[i]);
      if (ch >= 60) {   // ít bảng: ô lớn, số to
        num(g_, assets::NUM_M, s, r.x + (r.w - numWidth(assets::NUM_M, s)) / 2, r.y + ch / 2 - assets::NUM_M.h + 4, col::TEXT, col::CARD);
        snprintf(s, sizeof s, "%u byte", L.listLen[i]);
        asciiC(g_, assets::ASC_M, s, r.x + r.w / 2, r.y + ch / 2 + 12, col::MUTED, col::CARD);
      } else {
        asciiC(g_, assets::ASC_M, s, r.x + r.w / 2, r.y + 3, col::TEXT, col::CARD);
        snprintf(s, sizeof s, "%u byte", L.listLen[i]);
        asciiC(g_, assets::ASC_S, s, r.x + r.w / 2, r.y + r.h - assets::ASC_S.h - 2, col::MUTED, col::CARD);
      }
    }
  }
  void drawTableCounts(int x0, int y0, int cols, int cw, int px) {
    using namespace draw;
    const LinkInfo& L = link_;
    struct Cn { uint16_t lbl; uint16_t n; uint32_t c; };
    const Cn C[4] = {{assets::L_TB_DATA, L.nData, col::GOOD}, {assets::L_TB_EMPTY, L.nEmpty, col::MUTED},
                     {assets::L_TB_SILENT, L.nSilent, col::WARN}, {assets::L_TB_BAD, L.nBad, col::BAD}};
    for (int i = 0; i < 4; i++) {
      Rect r = {(int16_t)(x0 + (i % cols) * px), (int16_t)(y0 + (i / cols) * 58), (int16_t)cw, 52};
      card(r);
      g_->fillCircle(r.x + 11, r.y + 13, 4, C[i].c);
      labelAt(g_, C[i].lbl, r.x + 20, r.y + 6, col::MUTED, col::CARD);
      char s[8];
      snprintf(s, sizeof s, "%u", C[i].n);
      num(g_, assets::NUM_S, s, r.x + 20, r.y + r.h - assets::NUM_S.h - 7, col::TEXT, col::CARD);
    }
  }
  // cỡ ô theo số bảng đọc được, để lấp vừa phần màn còn lại
  // Byte thô của bảng phụ (bảng đã nhận nhưng không phải bảng chính); false nếu chưa có
  bool auxByte(uint8_t tbl, uint8_t off, uint8_t& out) const {
    for (int i = 0; i < link_.nAux && i < kLinkAux; i++)
      if (link_.auxId[i] == tbl && link_.auxLen[i] > off) { out = link_.auxData[i][off]; return true; }
    return false;
  }
  // Chi tiết: toàn bộ 13 đại lượng giải mã được. "~" = ước lượng (IAT, phun, đánh lửa) chưa kiểm chứng trên xe.
  void drawLinkDetailList(int x0, int y0, int cols, int cw, int rh) {
    using namespace draw;
    struct It { const char* name; char val[16]; bool ok; bool est; };
    It it[13];
    auto setv = [&](int i, const char* n, bool ok, const char* fmtS, float v, bool est) {
      it[i].name = n; it[i].ok = ok; it[i].est = est;
      if (ok) snprintf(it[i].val, sizeof it[i].val, fmtS, v); else snprintf(it[i].val, sizeof it[i].val, "--");
    };
    const Data& d = data_;
    auto sets = [&](int i, const char* n, bool ok, const char* str, bool est) {
      it[i].name = n; it[i].ok = ok; it[i].est = est;
      snprintf(it[i].val, sizeof it[i].val, "%s", ok ? str : "--");
    };
    auto mv = [&](Metric m) { return d.valid[m]; };
    char t[16];
    setv(0, "RPM", mv(M_RPM), "%.0f", d.v[M_RPM], false);
    setv(1, "TPS %", mv(M_TPS), "%.1f", d.v[M_TPS], false);
    setv(2, "TPS V", !isnan(d.tpsRaw) && d.connected, "%.2f", d.tpsRaw, false);
    fmt(M_ECT, d.v[M_ECT], mv(M_ECT), t, sizeof t); sets(3, cfg.fahrenheit ? "ECT F" : "ECT C", mv(M_ECT), t, false);
    setv(4, "ECT V", !isnan(d.ectV) && d.connected, "%.2f", d.ectV, false);
    fmt(M_IAT, d.v[M_IAT], mv(M_IAT), t, sizeof t); sets(5, cfg.fahrenheit ? "IAT F" : "IAT C", mv(M_IAT), t, true);
    setv(6, "IAT V", !isnan(d.iatV) && d.connected, "%.2f", d.iatV, true);
    setv(7, "VBAT V", mv(M_BATT), "%.1f", d.v[M_BATT], false);
    fmt(M_SPEED, d.v[M_SPEED], mv(M_SPEED), t, sizeof t); sets(8, cfg.mph ? "SPEED MPH" : "SPEED KMH", mv(M_SPEED), t, false);
    uint8_t b0 = 0, b1 = 0;
    const bool o2 = d.connected && auxByte(0x20, 0, b0);
    setv(9, "O2 V", o2, "%.2f", b0 * 5.0f / 256.0f, false);
    const bool st = d.connected && auxByte(0x20, 1, b1);
    setv(10, "STFT %", st, "%+.1f", (float)b1 - 128.0f, false);
    setv(11, "INJ RAW", mv(M_INJ), "%.0f", d.v[M_INJ] * 250.0f, true);   // đơn vị thô của ECU (ms / 0,004)
    setv(12, "IGN DEG", mv(M_IGN), "%.1f", d.v[M_IGN], true);
    for (int i = 0; i < 13; i++) {
      Rect r = {(int16_t)(x0 + (i % cols) * (cw + 4)), (int16_t)(y0 + (i / cols) * (rh + 4)), (int16_t)cw, (int16_t)rh};
      card(r);
      ascii(g_, assets::ASC_S, it[i].name, r.x + 8, r.y + 6, col::MUTED, col::CARD);
      char u[20];
      snprintf(u, sizeof u, "%s%s", (it[i].ok && it[i].est) ? "~" : "", it[i].val);
      num(g_, assets::NUM_S, u, r.x + 8, r.y + r.h - assets::NUM_S.h - 6, it[i].ok ? col::TEXT : col::DIM, col::CARD);
    }
    if (cols == 4) {   // ngang: ô cuối đứng một mình ở hàng thứ tư → ghi chú đặt cạnh nó, khỏi sát mép dưới (nơi có vạch vuốt)
      labelAt(g_, assets::L_DT_EST, x0 + cw + 4 + 12, y0 + 3 * (rh + 4) + (rh - 16) / 2, col::DIM, col::BG);
    } else {
      const int rows = (13 + cols - 1) / cols;   // bản dọc (2 cột) có 7 hàng, không phải 4
      labelAt(g_, assets::L_DT_EST, x0 + 2, y0 + rows * (rh + 4) + 2, col::DIM, col::BG);
    }
  }
  void drawLinkTables() { drawLinkDetailList(8, 78, 4, 113, 50); }
  void drawLinkTablesP() { drawLinkDetailList(8, 82, 2, 150, 40); }

  // ---- Mã lỗi: mỗi mã là một ô; chạm ô để mở bảng giải thích ----
  static const assets::Mask* dtcName(uint8_t main) {
    switch (main) {
      case 1: return &home::D_MAP;   case 7: return &home::D_ECT;   case 8: return &home::D_TPS;   case 9: return &home::D_IAT;
      case 11: return &home::D_VSS;  case 12: return &home::D_INJ;  case 19: return &home::D_CKP;  case 21: return &home::D_O2;
      case 23: return &home::D_O2H;  case 29: return &home::D_IACV; case 33: return &home::D_EEP;  case 54: return &home::D_BANK;
      default: return &home::D_UNKNOWN;
    }
  }
  const uint8_t* dtcAt(int sel) const { return (sel < 8) ? link_.dtcCur[sel & 7] : link_.dtcSto[sel & 7]; }
  void drawDtcColumn(Rect r, int c) {
    using namespace draw;
    const LinkInfo& L = link_;
    const bool live = (L.present && L.state == LS_CONNECTED);
    card(r);
    labelAt(g_, c == 0 ? assets::L_DT_CUR : assets::L_DT_STO, r.x + 12, r.y + 9, col::MUTED, col::CARD);
    const uint8_t n = c == 0 ? L.nDtcCur : L.nDtcSto;
    if (!L.dtcRead || !live) { labelC(g_, assets::L_DT_NOTREAD, r.x + r.w / 2, r.y + r.h / 2, col::DIM, col::CARD); return; }
    if (n == 0) { labelC(g_, assets::L_DT_NONE, r.x + r.w / 2, r.y + r.h / 2, col::GOOD, col::CARD); return; }
    for (int i = 0; i < n && i < 3; i++) {   // bố cục chỉ đủ 3 hàng; mã còn lại xem qua web/vết
      const uint8_t* d = (c == 0) ? L.dtcCur[i] : L.dtcSto[i];
      Rect t = {(int16_t)(r.x + 8), (int16_t)(r.y + 30 + i * 40), (int16_t)(r.w - 16), 36};
      const uint32_t edge = c == 0 ? col::BAD : col::WARN;
      g_->fillSmoothRoundRect(t.x, t.y, t.w, t.h, 8, edge);
      g_->fillSmoothRoundRect(t.x + 1, t.y + 1, t.w - 2, t.h - 2, 7, (uint32_t)col::TRACK);
      char s[12];
      snprintf(s, sizeof s, "%u-%u", d[0], d[1]);
      num(g_, assets::NUM_S, s, t.x + 12, t.y + (t.h - assets::NUM_S.h) / 2, edge, col::TRACK);
      iconAt(g_, assets::I_INFO, t.x + t.w - 28, t.y + 8, col::ACCENT, col::TRACK);
      addHit(t, A_DTC_INFO, c * 8 + i);
    }
  }
  void drawDtcPopup() {
    using namespace draw;
    const uint8_t* d = dtcAt(dtcSel_);
    nh_ = 0;   // bảng nổi: chặn mọi nút phía sau
    g_->fillRectAlpha(0, 0, curW(), curH(), 170, col::BG);
    const int w = portrait_ ? 304 : 420, h = 190;
    Rect b = {(int16_t)((curW() - w) / 2), (int16_t)((curH() - h) / 2), (int16_t)w, (int16_t)h};
    addHit({0, 0, (int16_t)curW(), (int16_t)curH()}, A_DTC_CLOSE);
    g_->fillSmoothRoundRect(b.x, b.y, b.w, b.h, 14, (uint32_t)col::ACCENT);
    g_->fillSmoothRoundRect(b.x + 1, b.y + 1, b.w - 2, b.h - 2, 13, (uint32_t)col::CARD_TOP);
    char s[12];
    snprintf(s, sizeof s, "%u-%u", d[0], d[1]);
    num(g_, assets::NUM_M, s, b.x + 18, b.y + 14, dtcSel_ < 8 ? col::BAD : col::WARN, col::CARD_TOP);
    const assets::Mask& nm = *dtcName(d[0]);
    mask(g_, nm, b.x + 18, b.y + 58, col::TEXT, col::CARD_TOP);
    const assets::Mask& hint = (d[0] == 33) ? home::D_HINT_ECU : home::D_HINT;
    mask(g_, hint, b.x + 18, b.y + 84, col::MUTED, col::CARD_TOP);
    mask(g_, home::D_REF, b.x + 18, b.y + 108, col::DIM, col::CARD_TOP);
    Rect ok = {(int16_t)(b.x + b.w - 130), (int16_t)(b.y + b.h - 48), 112, 36};
    g_->fillSmoothRoundRect(ok.x, ok.y, ok.w, ok.h, 8, (uint32_t)col::ACCENT);
    mask(g_, home::D_CLOSE, ok.x + (ok.w - home::D_CLOSE.w) / 2, ok.y + (ok.h - home::D_CLOSE.h) / 2, col::ON_ACCENT, col::ACCENT);
    addHit(ok, A_DTC_CLOSE);
  }
  bool dtcSelValid() const {
    if (dtcSel_ < 0 || !link_.present || link_.state != LS_CONNECTED || !link_.dtcRead) return false;
    return (dtcSel_ & 7) < (dtcSel_ < 8 ? link_.nDtcCur : link_.nDtcSto) && (dtcSel_ & 7) < kLinkDtc;
  }
  void drawLinkDtc() {
    const bool live = (link_.present && link_.state == LS_CONNECTED);
    drawDtcColumn({8, 80, 228, 162}, 0);
    drawDtcColumn({244, 80, 228, 162}, 1);
    linkButton({8, 252, 160, 36}, assets::L_BT_REREAD, A_LREAD, 0, col::ACCENT, live);
    draw::labelAt(g_, assets::L_DT_NOTE, 14, 298, col::DIM, col::BG);
    if (dtcSelValid()) drawDtcPopup();
  }
  void drawLinkDtcP() {
    const bool live = (link_.present && link_.state == LS_CONNECTED);
    drawDtcColumn({8, 82, 150, 170}, 0);
    drawDtcColumn({162, 82, 150, 170}, 1);
    linkButton({8, 264, 150, 34}, assets::L_BT_REREAD, A_LREAD, 0, col::ACCENT, live);
    draw::labelAt(g_, assets::L_DT_NOTE, 8, 312, col::DIM, col::BG);
    if (dtcSelValid()) drawDtcPopup();
  }

  // ---- Phân tích (ngang): lưới byte bên trái, chú giải và nút bên phải ----
  void drawLinkAnalyze() {
    using namespace draw;
    const LinkInfo& L = link_;
    const bool live = (L.present && L.state == LS_CONNECTED);
    uint16_t sl = !live ? assets::L_AN_NEEDCONN : (L.calState == 1 ? assets::L_AN_CAPTURING : (L.calState == 2 ? assets::L_AN_DONE : assets::L_AN_IDLE));
    labelAt(g_, sl, 10, 80, L.calState == 1 ? col::WARN : col::TEXT, col::BG);
    labelAt(g_, assets::L_AN_HOWTO1, 10, 100, col::MUTED, col::BG);
    labelAt(g_, assets::L_AN_HOWTO2, 10, 116, col::MUTED, col::BG);
    const int CW = 47, CH = 40;
    for (int i = 0; i < kLinkBytes; i++) {
      Rect r = {(int16_t)(10 + (i % 6) * (CW + 3)), (int16_t)(138 + (i / 6) * (CH + 3)), CW, CH};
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
    // cột phải
    const int X = 318;
    struct Lg { uint16_t lbl; uint32_t c; };
    const Lg G[4] = {{assets::L_CL_FOLLOW, mix888(col::GOOD, col::CARD, 0.38f)}, {assets::L_CL_ANTI, mix888(col::WARN, col::CARD, 0.38f)},
                     {assets::L_CL_CONST, col::CARD}, {assets::L_CL_VARY, mix888(col::ACCENT, col::CARD, 0.32f)}};
    for (int i = 0; i < 4; i++) {
      const int y = 140 + i * 19;
      g_->fillRoundRect(X, y + 1, 10, 10, 2, G[i].c);
      g_->drawRoundRect(X, y + 1, 10, 10, 2, col::BORDER);
      labelAt(g_, G[i].lbl, X + 16, y, col::MUTED, col::BG);
    }
    if (L.calState != 0) {
      char s[24];
      snprintf(s, sizeof s, "%u", L.calFrames);
      labelAt(g_, assets::L_AN_FRAMES, X, 217, col::MUTED, col::BG);
      ascii(g_, assets::ASC_M, s, X + label(assets::L_AN_FRAMES).w + 6, 215, col::TEXT, col::BG);
      snprintf(s, sizeof s, "%lu s", (unsigned long)L.calSec);
      asciiR(g_, assets::ASC_M, s, 470, 215, col::MUTED, col::BG);
    }
    linkButton({(int16_t)X, 234, 154, 34}, L.calState == 1 ? assets::L_BT_STOP : assets::L_BT_START, A_LCAL, 0,
               L.calState == 1 ? col::WARN : col::ACCENT, live);
    linkButton({(int16_t)X, 274, 74, 34}, assets::L_BT_LOGSAVE, A_LLOGSAVE, 0, col::BORDER, true);
    linkButton({(int16_t)(X + 80), 274, 74, 34}, assets::L_BT_LOGDUMP, A_LLOGDUMP, 0, col::BORDER, true);
    if (toast_ != TOAST_NONE) {
      uint16_t tl = toast_ == TOAST_LOG_SAVED ? assets::L_LG_SAVED : (toast_ == TOAST_LOG_FAIL ? assets::L_LG_FAIL : assets::L_LG_SENT);
      labelAt(g_, tl, 10, 310, toast_ == TOAST_LOG_FAIL ? col::BAD : col::GOOD, col::BG);
    }
  }
