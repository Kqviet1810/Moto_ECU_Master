// home_net_body.h - phần THÂN của class ui::App (được #include bên trong class ở ui.h; KHÔNG include ở nơi khác, nên không có #pragma once).
// Các trang: màn hình mở đầu (P_HOME: cắm giắc → nhấn BẮT ĐẦU), chọn xe (P_VEH), thiết bị và kết nối (P_NET: đường truyền, WiFi nhà,
// ghép nối bằng QR, thông tin) và bàn phím nhập tên/mật khẩu WiFi (P_KEYS).
// Chỉ đọc NetInfo (net_) và gửi NetEdit lại cho file .ino; không biết gì về WiFi/Bluetooth/USB thật.
// Chữ ASCII (Bluetooth, WiFi, USB, tên xe, SSID, IP...) vẽ bằng phông ASCII dựng sẵn; chữ tiếng Việt là nhãn (assets.h).

  // ---------------------------------------------------------------- tiện ích dùng chung ----------
  static const char* modelName(uint8_t m) { return m == 1 ? "Air Blade" : (m == 2 ? "Vision" : ""); }

  void drawSubHeader(uint16_t titleLbl, bool back = true) {
    using namespace draw;
    nh_ = 0;
    g_->fillScreen(col::BG);
    if (back) { drawBackBtn(); addHit({0, 0, 124, 40}, A_BACK); }
    labelC(g_, titleLbl, portrait_ ? 206 : 240, 8, col::TEXT, col::BG);
    if (!portrait_) drawClockR(470, 10, col::MUTED);   // bản dọc: tiêu đề sát mép phải, bỏ giờ ở trang con
    g_->drawFastHLine(0, 35, curW(), col::BORDER);
  }

  struct SegOpt {
    uint16_t lbl;       // nhãn tiếng Việt (nếu txt == nullptr)
    const char* txt;   // chữ ASCII
  };
  // nút chọn nhiều ngả (n = 2..4)
  void segN(Rect r, const SegOpt* o, int n, int sel, Act a) {
    using namespace draw;
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 10, col::TRACK);
    int w = r.w / n;
    for (int i = 0; i < n; i++) {
      Rect ri = {(int16_t)(r.x + i * w), r.y, (int16_t)(i == n - 1 ? r.w - i * w : w), r.h};
      bool on = (i == sel);
      if (on) g_->fillRoundRect(ri.x + 2, ri.y + 2, ri.w - 4, ri.h - 4, 9, col::ACCENT);
      uint32_t fg = on ? col::ON_ACCENT : col::MUTED, bg = on ? col::ACCENT : col::TRACK;
      if (o[i].txt) asciiC(g_, assets::ASC_M, o[i].txt, ri.x + ri.w / 2, ri.y + (ri.h - assets::ASC_M.h) / 2, fg, bg);
      else labelIn(g_, o[i].lbl, ri, fg, bg);
      addHit(ri, a, i);
    }
  }
  void chip(Rect r, const char* txt, uint16_t lbl, bool sel, Act a, int arg) {
    using namespace draw;
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 11, sel ? col::ACCENT : col::TRACK);
    uint32_t fg = sel ? col::ON_ACCENT : col::TEXT, bg = sel ? col::ACCENT : col::TRACK;
    if (txt) asciiC(g_, assets::ASC_M, txt, r.x + r.w / 2, r.y + (r.h - assets::ASC_M.h) / 2, fg, bg);
    else labelIn(g_, lbl, r, fg, bg);
    addHit(r, a, arg);
  }
  void card(Rect r, uint32_t edge = col::BORDER, int rad = 12) {
    g_->fillRoundRect(r.x, r.y, r.w, r.h, rad, col::CARD);
    g_->drawRoundRect(r.x, r.y, r.w, r.h, rad, edge);
  }

  void initDraft() {
    dBle_ = net_.ble ? 1 : 0;
    dWifi_ = (int8_t)net_.wifi;
    dUsb_ = (int8_t)net_.usb;
    dDev_ = net_.devlink ? 1 : 0;
    dSsidSet_ = dPassSet_ = false;
    dSsid_[0] = dPass_[0] = 0;
    pairConfirm_ = false;
  }
  // Chỉ đổi cổng USB mới phải khởi động lại; WiFi, DevLink và Bluetooth áp dụng ngay.
  bool netNeedsReboot() const { return dUsb_ != (int8_t)net_.usb; }
  bool netDirty() const {
    if (applyAt_ && nowMs_ - applyAt_ < 1000) return false;   // vừa áp dụng ngay: chờ trạng thái thật cập nhật
    return dBle_ != (net_.ble ? 1 : 0) || dWifi_ != (int8_t)net_.wifi || dUsb_ != (int8_t)net_.usb || dDev_ != (net_.devlink ? 1 : 0) ||
           dSsidSet_ || dPassSet_;
  }
  bool netValid() const {
    if (dWifi_ != NWM_STA) return true;
    const char* ssid = dSsidSet_ ? dSsid_ : net_.ssid;
    if (!ssid[0]) return false;
    if (dPassSet_) return strlen(dPass_) >= 8;
    return net_.passSet;
  }

  uint32_t homeSig() const {
    uint32_t h = (uint32_t)(clockShown() ? clockMinutes() : -1) * 31u + chipState();
    h = h * 31u + cfg.realKline;
    h = h * 31u + cfg.hintYear;
    h = h * 31u + cfg.hintModel;
    h = h * 31u + (uint32_t)(net_.present + net_.ble * 2 + net_.wifi * 4 + net_.usb * 16 + net_.wifiState * 64);
    h = h * 31u + (link_.present ? link_.state : 0) * 7u;
    h = h * 31u + (nudgeVisible() ? 1u : 0u) + (sheetVisible() ? 2u : 0u) + (noticeVisible() ? 4u : 0u);
    return h;
  }
  uint32_t netSig() const {
    uint32_t h = 2166136261u;
    auto mix = [&h](uint32_t v) { h = (h ^ v) * 16777619u; };
    mix(net_.present); mix(net_.ble); mix(net_.devlink); mix(net_.wifi); mix(net_.usb); mix(net_.wifiState); mix(net_.passSet);
    for (const char* p = net_.key; *p; p++) mix((uint8_t)*p);   // đổi mã ghép nối không khởi động lại: phải vẽ lại mã QR
    for (const char* p = net_.ip; *p; p++) mix((uint8_t)*p);
    if (page_ == P_NET && netTab_ == NT_INFO) {
      mix(net_.heap / 1024); mix(net_.heapMin / 1024); mix(net_.psram / 1024); mix(net_.uptime); mix(net_.clients);
    }
    return h;
  }

  void drawReboot() {
    using namespace draw;
    if (portrait_) { drawRebootP(); return; }
    g_->fillScreen(col::BG);
    iconAt(g_, assets::I_GEAR, 240 - 10, 120, col::MUTED, col::BG);
    labelC(g_, assets::L_NT_REBOOT, 240, 154, col::TEXT, col::BG);
    labelC(g_, assets::L_NT_NOTE, 240, 184, col::DIM, col::BG);
  }

  // ---------------------------------------------------------------- màn hình mở đầu ----------
  // ---------------------------------------------------------------- thiết bị và kết nối ----------




  void fieldBox(Rect r, const char* val, bool secret, bool saved) {
    using namespace draw;
    card(r, col::BORDER, 11);
    if (val[0]) {
      char b[66];
      if (secret) { size_t n = strlen(val); if (n > 64) n = 64; memset(b, '*', n); b[n] = 0; }
      else snprintf(b, sizeof b, "%s", val);
      ascii(g_, assets::ASC_M, b, r.x + 12, r.y + (r.h - assets::ASC_M.h) / 2, col::TEXT, col::CARD);
    } else if (saved) {
      ascii(g_, assets::ASC_M, "********", r.x + 12, r.y + (r.h - assets::ASC_M.h) / 2, col::DIM, col::CARD);
    } else {
      labelAt(g_, assets::L_NT_TAP, r.x + 12, r.y + (r.h - label(assets::L_NT_TAP).h) / 2, col::DIM, col::CARD);
    }
    iconAt(g_, assets::I_CHEV, r.x + r.w - 28, r.y + (r.h - 20) / 2, col::DIM, col::CARD);
  }


  // mã QR trắng đen có viền trắng (đủ "vùng yên tĩnh" cho camera điện thoại)
  void qrBox(const char* text, int x, int y, int w) {
    g_->fillRoundRect(x - 6, y - 6, w + 12, w + 12, 11, 0xFFFFFF);
    g_->qrcode(text, x, y, w, 1);
  }


  // ---------------------------------------------------------------- trang Lưu trữ ----------
  void stOpenTab() {
    stVid_[0] = 0;
    stVehSkip_ = stSesSkip_ = 0;
    stConfirm_ = 0;
    stQuery(SQ_QUERY);
  }
  // Gửi yêu cầu kèm vị trí đang xem. Yêu cầu trước chưa được lấy thì bị thay: truy vấn thì thay được, thao tác sửa / xóa thì không bị mất vì
  // .ino lấy yêu cầu mỗi khung hình (20 ms) còn người dùng không thể chạm nhanh hơn thế.
  void stQuery(uint8_t kind) {
    stReq_.kind = kind;
    if (kind == SQ_QUERY) { stReq_.seq = 0; stReq_.arg = 0; stReq_.vid[0] = 0; }
    stReq_.vehSkip = stVehSkip_;
    stReq_.sesSkip = stSesSkip_;
    snprintf(stReq_.openVid, sizeof stReq_.openVid, "%s", stVid_);
    stPending_ = true;
    stQueryAt_ = nowMs_;
  }
  uint32_t stSig() const {
    uint32_t h = 2166136261u;
    auto mix = [&h](uint32_t v) { h = (h ^ v) * 16777619u; };
    mix(stv_.present); mix(stv_.ready); mix(stv_.onSd); mix(stv_.rec); mix(stv_.recSim); mix(stv_.saveFail);
    mix(stv_.totalMb); mix(stv_.freeMb); mix(stv_.veh); mix(stv_.ses); mix(stv_.unm); mix(stv_.nVeh); mix(stv_.vehMore); mix(stv_.nSes); mix(stv_.sesMore);
    for (int i = 0; i < stv_.nVeh; i++) { mix(stv_.vrow[i].sessions); for (const char* p = stv_.vrow[i].name; *p; p++) mix((uint8_t)*p); }
    for (int i = 0; i < stv_.nSes; i++) { mix(stv_.srow[i].seq); mix(stv_.srow[i].pinned); mix(stv_.srow[i].result); mix(stv_.srow[i].durS); }
    mix(stConfirm_);
    return h;
  }
  static void fmtGb(char* out, size_t n, uint32_t mb) {
    if (mb >= 1024) snprintf(out, n, "%u.%u GB", (unsigned)(mb / 1024), (unsigned)(mb % 1024 * 10 / 1024));
    else snprintf(out, n, "%u MB", (unsigned)mb);
  }
  static void fmtDur(char* out, size_t n, uint32_t s) {
    if (s >= 3600) snprintf(out, n, "%uh%02um", (unsigned)(s / 3600), (unsigned)(s / 60 % 60));
    else if (s >= 60) snprintf(out, n, "%um%02us", (unsigned)(s / 60), (unsigned)(s % 60));
    else snprintf(out, n, "%us", (unsigned)s);
  }
  void smallBtn(Rect r, uint16_t lbl, const char* txt, uint32_t edge, Act a, int arg, bool enabled = true) {
    using namespace draw;
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 10, col::CARD);
    g_->drawRoundRect(r.x, r.y, r.w, r.h, 10, enabled ? edge : col::BORDER);
    uint32_t fg = enabled ? col::TEXT : col::DIM;
    if (txt) asciiC(g_, assets::ASC_M, txt, r.x + r.w / 2, r.y + (r.h - assets::ASC_M.h) / 2, fg, col::CARD);
    else labelIn(g_, lbl, r, fg, col::CARD);
    if (enabled) addHit(r, a, arg);
  }





  // ---------------------------------------------------------------- điều khoản sử dụng ----------
  // Bản rút gọn 9 điều (docs/18). NHÁP, chưa luật sư duyệt; chữ nằm trong assets (TM_*), sinh bởi ui_extra.py.
  static constexpr int TERMS_N = 9, TERMS_PER = 3, TERMS_PAGES = TERMS_N / TERMS_PER;
  // nút chữ có nền/viền tuỳ chọn (thanh nhắc, màn hình cam kết, hộp xác nhận)
  void pillBtn(Rect r, uint16_t lbl, uint32_t fill, uint32_t edge, uint32_t fg, Act a, int arg = 0, bool enabled = true) {
    using namespace draw;
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 11, fill);
    g_->drawRoundRect(r.x, r.y, r.w, r.h, 11, edge);
    labelIn(g_, lbl, r, fg, fill);
    if (enabled) addHit(r, a, arg);
  }
  // ---- màn chào (V1.1.1) ----
  // Nền đen cố định. Trình tự (tổng ~2,3 s): logo ỐC hiện dần → khẩu hiệu giữa hai vạch mảnh và số phiên bản hiện dần → thanh tiến trình mảnh chạy đầy.
  // Mỗi khung chỉ vẽ lại phần vừa đổi và chỉ đẩy đúng vùng đó ra panel (logo ~300x163, thanh ~220x10), nên mượt dù SPI chỉ 40 MHz.
  // Số phiên bản vẽ lúc chạy từ FW_VER (MotoECU.ino kiểm static_assert khớp kFwVersion), không in sẵn vào ảnh.
  int BAR_X = 140, BAR_Y = 262, BAR_W = 200, BAR_H = 4;
  int SPL_LX = 90, SPL_LY = 44, SPL_TY = 222, SPL_VY = 292;
  int8_t splLs_ = -1, splTs_ = -1;   // bậc hiện dần đã vẽ của logo / của khẩu hiệu+phiên bản
  void splashGeom() {
    if (portrait_) { SPL_LX = (PW - oc::SPLASH.w) / 2; SPL_LY = 110; SPL_TY = 292; BAR_W = 200; BAR_X = (PW - BAR_W) / 2; BAR_Y = 346; SPL_VY = 440; }
    else           { SPL_LX = (SCR_W - oc::SPLASH.w) / 2; SPL_LY = 40; SPL_TY = 218; BAR_W = 220; BAR_X = (SCR_W - BAR_W) / 2; BAR_Y = 262; SPL_VY = 292; }
  }
  static float easeInOut(float x) { x = x < 0 ? 0 : (x > 1 ? 1 : x); return x * x * (3.0f - 2.0f * x); }
  static float splashProgress(uint32_t t) { return t <= 500 ? 0.0f : easeInOut((t - 500) / 1800.0f); }
  void splashBar(float p) {
    g_->fillRect(BAR_X - 2, BAR_Y - 2, BAR_W + 4, BAR_H + 4, (uint32_t)0x000000);
    g_->fillSmoothRoundRect(BAR_X, BAR_Y, BAR_W, BAR_H, 2, (uint32_t)0x1B232D);                   // rãnh
    int fw = (int)lroundf(p * BAR_W);
    if (fw > 0) {
      g_->setClipRect(BAR_X, BAR_Y, fw, BAR_H);
      g_->fillSmoothRoundRect(BAR_X, BAR_Y, BAR_W, BAR_H, 2, (uint32_t)0x3FA9F5);                 // phần đã chạy
      g_->clearClipRect();
    }
  }
  // khẩu hiệu + số phiên bản, hiện dần theo bậc 1..3 (3 = đủ màu)
  void splashCaption(int step) {
    using namespace draw;
    const float v = step >= 3 ? 1.0f : step / 3.0f;
    const uint32_t tag = mix888(col::MUTED, 0x000000, v), ver = mix888(col::DIM, 0x000000, v);
    const int cx = curW() / 2;
    const assets::Mask& tg = home::T_TAG;
    g_->fillRect(0, SPL_TY - 2, curW(), tg.h + 6, (uint32_t)0x000000);
    mask(g_, tg, cx - tg.w / 2, SPL_TY, tag, 0x000000);
    const int gap = tg.w / 2 + 10, len = portrait_ ? 20 : 34;
    const uint32_t ln = mix888(col::BORDER, 0x000000, v);
    g_->drawFastHLine(cx - gap - len, SPL_TY + 7, len, ln);
    g_->drawFastHLine(cx + gap, SPL_TY + 7, len, ln);
    char t[16];
    snprintf(t, sizeof t, "V%s", FW_VER);
    g_->fillRect(0, SPL_VY - 2, curW(), assets::ASC_S.h + 4, (uint32_t)0x000000);
    asciiC(g_, assets::ASC_S, t, cx, SPL_VY, ver, 0x000000);
  }
  // vẽ khung màn chào ở thời điểm t (ms kể từ lúc bắt đầu); full = vẽ lại cả màn (đã xoá nền), ngược lại chỉ vẽ phần đổi và đánh dấu vùng cần đẩy
  void splashPaint(uint32_t t, bool full) {
    using namespace draw;
    int ls = t < 120 ? 0 : (int)((t - 120) / 70);
    if (ls > 8) ls = 8;
    int ts = t < 760 ? 0 : (int)((t - 760) / 90) + 1;
    if (ts > 3) ts = 3;
    if (full) { splLs_ = -1; splTs_ = -1; }
    if (ls > 0 && ls != splLs_) {
      splLs_ = (int8_t)ls;
      ocimg(g_, oc::SPLASH, SPL_LX, SPL_LY, 0x000000, ls >= 8 ? 1.0f : ls / 8.0f);
      if (!full) addDirty({(int16_t)SPL_LX, (int16_t)SPL_LY, (int16_t)oc::SPLASH.w, (int16_t)oc::SPLASH.h});
    }
    if (ts > 0 && ts != splTs_) {
      splTs_ = (int8_t)ts;
      splashCaption(ts);
      if (!full) {
        addDirty({0, (int16_t)(SPL_TY - 2), (int16_t)curW(), 22});
        addDirty({0, (int16_t)(SPL_VY - 2), (int16_t)curW(), (int16_t)(assets::ASC_S.h + 4)});
      }
    }
    splashBar(splashProgress(t));
    if (!full) addDirty({(int16_t)(BAR_X - 2), (int16_t)(BAR_Y - 2), (int16_t)(BAR_W + 4), (int16_t)(BAR_H + 4)});
  }
  void drawSplash() {
    splashGeom();
    nh_ = 0;
    g_->fillScreen((uint32_t)0x000000);
    uint32_t t = nowMs_ - splashAt_;
    if (t > 2300) t = 2300;
    splashPaint(t, true);
    splashDone_ = false;
  }
  void renderSplash() {
    if (splashDone_) return;
    splashGeom();
    if (nowMs_ - splashFrameAt_ < 16) return;   // theo nhịp loop(), tối đa ~60 khung/s
    splashFrameAt_ = nowMs_;
    uint32_t t = nowMs_ - splashAt_;
    if (t >= 2300) { t = 2300; splashDone_ = true; }   // khung cuối: thanh đầy
    splashPaint(t, false);
  }
  // hộp nhắc điều khoản: nổi lên trên màn hình mở đầu (nền mờ đi), bấm Đọc điều khoản mới mở các điều
  void drawTermsSheet() {
    using namespace draw;
    if (portrait_) { drawTermsSheetP(); return; }
    g_->fillRectAlpha(0, 0, SCR_W, SCR_H, 170, col::BG);
    addHit({0, 0, SCR_W, SCR_H}, A_NONE);   // chặn chạm xuống các nút phía sau
    Rect b = {40, 88, 400, 144};
    g_->fillRoundRect(b.x, b.y, b.w, b.h, 16, col::CARD_TOP);
    g_->drawRoundRect(b.x, b.y, b.w, b.h, 16, col::BORDER);
    iconAt(g_, assets::I_INFO, b.x + 20, b.y + 18, col::ACCENT, col::CARD_TOP);
    labelAt(g_, assets::L_FR_TITLE, b.x + 52, b.y + 18, col::TEXT, col::CARD_TOP);
    labelAt(g_, assets::L_FR_TEXT, b.x + 20, b.y + 54, col::MUTED, col::CARD_TOP);
    pillBtn({(int16_t)(b.x + b.w - 18 - 170), (int16_t)(b.y + b.h - 18 - 38), 170, 38}, assets::L_FR_READ, col::ACCENT, col::ACCENT, col::ON_ACCENT, A_SHEET_READ);
  }
  // thanh nhắc WiFi: nằm trên cùng màn hình mở đầu, che thẻ "Chuẩn bị"; nút Để sau bỏ qua cho lượt khởi động này
  void drawNudge() {
    using namespace draw;
    Rect c = {8, 44, 464, 84};
    g_->fillRoundRect(c.x, c.y, c.w, c.h, 13, col::CARD_TOP);
    g_->drawRoundRect(c.x, c.y, c.w, c.h, 13, col::ACCENT);
    addHit(c, A_NONE);
    iconAt(g_, assets::I_WIFI, 16, 54, col::ACCENT, col::CARD_TOP);
    labelAt(g_, assets::L_NG_TEXT, 46, 54, col::TEXT, col::CARD_TOP);
    pillBtn({292, 90, 92, 32}, assets::L_NG_CONNECT, col::ACCENT, col::ACCENT, col::ON_ACCENT, A_NUDGE_GO);
    pillBtn({392, 90, 72, 32}, assets::L_NG_LATER, col::CARD_TOP, col::BORDER, col::TEXT, A_NUDGE_LATER);
  }
  // thông báo bản cập nhật đã tải sẵn: thanh trên cùng màn hình chính, [Cập nhật] mở trang Cập nhật và cài ngay, [Để sau] ẩn thông báo
  void drawNotice() {
    using namespace draw;
    Rect c = {8, 44, 464, 84};
    g_->fillRoundRect(c.x, c.y, c.w, c.h, 13, col::CARD_TOP);
    g_->drawRoundRect(c.x, c.y, c.w, c.h, 13, col::GOOD);
    addHit(c, A_NONE);
    iconAt(g_, assets::I_UPDATE, 16, 54, col::GOOD, col::CARD_TOP);
    labelAt(g_, assets::L_NTC_TEXT, 46, 52, col::TEXT, col::CARD_TOP);
    if (upd_.next[0]) ascii(g_, assets::ASC_M, upd_.next, c.x + c.w - 12 - 70, 54, col::GOOD, col::CARD_TOP);
    pillBtn({292, 90, 92, 32}, assets::L_NTC_GO, col::ACCENT, col::ACCENT, col::ON_ACCENT, A_NTC_GO);
    pillBtn({392, 90, 72, 32}, assets::L_NG_LATER, col::CARD_TOP, col::BORDER, col::TEXT, A_NTC_LATER);
  }
  // màn hình cam kết dữ liệu: MỘT câu cam kết; chi tiết 5 loại dữ liệu chỉ mở khi bấm. Ô tick mặc định không tick;
  // "Kết nối & đóng góp" chỉ bấm được khi đã tick.
  void drawConsent() {
    using namespace draw;
    if (portrait_) { drawConsentP(); return; }
    drawSubHeader(assets::L_CS_TITLE);
    labelAt(g_, assets::L_CS_ONE, 20, 50, col::TEXT, col::BG);
    Rect mr = {14, 110, 452, 38};
    card(mr, col::BORDER, 12);
    labelAt(g_, assets::L_CS_MORE, mr.x + 16, mr.y + (mr.h - label(assets::L_CS_MORE).h) / 2, col::ACCENT, col::CARD);
    iconAt(g_, assets::I_CHEV, mr.x + mr.w - 32, mr.y + 9, col::MUTED, col::CARD);
    addHit(mr, A_CONSENT_MORE);
    Rect bx = {20, 170, 24, 24};
    g_->fillRoundRect(bx.x, bx.y, bx.w, bx.h, 8, consentTick_ ? col::ACCENT : col::TRACK);
    g_->drawRoundRect(bx.x, bx.y, bx.w, bx.h, 8, consentTick_ ? col::ACCENT : col::BORDER);
    if (consentTick_) iconAt(g_, assets::I_CHECK, bx.x + 2, bx.y + 2, col::ON_ACCENT, col::ACCENT);
    labelAt(g_, assets::L_CS_TICK, 54, bx.y + (bx.h - label(assets::L_CS_TICK).h) / 2, col::TEXT, col::BG);
    addHit({14, 166, 452, 32}, A_CONSENT_TICK);
    pillBtn({14, 208, 452, 38}, assets::L_CS_GO1, consentTick_ ? col::ACCENT : col::CARD, consentTick_ ? col::ACCENT : col::BORDER,
            consentTick_ ? col::ON_ACCENT : col::DIM, A_CONSENT_GO, 1, consentTick_);
    pillBtn({14, 254, 266, 36}, assets::L_CS_GO2, col::CARD, col::BORDER, col::TEXT, A_CONSENT_GO, 0);
    pillBtn({288, 254, 178, 36}, assets::L_NG_LATER, col::CARD, col::BORDER, col::TEXT, A_CONSENT_LATER);
    labelAt(g_, assets::L_CS_NOTE, 14, 298, col::DIM, col::BG);
    if (consentMore_) drawConsentDetail();
  }
  void drawConsentDetail() {
    using namespace draw;
    g_->fillRectAlpha(0, 0, SCR_W, SCR_H, 170, col::BG);
    addHit({0, 0, SCR_W, SCR_H}, A_NONE);
    Rect b = {20, 56, 440, 208};
    g_->fillRoundRect(b.x, b.y, b.w, b.h, 16, col::CARD_TOP);
    g_->drawRoundRect(b.x, b.y, b.w, b.h, 16, col::BORDER);
    labelAt(g_, assets::L_CS_D_TITLE, b.x + 20, b.y + 16, col::TEXT, col::CARD_TOP);
    static const uint16_t D[5] = {assets::L_CS_D1, assets::L_CS_D2, assets::L_CS_D3, assets::L_CS_D4, assets::L_CS_D5};
    for (int i = 0; i < 5; i++) labelAt(g_, D[i], b.x + 20, b.y + 48 + i * 18, col::MUTED, col::CARD_TOP);
    pillBtn({(int16_t)(b.x + b.w - 18 - 110), (int16_t)(b.y + b.h - 14 - 36), 110, 36}, assets::L_CS_D_OK, col::ACCENT, col::ACCENT, col::ON_ACCENT, A_CONSENT_MORE_OK);
  }
  void drawTerms() {
    using namespace draw;
    if (portrait_) { drawTermsP(); return; }
    drawSubHeader(assets::L_TM_TITLE);
    static const uint16_t T[TERMS_N] = {assets::L_TM_T1, assets::L_TM_T2, assets::L_TM_T3, assets::L_TM_T4, assets::L_TM_T5,
                                        assets::L_TM_T6, assets::L_TM_T7, assets::L_TM_T8, assets::L_TM_T9};
    static const uint16_t B[TERMS_N] = {assets::L_TM_B1, assets::L_TM_B2, assets::L_TM_B3, assets::L_TM_B4, assets::L_TM_B5,
                                        assets::L_TM_B6, assets::L_TM_B7, assets::L_TM_B8, assets::L_TM_B9};
    if (termsPg_ >= TERMS_PAGES) termsPg_ = 0;
    if (termsPg_ > termsSeen_) termsSeen_ = termsPg_;
    for (int k = 0; k < TERMS_PER; k++) {
      int i = termsPg_ * TERMS_PER + k, y = 48 + k * 74;
      char n[4];
      snprintf(n, sizeof n, "%d", i + 1);
      g_->drawCircle(26, y + 12, 12, col::ACCENT);
      asciiC(g_, assets::ASC_M, n, 26, y + 12 - assets::ASC_M.h / 2, col::ACCENT, col::BG);
      labelAt(g_, T[i], 50, y, col::TEXT, col::BG);
      labelAt(g_, B[i], 50, y + 24, col::MUTED, col::BG);
      if (k < TERMS_PER - 1) g_->drawFastHLine(14, y + 66, SCR_W - 28, col::TRACK);
    }
    const bool all = termsSeen_ + 1 >= TERMS_PAGES;
    if (termsFirst_) {
      if (!all) { const assets::Mask& m = label(assets::L_TM_SCROLL); mask(g_, m, SCR_W - 14 - m.w, 262, col::WARN, col::BG); }
      pillBtn({14, 278, 258, 34}, assets::L_TM_ACCEPT, all ? col::ACCENT : col::CARD, all ? col::ACCENT : col::BORDER,
              all ? col::ON_ACCENT : col::DIM, A_TERMS_OK, 0, all);
    }
    char p[8];
    snprintf(p, sizeof p, "%d/%d", termsPg_ + 1, TERMS_PAGES);
    asciiC(g_, assets::ASC_M, p, 350, 295 - assets::ASC_M.h / 2 + 1, col::MUTED, col::BG);
    smallBtn({396, 282, 34, 26}, 0, "<", col::BORDER, A_TERMS_PG, -1, termsPg_ > 0);
    smallBtn({436, 282, 34, 26}, 0, ">", col::BORDER, A_TERMS_PG, 1, termsPg_ + 1 < TERMS_PAGES);
  }


  // ---------------------------------------------------------------- bàn phím ----------
  static const char* kbRow(int layer, int row) {
    static const char* const R[3][4] = {{"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm"},
                                        {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"},
                                        {"!@#$%^&*()", "-_=+[]{};:", "'\",.<>/?\\", "~`|.,;:"}};
    return R[layer][row];
  }
  void keyBtn(Rect r, const char* txt, uint8_t icon, bool special, Act a, int arg) {
    using namespace draw;
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 11, special ? col::CARD : col::TRACK);
    if (special) g_->drawRoundRect(r.x, r.y, r.w, r.h, 11, col::BORDER);
    uint32_t bg = special ? col::CARD : col::TRACK;
    if (icon != 0xFF) iconAt(g_, icon, r.x + (r.w - 20) / 2, r.y + (r.h - 20) / 2, col::TEXT, bg);
    else asciiC(g_, assets::ASC_M, txt, r.x + r.w / 2, r.y + (r.h - assets::ASC_M.h) / 2, col::TEXT, bg);
    addHit(r, a, arg);
  }

  void drawKeys() {
    using namespace draw;
    if (portrait_) { drawKeysP(); return; }
    nh_ = 0;
    g_->fillScreen(col::BG);
    linkButton({6, 3, 78, 29}, assets::L_BT_CANCEL, A_BACK, 0, col::BORDER, true);
    linkButton({396, 3, 78, 29}, assets::L_BT_DONE, A_KEY_OK, 0, col::ACCENT, true);
    labelC(g_, kbTarget_ ? assets::L_KB_T_PASS : assets::L_KB_T_SSID, 240, 8, col::TEXT, col::BG);
    g_->drawFastHLine(0, 35, SCR_W, col::BORDER);
    // ô văn bản
    Rect f = {8, 42, 464, 34};
    card(f, col::ACCENT, 11);
    char b[70];
    size_t n = strlen(kb_);
    if (kbTarget_ && !kbShow_) { memset(b, '*', n); b[n] = 0; }
    else snprintf(b, sizeof b, "%s", kb_);
    int tx = f.x + 12;
    ascii(g_, assets::ASC_M, b, tx, f.y + (f.h - assets::ASC_M.h) / 2, col::TEXT, col::CARD);
    int cx = tx + asciiW(assets::ASC_M, b) + 1;
    if (cx < f.x + f.w - 70) g_->fillRect(cx, f.y + 8, 2, f.h - 16, col::ACCENT);
    if (kbTarget_) {
      Rect e = {(int16_t)(f.x + f.w - 62), (int16_t)(f.y + 4), 56, 26};
      g_->fillRoundRect(e.x, e.y, e.w, e.h, 10, col::TRACK);
      labelIn(g_, kbShow_ ? assets::L_KB_HIDE : assets::L_KB_SHOW, e, col::MUTED, col::TRACK);
      addHit(e, A_KEY_SHOW);
    }
    // phím chữ
    const int KW = 43, GAP = 4;
    static const int ROWY[4] = {84, 126, 168, 210};
    for (int row = 0; row < 3; row++) {
      const char* k = kbRow(kbLayer_, row);
      int cnt = (int)strlen(k);
      int x0 = (SCR_W - (cnt * KW + (cnt - 1) * GAP)) / 2;
      for (int i = 0; i < cnt; i++) {
        char s[2] = {k[i], 0};
        keyBtn({(int16_t)(x0 + i * (KW + GAP)), (int16_t)ROWY[row], KW, 38}, s, 0xFF, false, A_KEY, (uint8_t)k[i]);
      }
    }
    {
      const char* k = kbRow(kbLayer_, 3);
      int cnt = (int)strlen(k);
      int total = 62 + GAP + cnt * KW + (cnt - 1) * GAP + GAP + 62;
      int x = (SCR_W - total) / 2;
      keyBtn({(int16_t)x, 210, 62, 38}, "", assets::I_SHIFT, true, A_KEY_SHIFT, 0);
      x += 62 + GAP;
      for (int i = 0; i < cnt; i++) {
        char s[2] = {k[i], 0};
        keyBtn({(int16_t)x, 210, KW, 38}, s, 0xFF, false, A_KEY, (uint8_t)k[i]);
        x += KW + GAP;
      }
      keyBtn({(int16_t)x, 210, 62, 38}, "", assets::I_BACKSPACE, true, A_KEY_BS, 0);
    }
    // hàng cuối: ?123 · dấu cách · . · -
    keyBtn({14, 252, 70, 38}, kbLayer_ == 2 ? "abc" : "?123", 0xFF, true, A_KEY_SYM, 0);
    {
      Rect sp = {88, 252, 250, 38};
      g_->fillRoundRect(sp.x, sp.y, sp.w, sp.h, 11, col::TRACK);
      labelIn(g_, assets::L_KB_SPACE, sp, col::DIM, col::TRACK);
      addHit(sp, A_KEY, ' ');
    }
    keyBtn({342, 252, 60, 38}, ".", 0xFF, false, A_KEY, '.');
    keyBtn({406, 252, 60, 38}, "-", 0xFF, false, A_KEY, '-');
  }

  // ---------------------------------------------------------------- hành động của các trang mới ----------
  bool actNew(const Hit& h, int x) {
    (void)x;
    switch ((Act)h.act) {
      case A_M_READ:
        navTo((link_.present && link_.state == LS_CONNECTED) ? P_LINK : P_READ);
        return true;
      case A_M_DTC:
        if (link_.present && link_.state == LS_CONNECTED) { ltab_ = LT_TABLES; navTo(P_LINK); }
        else navTo(P_READ);
        return true;
      case A_M_LIVE:
        if (cfg.demo || (link_.present && link_.state == LS_CONNECTED)) navTo(P_DASH);
        else navTo(P_READ);
        return true;
      case A_HOMEGO:
        if (cfg.demo) { cfg.demo = 0; demoDirty_ = true; markCfg(); }
        sp_ = 0;
        gotoPage(P_HOME);
        return true;
      case A_START:
        if (cfg.demo) { cfg.demo = 0; demoDirty_ = true; markCfg(); }
        pushLinkReq(LR_CONNECT);
        autoDash_ = true;
        ltab_ = LT_OVER;
        navTo(P_LINK);
        return true;
      case A_DEMOGO:
        cfg.demo = 1; demoDirty_ = true; markCfg();
        sp_ = 0;
        gotoPage(P_DASH);
        return true;
      case A_LDISC:
        pushLinkReq(LR_DISCONNECT);
        sp_ = 0;
        gotoPage(P_HOME);
        return true;
      case A_LSHOW:
        sp_ = 0;
        gotoPage(P_DASH);
        return true;
      case A_LHOME:
        cfg.demo = 0; demoDirty_ = true; markCfg();
        sp_ = 0;
        gotoPage(P_HOME);
        return true;
      case A_NET_OPEN:
        netTab_ = (uint8_t)h.arg;
        initDraft();
        navTo(P_NET);
        return true;
      case A_TERMS_OPEN: termsFirst_ = false; termsPg_ = 0; navTo(P_TERMS); return true;
      case A_SHEET_READ: termsFirst_ = true; termsPg_ = 0; termsSeen_ = 0; navTo(P_TERMS); return true;
      case A_CONSENT_MORE: consentMore_ = true; needFull_ = true; return true;
      case A_CONSENT_MORE_OK: consentMore_ = false; needFull_ = true; return true;
      case A_TERMS_PG: {
        int p = (int)termsPg_ + h.arg;
        termsPg_ = (uint8_t)(p < 0 ? 0 : (p >= TERMS_PAGES ? TERMS_PAGES - 1 : p));
        needFull_ = true;
        return true;
      }
      case A_TERMS_OK:
        cfg.termsVer = TERMS_VER;
        cfg.termsMin = (uint16_t)clockMinutes();
        markCfg();
        termsFirst_ = false;
        sp_ = 0;
        gotoPage(P_HOME);
        return true;
      case A_NUDGE_LATER: nudgeOff_ = true; needFull_ = true; return true;
      case A_NTC_GO:
        if (nupdq_ < 4) updq_[nupdq_++] = UQ_INSTALL;
        navTo(P_SET); cat_ = C_UPD; needFull_ = true;
        return true;
      case A_NTC_LATER:
        if (nupdq_ < 4) updq_[nupdq_++] = UQ_LATER;
        needFull_ = true;
        return true;
      case A_NUDGE_GO: consentTick_ = (cfg.consent == 2); consentMore_ = false; navTo(P_CONSENT); return true;
      case A_CONSENT_TICK: consentTick_ = !consentTick_; needFull_ = true; return true;
      case A_CONSENT_GO:
        if (h.arg == 1 && !consentTick_) return true;   // đóng góp chỉ khi đã tick
        cfg.consent = (uint8_t)(h.arg == 1 ? 2 : 1);
        cfg.consentVer = CONSENT_VER;
        cfg.consentMin = (uint16_t)clockMinutes();
        markCfg();
        netTab_ = NT_WIFI;
        initDraft();
        gotoPage(P_NET);   // ngăn xếp vẫn giữ màn hình mở đầu: Quay lại về đó
        return true;
      case A_CONSENT_LATER: nudgeOff_ = true; navBack(); return true;
      case A_RESET_ASK: resetAsk_ = true; needFull_ = true; return true;
      case A_RESET_NO: resetAsk_ = false; needFull_ = true; return true;
      case A_RESET_YES:
        cfg.defaults();   // xóa cả điều khoản và cam kết đã đồng ý → khởi động lại sẽ hiện điều khoản
        markCfg();
        factoryPending_ = true;   // phần xóa WiFi/mã ghép nối/DevLink do .ino làm (netFactoryReset)
        resetAsk_ = false;
        rebooting_ = true;
        needFull_ = true;
        return true;
      case A_NTAB:
        resetAsk_ = false;
        netTab_ = (uint8_t)h.arg;
        pairConfirm_ = false;
        if (netTab_ == NT_STORE) { stOpenTab(); }
        needFull_ = true;
        return true;
      case A_ST_OPEN:
        if (stVid_[0]) return true;
        if (h.arg >= 0 && h.arg < stv_.nVeh) {
          snprintf(stVid_, sizeof stVid_, "%s", stv_.vrow[h.arg].id);
          snprintf(stVidName_, sizeof stVidName_, "%s", stv_.vrow[h.arg].name);
          stSesSkip_ = 0;
          stv_.nSes = 0;
          stQuery(SQ_QUERY);
        }
        needFull_ = true;
        return true;
      case A_ST_BACK:
        stVid_[0] = 0;
        stSesSkip_ = 0;
        stQuery(SQ_QUERY);
        needFull_ = true;
        return true;
      case A_ST_PG: {
        if (stVid_[0]) { int s = (int)stSesSkip_ + h.arg * 4; stSesSkip_ = (uint16_t)(s < 0 ? 0 : s); }
        else { int s = (int)stVehSkip_ + h.arg * 3; stVehSkip_ = (uint16_t)(s < 0 ? 0 : s); }
        stQuery(SQ_QUERY);
        needFull_ = true;
        return true;
      }
      case A_ST_PIN:
        if (h.arg >= 0 && h.arg < stv_.nSes) {
          stReq_.seq = stv_.srow[h.arg].seq;
          stReq_.arg = stv_.srow[h.arg].pinned ? 0 : 1;
          snprintf(stReq_.vid, sizeof stReq_.vid, "%s", stVid_);
          stQuery(SQ_PIN);
        }
        return true;
      case A_ST_DEL:
        if (h.arg >= 0 && h.arg < stv_.nSes && !stv_.rec) { stConfSeq_ = stv_.srow[h.arg].seq; stConfirm_ = 1; needFull_ = true; }
        return true;
      case A_ST_DELVEH:
        if (!stv_.rec) { stConfirm_ = 2; needFull_ = true; }
        return true;
      case A_ST_FMT:
        if (!stv_.rec) { stConfirm_ = 3; needFull_ = true; }
        return true;
      case A_ST_SIM:
        stReq_.arg = (uint8_t)h.arg;
        stQuery(SQ_SIM);
        return true;
      case A_ST_NO: stConfirm_ = 0; needFull_ = true; return true;
      case A_ST_YES: {
        uint8_t c = stConfirm_;
        if (c == 3) { stConfirm_ = 4; needFull_ = true; return true; }   // xóa sạch: hỏi hai lần
        stConfirm_ = 0;
        needFull_ = true;
        if (c == 1) { stReq_.seq = stConfSeq_; snprintf(stReq_.vid, sizeof stReq_.vid, "%s", stVid_); stQuery(SQ_DEL); }
        else if (c == 2) {
          snprintf(stReq_.vid, sizeof stReq_.vid, "%s", stVid_);
          stVid_[0] = 0; stSesSkip_ = 0; stVehSkip_ = 0;
          stQuery(SQ_DELVEH);
        } else if (c == 4) { stVid_[0] = 0; stSesSkip_ = 0; stVehSkip_ = 0; stQuery(SQ_FORMAT); }
        return true;
      }
      case A_N_BLE: dBle_ = (int8_t)h.arg; needFull_ = true; return true;
      case A_N_WIFI: dWifi_ = (int8_t)h.arg; needFull_ = true; return true;
      case A_N_USB: dUsb_ = (int8_t)h.arg; needFull_ = true; return true;
      case A_N_DEV: dDev_ = (int8_t)h.arg; needFull_ = true; return true;
      case A_N_REVERT: initDraft(); needFull_ = true; return true;
      case A_N_APPLY: {
        netOut_.clear();
        if (dBle_ != (net_.ble ? 1 : 0)) netOut_.ble = dBle_;
        if (dWifi_ != (int8_t)net_.wifi) netOut_.wifi = dWifi_;
        if (dUsb_ != (int8_t)net_.usb) netOut_.usb = dUsb_;
        if (dDev_ != (net_.devlink ? 1 : 0)) netOut_.devlink = dDev_;
        if (dSsidSet_) { netOut_.hasSsid = true; snprintf(netOut_.ssid, sizeof netOut_.ssid, "%s", dSsid_); }
        if (dPassSet_) { netOut_.hasPass = true; snprintf(netOut_.pass, sizeof netOut_.pass, "%s", dPass_); }
        netApplyPending_ = true;
        if (netOut_.usb >= 0) rebooting_ = true;   // cổng USB: vẫn khởi động lại
        else { dSsidSet_ = dPassSet_ = false; applyAt_ = nowMs_ ? nowMs_ : 1; }   // WiFi / DevLink / Bluetooth: áp dụng ngay
        needFull_ = true;
        return true;
      }
      case A_N_NEWKEY:
        if (!pairConfirm_) { pairConfirm_ = true; needFull_ = true; }
        else { pairConfirm_ = false; netNewKeyPending_ = true; needFull_ = true; }   // đổi mã áp dụng ngay, không khởi động lại
        return true;
      case A_WF_SSID:
      case A_WF_PASS:
        kbTarget_ = (h.act == A_WF_PASS) ? 1 : 0;
        if (kbTarget_) snprintf(kb_, sizeof kb_, "%s", dPassSet_ ? dPass_ : "");
        else snprintf(kb_, sizeof kb_, "%s", dSsidSet_ ? dSsid_ : net_.ssid);
        kbLayer_ = 0;
        kbShow_ = false;
        navTo(P_KEYS);
        return true;
      case A_KEY: {
        size_t n = strlen(kb_), maxn = kbTarget_ ? 64 : 32;
        if (n < maxn) { kb_[n] = (char)h.arg; kb_[n + 1] = 0; }
        needFull_ = true;
        return true;
      }
      case A_KEY_BS: {
        size_t n = strlen(kb_);
        if (n) kb_[n - 1] = 0;
        needFull_ = true;
        return true;
      }
      case A_KEY_SHIFT: kbLayer_ = (kbLayer_ == 1) ? 0 : 1; needFull_ = true; return true;
      case A_KEY_SYM: kbLayer_ = (kbLayer_ == 2) ? 0 : 2; needFull_ = true; return true;
      case A_KEY_SHOW: kbShow_ = !kbShow_; needFull_ = true; return true;
      case A_KEY_OK:
        if (kbTarget_) { snprintf(dPass_, sizeof dPass_, "%s", kb_); dPassSet_ = true; }
        else { snprintf(dSsid_, sizeof dSsid_, "%s", kb_); dSsidSet_ = true; }
        navBack();
        return true;
      default: return false;
    }
  }
