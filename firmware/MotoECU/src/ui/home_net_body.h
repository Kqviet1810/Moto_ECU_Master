// home_net_body.h - phần THÂN của class ui::App (được #include bên trong class ở ui.h; KHÔNG include ở nơi khác, nên không có #pragma once).
// Các trang: màn hình mở đầu (P_HOME: cắm giắc → nhấn BẮT ĐẦU), chọn xe (P_VEH), thiết bị và kết nối (P_NET: đường truyền, WiFi nhà,
// ghép nối bằng QR, thông tin) và bàn phím nhập tên/mật khẩu WiFi (P_KEYS).
// Chỉ đọc NetInfo (net_) và gửi NetEdit lại cho file .ino; không biết gì về WiFi/Bluetooth/USB thật.
// Chữ ASCII (Bluetooth, WiFi, USB, tên xe, SSID, IP...) vẽ bằng phông ASCII dựng sẵn; chữ tiếng Việt là nhãn (assets.h).

  // ---------------------------------------------------------------- tiện ích dùng chung ----------
  static const char* modelName(uint8_t m) { return m == 1 ? "Air Blade" : (m == 2 ? "Vision" : ""); }

  void drawSubHeader(uint16_t titleLbl) {
    using namespace draw;
    nh_ = 0;
    g_->fillScreen(col::BG);
    drawBackBtn();
    addHit({6, 3, 78, 29}, A_BACK);
    labelC(g_, titleLbl, 240, 8, col::TEXT, col::BG);
    char t[8];
    int cm = clockMinutes();
    snprintf(t, sizeof t, "%02d:%02d", cm / 60, cm % 60);
    numR(g_, assets::NUM_S, t, 470, 10, col::MUTED, col::BG);
    g_->drawFastHLine(0, 35, SCR_W, col::BORDER);
  }

  struct SegOpt {
    uint16_t lbl;       // nhãn tiếng Việt (nếu txt == nullptr)
    const char* txt;   // chữ ASCII
  };
  // nút chọn nhiều ngả (n = 2..4)
  void segN(Rect r, const SegOpt* o, int n, int sel, Act a) {
    using namespace draw;
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 5, col::TRACK);
    int w = r.w / n;
    for (int i = 0; i < n; i++) {
      Rect ri = {(int16_t)(r.x + i * w), r.y, (int16_t)(i == n - 1 ? r.w - i * w : w), r.h};
      bool on = (i == sel);
      if (on) g_->fillRoundRect(ri.x + 2, ri.y + 2, ri.w - 4, ri.h - 4, 4, col::ACCENT);
      uint32_t fg = on ? col::ON_ACCENT : col::MUTED, bg = on ? col::ACCENT : col::TRACK;
      if (o[i].txt) asciiC(g_, assets::ASC_M, o[i].txt, ri.x + ri.w / 2, ri.y + (ri.h - assets::ASC_M.h) / 2, fg, bg);
      else labelIn(g_, o[i].lbl, ri, fg, bg);
      addHit(ri, a, i);
    }
  }
  void chip(Rect r, const char* txt, uint16_t lbl, bool sel, Act a, int arg) {
    using namespace draw;
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 6, sel ? col::ACCENT : col::TRACK);
    uint32_t fg = sel ? col::ON_ACCENT : col::TEXT, bg = sel ? col::ACCENT : col::TRACK;
    if (txt) asciiC(g_, assets::ASC_M, txt, r.x + r.w / 2, r.y + (r.h - assets::ASC_M.h) / 2, fg, bg);
    else labelIn(g_, lbl, r, fg, bg);
    addHit(r, a, arg);
  }
  void card(Rect r, uint32_t edge = col::BORDER, int rad = 8) {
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
  bool netDirty() const {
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
    uint32_t h = (uint32_t)clockMinutes() * 31u + chipState();
    h = h * 31u + cfg.realKline;
    h = h * 31u + cfg.hintYear;
    h = h * 31u + cfg.hintModel;
    h = h * 31u + (uint32_t)(net_.present + net_.ble * 2 + net_.wifi * 4 + net_.usb * 16 + net_.wifiState * 64);
    return h;
  }
  uint32_t netSig() const {
    uint32_t h = 2166136261u;
    auto mix = [&h](uint32_t v) { h = (h ^ v) * 16777619u; };
    mix(net_.present); mix(net_.ble); mix(net_.devlink); mix(net_.wifi); mix(net_.usb); mix(net_.wifiState); mix(net_.passSet);
    for (const char* p = net_.ip; *p; p++) mix((uint8_t)*p);
    if (page_ == P_NET && netTab_ == NT_INFO) {
      mix(net_.heap / 1024); mix(net_.heapMin / 1024); mix(net_.psram / 1024); mix(net_.uptime); mix(net_.clients);
    }
    return h;
  }

  void drawReboot() {
    using namespace draw;
    g_->fillScreen(col::BG);
    iconAt(g_, assets::I_GEAR, 240 - 10, 120, col::MUTED, col::BG);
    labelC(g_, assets::L_NT_REBOOT, 240, 154, col::TEXT, col::BG);
    labelC(g_, assets::L_NT_NOTE, 240, 184, col::DIM, col::BG);
  }

  // ---------------------------------------------------------------- màn hình mở đầu ----------
  void drawVehValue(int x, int y, uint32_t fg, uint32_t bg) {
    using namespace draw;
    if (cfg.hintModel == 0 && cfg.hintYear == 0) { labelAt(g_, assets::L_HM_AUTO, x, y, fg, bg); return; }
    char b[24] = "";
    if (cfg.hintModel == 3) {
      labelAt(g_, assets::L_VP_OTHER, x, y, fg, bg);
      x += label(assets::L_VP_OTHER).w + 8;
    } else if (cfg.hintModel) {
      snprintf(b, sizeof b, "%s", modelName(cfg.hintModel));
    }
    if (cfg.hintYear) snprintf(b + strlen(b), sizeof b - strlen(b), "%s%u", b[0] ? " " : "", (unsigned)cfg.hintYear);
    ascii(g_, assets::ASC_M, b, x, y + 1, fg, bg);
  }

  void drawHome() {
    using namespace draw;
    nh_ = 0;
    g_->fillScreen(col::BG);
    drawHeaderDash();
    addHit(gearRect(), A_SETTINGS);
    addHit({76, 2, 132, 32}, A_LINK);

    // thẻ "Chuẩn bị"
    card({8, 44, 254, 152});
    labelAt(g_, assets::L_HM_STEPS, 20, 53, col::MUTED, col::CARD);
    static const uint16_t S[3] = {assets::L_HM_S1, assets::L_HM_S2, assets::L_HM_S3};
    for (int i = 0; i < 3; i++) {
      int cy = 88 + i * 30;
      g_->drawCircle(32, cy, 10, col::ACCENT);
      char d[2] = {(char)('1' + i), 0};
      asciiC(g_, assets::ASC_M, d, 32, cy - assets::ASC_M.h / 2, col::ACCENT, col::CARD);
      const assets::Mask& m = label(S[i]);
      mask(g_, m, 52, cy - m.h / 2, col::TEXT, col::CARD);
    }
    labelAt(g_, assets::L_HM_SAFE, 20, 174, col::DIM, col::CARD);

    // nút BẮT ĐẦU
    {
      Rect b = {8, 204, 254, 58};
      g_->fillRoundRect(b.x, b.y, b.w, b.h, 9, col::ACCENT);
      const assets::Mask& m = label(assets::L_HM_START);
      int total = 20 + 10 + m.w, x0 = b.x + (b.w - total) / 2;
      iconAt(g_, assets::I_PLAY, x0, b.y + (b.h - 20) / 2, col::ON_ACCENT, col::ACCENT);
      mask(g_, m, x0 + 30, b.y + (b.h - m.h) / 2, col::ON_ACCENT, col::ACCENT);
      addHit(b, A_START);
    }
    // xem thử DEMO
    {
      Rect b = {8, 270, 254, 44};
      card(b);
      labelIn(g_, assets::L_HM_DEMO, b, col::MUTED, col::CARD);
      addHit(b, A_DEMOGO);
    }

    // minh hoạ xe
    g_->pushImage(270 + (202 - assets::VISION_W) / 2, 44, assets::VISION_W, assets::VISION_H,
                  reinterpret_cast<const lgfx::rgb565_t*>(assets::vision_pixels));
    // chọn xe
    {
      Rect r = {270, 128, 202, 44};
      card(r);
      iconAt(g_, assets::I_MOTO, r.x + 10, r.y + 12, col::MUTED, col::CARD);
      labelAt(g_, assets::L_HM_CAR, r.x + 38, r.y + 6, col::MUTED, col::CARD);
      drawVehValue(r.x + 38, r.y + 23, col::TEXT, col::CARD);
      iconAt(g_, assets::I_CHEV, r.x + r.w - 28, r.y + 12, col::DIM, col::CARD);
      addHit(r, A_VEH_OPEN);
    }
    // nguồn dữ liệu
    labelAt(g_, assets::L_HM_SRC, 270, 179, col::MUTED, col::BG);
    segmented({270, 195, 202, 30}, assets::L_SRC_SIM, assets::L_SRC_REAL, cfg.realKline, A_SRC);
    // trạng thái đường truyền (chạm để mở trang Thiết bị và kết nối)
    static const uint8_t PILL_ICO[3] = {assets::I_BLUETOOTH, assets::I_WIFI, assets::I_USB};
    for (int i = 0; i < 3; i++) {
      Rect r = {(int16_t)(270 + i * 69), 233, 64, 34};
      bool on = net_.present && (i == 0 ? net_.ble : (i == 1 ? net_.wifi != NWM_OFF : true));
      card(r);
      iconAt(g_, PILL_ICO[i], r.x + 7, r.y + 7, on ? col::ACCENT : col::DIM, col::CARD);
      uint32_t tc = on ? col::TEXT : col::DIM;
      int tx = r.x + 31, ty = r.y + (r.h - assets::ASC_M.h) / 2;
      if (!net_.present) ascii(g_, assets::ASC_M, "--", tx, ty, col::DIM, col::CARD);
      else if (i == 0) { const assets::Mask& m = label(net_.ble ? assets::L_NT_ON : assets::L_NT_OFF); mask(g_, m, tx, r.y + (r.h - m.h) / 2, tc, col::CARD); }
      else if (i == 1) {
        if (net_.wifi == NWM_OFF) { const assets::Mask& m = label(assets::L_NT_OFF); mask(g_, m, tx, r.y + (r.h - m.h) / 2, tc, col::CARD); }
        else ascii(g_, assets::ASC_M, net_.wifi == NWM_AP ? "AP" : "STA", tx, ty, tc, col::CARD);
      } else ascii(g_, assets::ASC_M, net_.usb == NUM_NET ? "NET" : (net_.usb == NUM_MIDI ? "MIDI" : "COM"), tx, ty, tc, col::CARD);
      addHit(r, A_NET_OPEN, NT_LINKS);
    }
    // ghép nối bằng mã QR
    {
      Rect r = {270, 274, 202, 40};
      card(r, col::ACCENT);
      iconAt(g_, assets::I_QR, r.x + 12, r.y + 10, col::ACCENT, col::CARD);
      const assets::Mask& m = label(assets::L_HM_QR);
      mask(g_, m, r.x + 42, r.y + (r.h - m.h) / 2, col::TEXT, col::CARD);
      addHit(r, A_NET_OPEN, NT_PAIR);
    }
  }

  // ---------------------------------------------------------------- chọn xe ----------
  void drawVehicle() {
    using namespace draw;
    drawSubHeader(assets::L_VP_TITLE);
    bool autoSel = (cfg.hintModel == 0 && cfg.hintYear == 0);
    Rect a = {8, 44, 464, 56};
    card(a, autoSel ? col::ACCENT : col::BORDER);
    g_->drawCircle(30, 72, 9, autoSel ? col::ACCENT : col::DIM);
    if (autoSel) g_->fillCircle(30, 72, 5, col::ACCENT);
    labelAt(g_, assets::L_VP_AUTO_T, 50, 53, col::TEXT, col::CARD);
    labelAt(g_, assets::L_VP_AUTO_N, 50, 77, col::MUTED, col::CARD);
    addHit(a, A_VEH_AUTO);

    labelAt(g_, assets::L_VP_MANUAL, 14, 109, col::MUTED, col::BG);
    labelAt(g_, assets::L_VP_MODEL, 14, 133, col::MUTED, col::BG);
    for (int i = 0; i < 3; i++) {
      Rect r = {(int16_t)(84 + i * 124), 124, 118, 30};
      bool sel = (cfg.hintModel == i + 1);
      if (i < 2) chip(r, modelName((uint8_t)(i + 1)), 0, sel, A_VEH_MODEL, i + 1);
      else chip(r, nullptr, assets::L_VP_OTHER, sel, A_VEH_MODEL, 3);
    }
    labelAt(g_, assets::L_VP_YEAR, 14, 173, col::MUTED, col::BG);
    for (int i = 0; i < 13; i++) {
      Rect r = {(int16_t)(84 + (i % 5) * 78), (int16_t)(164 + (i / 5) * 36), 72, 30};
      if (i == 0) { chip(r, nullptr, assets::L_VP_ANY, cfg.hintYear == 0, A_VEH_YEAR, 0); continue; }
      char s[6];
      snprintf(s, sizeof s, "%d", 2014 + i);
      chip(r, s, 0, cfg.hintYear == 2014 + i, A_VEH_YEAR, 2014 + i);
    }
    labelAt(g_, assets::L_VP_NOTE, 14, 284, col::DIM, col::BG);
  }

  // ---------------------------------------------------------------- thiết bị và kết nối ----------
  void netRow(int y, uint16_t ico, const char* titleAscii, uint16_t titleLbl, uint16_t hintLbl) {
    using namespace draw;
    iconAt(g_, ico, 14, y + 12, col::MUTED, col::BG);
    if (titleAscii) ascii(g_, assets::ASC_M, titleAscii, 44, y + 6, col::TEXT, col::BG);
    else labelAt(g_, titleLbl, 44, y + 5, col::TEXT, col::BG);
    labelAt(g_, hintLbl, 44, y + 25, col::DIM, col::BG);
    g_->drawFastHLine(14, y + 43, SCR_W - 28, col::TRACK);
  }

  // hàng nút dưới cùng: Hủy thay đổi · Áp dụng và khởi động lại
  void netButtons() {
    using namespace draw;
    bool dirty = netDirty(), ok = dirty && netValid();
    linkButton({14, 276, 130, 34}, assets::L_NT_REVERT, A_N_REVERT, 0, col::BORDER, dirty);
    Rect r = {152, 276, 314, 34};
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 5, ok ? col::ACCENT : col::CARD);
    g_->drawRoundRect(r.x, r.y, r.w, r.h, 5, ok ? col::ACCENT : col::BORDER);
    labelIn(g_, assets::L_NT_APPLY, r, ok ? col::ON_ACCENT : col::DIM, ok ? col::ACCENT : col::CARD);
    if (ok) addHit(r, A_N_APPLY);
  }

  void drawNet() {
    using namespace draw;
    drawSubHeader(assets::L_NT_TITLE);
    static const uint16_t TL[NT_COUNT] = {assets::L_NT_T_LINKS, assets::L_NT_T_WIFI, assets::L_NT_T_PAIR, assets::L_NT_T_INFO};
    for (int i = 0; i < NT_COUNT; i++) {
      Rect r = {(int16_t)(7 + i * 116), 41, 112, 30};
      bool on = (netTab_ == i);
      labelIn(g_, TL[i], r, on ? col::TEXT : col::MUTED, col::BG);
      if (on) g_->fillRect(r.x + 22, r.y + r.h - 1, r.w - 44, 2, col::ACCENT);
      addHit(r, A_NTAB, i);
    }
    g_->drawFastHLine(0, 73, SCR_W, col::BORDER);
    switch (netTab_) {
      case NT_LINKS: drawNetLinks(); break;
      case NT_WIFI: drawNetWifi(); break;
      case NT_PAIR: drawNetPair(); break;
      default: drawNetInfo(); break;
    }
  }

  void drawNetLinks() {
    using namespace draw;
    int y = 78;
    netRow(y, assets::I_BLUETOOTH, "Bluetooth", 0, assets::L_NT_H_BLE);
    { const SegOpt o[2] = {{assets::L_NT_OFF, nullptr}, {assets::L_NT_ON, nullptr}}; segN({356, (int16_t)(y + 6), 110, 30}, o, 2, dBle_, A_N_BLE); }
    y += 44;
    netRow(y, assets::I_WIFI, "WiFi", 0, dWifi_ == NWM_AP ? assets::L_NT_H_WAP : (dWifi_ == NWM_STA ? assets::L_NT_H_WSTA : assets::L_NT_H_WOFF));
    { const SegOpt o[3] = {{assets::L_NT_OFF, nullptr}, {assets::L_NT_AP, nullptr}, {assets::L_NT_STA, nullptr}}; segN({276, (int16_t)(y + 6), 190, 30}, o, 3, dWifi_, A_N_WIFI); }
    y += 44;
    netRow(y, assets::I_USB, nullptr, assets::L_NT_USB, dUsb_ == NUM_NET ? assets::L_NT_H_USBN : (dUsb_ == NUM_MIDI ? assets::L_NT_H_USBM : assets::L_NT_H_USBS));
    { const SegOpt o[3] = {{0, "Serial"}, {assets::L_NT_NET, nullptr}, {0, "MIDI"}}; segN({276, (int16_t)(y + 6), 190, 30}, o, 3, dUsb_, A_N_USB); }
    y += 44;
    netRow(y, assets::I_CHIP, nullptr, assets::L_NT_DEV, assets::L_NT_H_DEV);
    { const SegOpt o[2] = {{assets::L_NT_OFF, nullptr}, {assets::L_NT_ON, nullptr}}; segN({356, (int16_t)(y + 6), 110, 30}, o, 2, dDev_, A_N_DEV); }
    labelAt(g_, assets::L_NT_NOTE, 14, 258, col::DIM, col::BG);
    netButtons();
  }

  void fieldBox(Rect r, const char* val, bool secret, bool saved) {
    using namespace draw;
    card(r, col::BORDER, 6);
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

  void drawNetWifi() {
    using namespace draw;
    // trạng thái thực tế của WiFi
    static const uint16_t SL[5] = {assets::L_NT_W_OFF, assets::L_NT_W_AP, assets::L_NT_W_CONN, assets::L_NT_W_OK, assets::L_NT_W_FAIL};
    static const uint32_t SC[5] = {col::DIM, col::GOOD, col::WARN, col::GOOD, col::BAD};
    uint8_t st = net_.wifiState < 5 ? net_.wifiState : 0;
    if (dWifi_ != NWM_STA) {
      g_->fillCircle(22, 91, 6, SC[st]);
      labelAt(g_, SL[st], 36, 83, col::TEXT, col::BG);
      if (net_.wifiState == NWS_AP) {
        kvText(14, 150, 112, assets::L_NT_SSID, net_.name, col::TEXT);
        kvText(14, 150, 136, assets::L_NT_I_ADDR, net_.ip[0] ? net_.ip : "--", col::TEXT);
      }
      labelAt(g_, assets::L_NT_NEEDSTA, 14, 176, col::MUTED, col::BG);
      netButtons();
      return;
    }
    labelAt(g_, assets::L_NT_SSID, 14, 80, col::MUTED, col::BG);
    {
      Rect r = {14, 98, 452, 34};
      fieldBox(r, dSsidSet_ ? dSsid_ : net_.ssid, false, false);
      addHit(r, A_WF_SSID);
    }
    labelAt(g_, assets::L_NT_PASS, 14, 142, col::MUTED, col::BG);
    {
      Rect r = {14, 160, 452, 34};
      fieldBox(r, dPassSet_ ? dPass_ : "", true, !dPassSet_ && net_.passSet);
      addHit(r, A_WF_PASS);
    }
    // trạng thái hiện tại
    g_->fillCircle(22, 216, 6, SC[st]);
    labelAt(g_, SL[st], 36, 208, col::TEXT, col::BG);
    if (net_.wifiState == NWS_OK && net_.ip[0]) ascii(g_, assets::ASC_M, net_.ip, 190, 208, col::MUTED, col::BG);
    if (dPassSet_ && strlen(dPass_) < 8) labelAt(g_, assets::L_NT_PASSMIN, 14, 238, col::BAD, col::BG);
    else labelAt(g_, assets::L_NT_IPHONE, 14, 240, col::DIM, col::BG);
    netButtons();
  }

  // mã QR trắng đen có viền trắng (đủ "vùng yên tĩnh" cho camera điện thoại)
  void qrBox(const char* text, int x, int y, int w) {
    g_->fillRoundRect(x - 6, y - 6, w + 12, w + 12, 6, 0xFFFFFF);
    g_->qrcode(text, x, y, w, 1);
  }

  void drawNetPair() {
    using namespace draw;
    if (!net_.present || !net_.pairUrl[0]) { ascii(g_, assets::ASC_M, "--", 14, 90, col::DIM, col::BG); return; }
    const bool hasWifi = net_.wifiQr[0] && net_.localUrl[0];
    if (hasWifi || net_.localUrl[0]) {
      // hai mã: (WiFi của thiết bị | trang trên thiết bị) hoặc (trang cùng mạng | Bluetooth / cáp USB)
      qrBox(hasWifi ? net_.wifiQr : net_.localUrl, 46, 90, 142);
      qrBox(hasWifi ? net_.localUrl : net_.pairUrl, 292, 90, 142);
      labelC(g_, hasWifi ? assets::L_NT_P_WIFI : assets::L_NT_P_SAME, 117, 246, col::MUTED, col::BG);
      labelC(g_, hasWifi ? assets::L_NT_P_LOCAL : assets::L_NT_P_BLE, 363, 246, col::MUTED, col::BG);
    } else {
      qrBox(net_.pairUrl, 30, 90, 160);
      labelAt(g_, assets::L_NT_P_TITLE, 224, 92, col::TEXT, col::BG);
      labelAt(g_, assets::L_NT_P_BLE, 224, 114, col::MUTED, col::BG);
      kvText(224, 224, 154, assets::L_NT_I_NAME, "", col::TEXT);
      ascii(g_, assets::ASC_M, net_.name, 224, 172, col::TEXT, col::BG);
      kvText(224, 224, 202, assets::L_NT_P_CODE, "", col::TEXT);
      ascii(g_, assets::ASC_M, net_.key, 224, 220, col::TEXT, col::BG);
    }
    if (hasWifi || net_.localUrl[0]) {
      char b[48];
      snprintf(b, sizeof b, "%s   %s", net_.name, net_.key);
      asciiC(g_, assets::ASC_M, b, 240, 262, col::TEXT, col::BG);
    }
    if (pairConfirm_) labelAt(g_, assets::L_NT_P_CONF, 14, 288, col::WARN, col::BG);
    else labelAt(g_, assets::L_NT_P_WARN, 14, 289, col::DIM, col::BG);
    {
      Rect r = {340, 280, 126, 30};
      g_->fillRoundRect(r.x, r.y, r.w, r.h, 5, col::CARD);
      g_->drawRoundRect(r.x, r.y, r.w, r.h, 5, pairConfirm_ ? col::BAD : col::BORDER);
      labelIn(g_, assets::L_NT_P_NEWKEY, r, pairConfirm_ ? col::BAD : col::TEXT, col::CARD);
      addHit(r, A_N_NEWKEY);
    }
  }

  void drawNetInfo() {
    using namespace draw;
    if (!net_.present) { ascii(g_, assets::ASC_M, "--", 14, 90, col::DIM, col::BG); return; }
    const int LX = 14, VX = 230;
    int y = 82;
    char b[40];
    kvText(LX, VX, y, assets::L_NT_I_NAME, net_.name, col::TEXT); y += 24;
    kvText(LX, VX, y, assets::L_NT_I_ADDR, net_.ip[0] ? net_.ip : "--", net_.ip[0] ? col::TEXT : col::DIM); y += 24;
    kvText(LX, VX, y, assets::L_NT_I_FW, net_.fw[0] ? net_.fw : "--", col::TEXT); y += 24;
    snprintf(b, sizeof b, "%u KB", (unsigned)(net_.heap / 1024));
    kvText(LX, VX, y, assets::L_NT_I_RAM, b, col::TEXT); y += 24;
    snprintf(b, sizeof b, "%u KB", (unsigned)(net_.heapMin / 1024));
    kvText(LX, VX, y, assets::L_NT_I_RAMMIN, b, col::TEXT); y += 24;
    snprintf(b, sizeof b, "%u / %u KB", (unsigned)(net_.psram / 1024), (unsigned)(net_.psramTotal / 1024));
    kvText(LX, VX, y, assets::L_NT_I_PSRAM, b, col::TEXT); y += 24;
    snprintf(b, sizeof b, "%u", (unsigned)net_.clients);
    kvText(LX, VX, y, assets::L_NT_I_CLIENTS, b, col::TEXT); y += 24;
    snprintf(b, sizeof b, "%02lu:%02lu:%02lu", (unsigned long)(net_.uptime / 3600), (unsigned long)(net_.uptime / 60 % 60), (unsigned long)(net_.uptime % 60));
    kvText(LX, VX, y, assets::L_NT_I_UP, b, col::TEXT);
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
    g_->fillRoundRect(r.x, r.y, r.w, r.h, 6, special ? col::CARD : col::TRACK);
    if (special) g_->drawRoundRect(r.x, r.y, r.w, r.h, 6, col::BORDER);
    uint32_t bg = special ? col::CARD : col::TRACK;
    if (icon != 0xFF) iconAt(g_, icon, r.x + (r.w - 20) / 2, r.y + (r.h - 20) / 2, col::TEXT, bg);
    else asciiC(g_, assets::ASC_M, txt, r.x + r.w / 2, r.y + (r.h - assets::ASC_M.h) / 2, col::TEXT, bg);
    addHit(r, a, arg);
  }

  void drawKeys() {
    using namespace draw;
    nh_ = 0;
    g_->fillScreen(col::BG);
    linkButton({6, 3, 78, 29}, assets::L_BT_CANCEL, A_BACK, 0, col::BORDER, true);
    linkButton({396, 3, 78, 29}, assets::L_BT_DONE, A_KEY_OK, 0, col::ACCENT, true);
    labelC(g_, kbTarget_ ? assets::L_KB_T_PASS : assets::L_KB_T_SSID, 240, 8, col::TEXT, col::BG);
    g_->drawFastHLine(0, 35, SCR_W, col::BORDER);
    // ô văn bản
    Rect f = {8, 42, 464, 34};
    card(f, col::ACCENT, 6);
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
      g_->fillRoundRect(e.x, e.y, e.w, e.h, 5, col::TRACK);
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
      g_->fillRoundRect(sp.x, sp.y, sp.w, sp.h, 6, col::TRACK);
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
      case A_VEH_OPEN: navTo(P_VEH); return true;
      case A_VEH_AUTO: cfg.hintModel = 0; cfg.hintYear = 0; markCfg(); needFull_ = true; return true;
      case A_VEH_MODEL: cfg.hintModel = (cfg.hintModel == h.arg) ? 0 : (uint8_t)h.arg; markCfg(); needFull_ = true; return true;
      case A_VEH_YEAR: cfg.hintYear = (uint16_t)h.arg; markCfg(); needFull_ = true; return true;
      case A_NET_OPEN:
        netTab_ = (uint8_t)h.arg;
        initDraft();
        navTo(P_NET);
        return true;
      case A_NTAB: netTab_ = (uint8_t)h.arg; pairConfirm_ = false; needFull_ = true; return true;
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
        rebooting_ = true;
        needFull_ = true;
        return true;
      }
      case A_N_NEWKEY:
        if (!pairConfirm_) { pairConfirm_ = true; needFull_ = true; }
        else { pairConfirm_ = false; netNewKeyPending_ = true; rebooting_ = true; needFull_ = true; }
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
