// link_page_body.h - phần THÂN của class ui::App (được #include bên trong class ở ui.h; KHÔNG include ở nơi khác, nên không có #pragma once).
// (Đuôi .h thay vì .inc vì Arduino IDE chỉ chép các đuôi .h/.cpp vào thư mục build.)
// Trang "Kết nối ECU": màn Tổng quan (vòng trạng thái, tiêu đề, ô ba thông số, nút) và màn Bảng (13 đại lượng giải mã). Chỉ đọc LinkInfo (link_), không biết lõi giao thức.
// Nền là ảnh 480x320 (logo, vạch ngăn đầu trang nằm sẵn trong ảnh); chữ/icon pha thẳng lên nền (draw::sceneOn), xem sceneBg().
// Nguyên tắc hiển thị: số liệu có nguồn từ bố cục chưa kiểm trên xe luôn gắn nhãn "ứng viên" (màu vàng); chỉ tô "đã đối chiếu" khi bố cục có mức CONFIRMED (log xe thật).

  // ---- nút chữ ----
  void linkButton(Rect r, uint16_t lbl, Act a, int arg, uint32_t edge, bool enabled) {
    using namespace draw;
    card(r, enabled ? edge : col::BORDER, 16);
    labelIn(g_, lbl, r, enabled ? col::TEXT : col::DIM, col::CARD);
    if (enabled) addHit(r, a, arg);
  }
  void asciiBox(Rect r, const char* txt, bool dim) {
    using namespace draw;
    card(r, col::BORDER, 10);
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
    sceneBg(0);
    // đầu trang: chấm trạng thái + tên trang (logo và vạch ngăn nằm trong ảnh nền), wifi và bánh răng bên phải
    const LinkInfo& L = link_;
    const uint8_t st = L.present ? L.state : (uint8_t)LS_IDLE;
    const uint32_t SC[5] = {col::DIM, col::WARN, col::OKC, col::WARN, col::BAD};
    g_->fillSmoothCircle(137, 25, 6, (uint32_t)SC[st < 5 ? st : 0]);
    labelAt(g_, assets::L_LK_TITLE, 152, 25 - label(assets::L_LK_TITLE).h / 2, col::TEXT, col::BG);
    const bool wf = net_.present && (net_.wifiState == NWS_OK || net_.wifiState == NWS_AP);
    iconAt(g_, assets::I_WIFI, 398, 15, wf ? col::TEXT : col::DIM, col::BG);
    iconAt(g_, assets::I_GEAR, 437, 15, col::TEXT, col::BG);
    drawClockR(388, 16, col::MUTED);
    addHit({0, 0, 100, 46}, A_BACK);              // logo: về trang trước
    addHit({384, 2, 44, 44}, A_NET_OPEN, NT_WIFI);
    addHit({428, 2, 50, 44}, A_SETTINGS);
    switch (ltab_) {
      case LT_TABLES: drawLinkTables(); break;
      default: drawLinkOverview(); break;
    }
  }

  // vòng tròn trạng thái có quầng sáng mờ; trả về không gian bên trong để vẽ dấu
  void linkRing(int cx, int cy, int r, uint32_t c) {
    using namespace draw;
    g_->fillSmoothCircle(cx, cy, r + 7, (uint32_t)mix888(c, col::BG, 0.06f));
    g_->fillSmoothCircle(cx, cy, r + 4, (uint32_t)mix888(c, col::BG, 0.13f));
    g_->fillSmoothCircle(cx, cy, r, (uint32_t)c);
    g_->fillSmoothCircle(cx, cy, r - 3, (uint32_t)mix888(c, col::BG, 0.10f));
  }

  // ---------------------------------------------------------------- Tổng quan ----------
  void drawLinkOverview() {
    using namespace draw;
    const LinkInfo& L = link_;
    const uint8_t st = L.present ? L.state : (uint8_t)LS_IDLE;
    const int cx = 240, cy = 92, R = 32;
    char b[40];

    // vòng trạng thái + dấu bên trong
    if (st == LS_CONNECTED) {
      linkRing(cx, cy, R, col::OKC);
      g_->drawWideLine(cx - 12, cy + 1, cx - 4, cy + 9, 2.6f, (uint32_t)col::TEXT);
      g_->drawWideLine(cx - 4, cy + 9, cx + 13, cy - 10, 2.6f, (uint32_t)col::TEXT);
    } else if (st == LS_PROBING) {
      float f = 0;
      if (L.stage == LG_TABLES && L.tblTotal) f = (float)L.tblDone / L.tblTotal;
      else if (L.stage <= LG_WAKE && L.attemptMax) f = (float)L.attempt / L.attemptMax;
      else f = 0.05f * L.stage;
      f = f < 0.02f ? 0.02f : (f > 1 ? 1 : f);
      linkRing(cx, cy, R, mix888(col::WARN, col::BG, 0.35f));
      g_->fillArc(cx, cy, R - 3, R, 270, 270 + (int)(360 * f), (uint32_t)col::WARN);
      snprintf(b, sizeof b, "%d", (int)(f * 100 + 0.5f));
      const int nw = numWidth(assets::NUM_S, b), uw = label(assets::L_UNIT_PCT).w + 2, x0 = cx - (nw + uw) / 2;
      num(g_, assets::NUM_S, b, x0, cy - assets::NUM_S.h / 2, col::TEXT, col::BG);
      labelAt(g_, assets::L_UNIT_PCT, x0 + nw + 2, cy - label(assets::L_UNIT_PCT).h / 2 + 1, col::MUTED, col::BG);
    } else if (st == LS_IDLE) {
      linkRing(cx, cy, R, col::DIM);
      iconAt(g_, assets::I_LINK, cx - 12, cy - 12, col::MUTED, col::BG);
    } else {   // mất kết nối / không dò được
      const uint32_t c = (st == LS_LOST) ? col::WARN : col::BAD;
      linkRing(cx, cy, R, c);
      g_->drawWideLine(cx - 10, cy - 10, cx + 10, cy + 10, 2.6f, (uint32_t)col::TEXT);
      g_->drawWideLine(cx - 10, cy + 10, cx + 10, cy - 10, 2.6f, (uint32_t)col::TEXT);
    }

    // tiêu đề theo trạng thái
    static const uint16_t HL[5] = {assets::L_LK_H_IDLE, assets::L_LK_H_PROBE, assets::L_LK_H_OK, assets::L_LK_H_LOST, assets::L_LK_H_FAIL};
    labelC(g_, HL[st < 5 ? st : 0], cx, 136, col::TEXT, col::BG);

    // dòng phụ: tên ECU / giai đoạn đang chạy / lý do thất bại
    if (st == LS_CONNECTED) {
      const char* nm = L.ecmLabel[0] ? L.ecmLabel : (L.profileId[0] ? L.profileId : "--");
      snprintf(b, sizeof b, "ECU: %s", nm);
      asciiC(g_, assets::ASC_M, b, cx, 164, col::MUTED, col::BG);
    } else if (st == LS_PROBING) {
      static const uint16_t GL[5] = {assets::L_SG_PRE, assets::L_SG_WAKE, assets::L_SG_ID, assets::L_SG_TBL, assets::L_SG_LAYOUT};
      const int s = L.stage >= 1 && L.stage <= 5 ? L.stage - 1 : 0;
      labelC(g_, GL[s], cx, 164, col::MUTED, col::BG);
    } else if (st == LS_FAILED || st == LS_LOST) {
      static const uint16_t FL[6] = {assets::L_FR_NORESP, assets::L_FR_STUCK, assets::L_FR_BUSY, assets::L_FR_NORESP, assets::L_FR_ABORT, assets::L_FR_BLOCK};
      labelC(g_, FL[L.fail < 6 ? L.fail : 0], cx, 164, col::MUTED, col::BG);
    }

    // dòng nhận định độ tin cậy (không bỏ: số liệu chưa đối chiếu trên xe phải gắn nhãn)
    {
      uint16_t lb = 0;
      uint32_t lc = col::MUTED;
      bool dot = false;
      if (L.present && L.simulated) { lb = assets::L_LS_SIM; lc = col::WARN; }
      else if (st == LS_IDLE && cfg.demo) { /* chữ "đang thử" riêng bên dưới */ }
      else if (st == LS_CONNECTED && L.layoutId[0]) {
        if (L.nConfirmed > 0 && L.nCandidate == 0) lb = assets::L_VD_VERIF;
        else { lb = L.nConfirmed > 0 ? assets::L_VD_MIXED : assets::L_VD_CONF; lc = col::WARN; dot = true; }
      } else if (st == LS_CONNECTED && L.verdict == LV_NONE) { lb = assets::L_VD_NONE; lc = col::BAD; }
      if (lb) {
        const int w = label(lb).w + (dot ? 12 : 0), x0 = cx - w / 2;
        if (dot) g_->fillSmoothCircle(x0 + 3, 187, 3, (uint32_t)col::WARN);
        labelAt(g_, lb, x0 + (dot ? 12 : 0), 181, lc, col::BG);
      } else if (st == LS_IDLE && cfg.demo) {
        mask(g_, home::V_TRYING, cx - home::V_TRYING.w / 2, 181, col::WARN, col::BG);
      }
    }

    // ô ba thông số (chạm để xem bảng) hoặc gợi ý kiểm tra khi dò không được
    if (st == LS_CONNECTED || st == LS_PROBING) {
      const Rect r = {44, 204, 392, 50};
      card(r, col::BORDER, 22);
      struct Cell { uint8_t ico; uint16_t lbl; };
      static const Cell C[3] = {{assets::I_CAR, assets::L_LK_C_PROTO}, {assets::I_SPEED, assets::L_LK_C_SPEED}, {assets::I_TIMER, assets::L_LK_C_TIME}};
      char v[3][16];
      snprintf(v[0], 16, "K-Line");
      snprintf(v[1], 16, "10400 bps");
      snprintf(v[2], 16, "%02lu:%02lu:%02lu", (unsigned long)(L.elapsedSec / 3600), (unsigned long)(L.elapsedSec / 60 % 60), (unsigned long)(L.elapsedSec % 60));
      static const int16_t CX[3] = {62, 188, 308};
      for (int i = 0; i < 3; i++) {
        const int x = CX[i];
        iconAt(g_, C[i].ico, x, r.y + (r.h - icon(C[i].ico).h) / 2, col::TEXT, col::CARD);
        labelAt(g_, C[i].lbl, x + 36, r.y + 9, col::MUTED, col::CARD);
        ascii(g_, assets::ASC_M, v[i], x + 36, r.y + 26, col::TEXT, col::CARD);
      }
      if (st == LS_CONNECTED) {
        iconAt(g_, assets::I_CHEV, 408, r.y + 15, col::DIM, col::CARD);
        addHit(r, A_LTAB, LT_TABLES);
      }
    } else if (st == LS_FAILED) {
      static const uint16_t FH[3] = {assets::L_FH_1, assets::L_FH_2, assets::L_FH_3};
      for (int i = 0; i < 3; i++) {
        const int yy = 204 + i * 17;
        g_->fillSmoothCircle(66, yy + 7, 2, (uint32_t)col::WARN);
        labelAt(g_, FH[i], 76, yy, col::MUTED, col::BG);
      }
    }

    // nút
    if (st == LS_PROBING) {
      linkButton({165, 268, 150, 34}, assets::L_BT_CANCEL, A_LCANCEL, 0, col::BAD, true);
    } else if (st == LS_CONNECTED) {
      const Rect rd = {84, 268, 150, 34}, rs = {246, 268, 150, 34};
      card(rd, col::BORDER, 16);
      const int w = label(assets::L_BT_DISC).w + 28;
      iconAt(g_, assets::I_LINK, rd.x + (rd.w - w) / 2, rd.y + 5, col::TEXT, col::CARD);
      labelAt(g_, assets::L_BT_DISC, rd.x + (rd.w - w) / 2 + 28, rd.y + (rd.h - label(assets::L_BT_DISC).h) / 2, col::TEXT, col::CARD);
      addHit(rd, A_LDISC);
      g_->fillSmoothRoundRect(rs.x, rs.y, rs.w, rs.h, 16, (uint32_t)col::ACCENT);
      labelIn(g_, assets::L_BT_SHOWDATA, rs, col::ON_ACCENT, col::ACCENT);
      addHit(rs, A_LSHOW);
    } else {
      const bool first = (st == LS_IDLE && !cfg.demo && L.stage == LG_NONE) || cfg.demo;
      const Rect rc = {84, 268, 150, 34};
      g_->fillSmoothRoundRect(rc.x, rc.y, rc.w, rc.h, 16, (uint32_t)col::ACCENT);
      labelIn(g_, first ? assets::L_BT_CONNECT : assets::L_BT_RECONNECT, rc, col::ON_ACCENT, col::ACCENT);
      addHit(rc, A_LCONNECT);
      linkButton({246, 268, 150, 34}, assets::L_BT_HOME, A_LHOME, 0, col::BORDER, true);
    }
  }

  // ---------------------------------------------------------------- Bảng ----------

  // ---------------------------------------------------------------- Bố cục ----------

  // ---------------------------------------------------------------- Mã lỗi ----------

  // ---------------------------------------------------------------- Phân tích ----------
