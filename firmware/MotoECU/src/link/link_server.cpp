#include "link_server.h"
#include "json_min.h"
#include <math.h>
#include <string.h>

namespace moto {
namespace link {

static const uint32_t kLinkEveryMs = 1000;
static const uint32_t kIdleLiveMs = 500;    // chưa nối ECU: chỉ cần nhịp báo còn sống
static const uint8_t kBadKeyLimit = 8;
static const uint32_t kLockMs = 30000;

static uint32_t fnv(const char* s) {
  uint32_t h = 2166136261u;
  while (*s) { h ^= (uint8_t)*s++; h *= 16777619u; }
  return h;
}

static char up(char c) { return (c >= 'a' && c <= 'z') ? (char)(c - 32) : c; }

static bool sameKey(const char* a, const char* b) {
  size_t n = strlen(b);
  if (!n || strlen(a) != n) return false;
  uint8_t d = 0;
  for (size_t i = 0; i < n; i++) d |= (uint8_t)(up(a[i]) ^ up(b[i]));
  return d == 0;
}

Server::Server(Host& h) : host_(h), badKeys_(0), lockUntil_(0), locked_(false), liveN_(0), seq_(0), age_(0) {
  memset(cl_, 0, sizeof(cl_));
  out_[0] = 0;
}

int Server::attach(Sink* sink, bool trusted, uint32_t idleMs) {
  for (int i = 0; i < kMaxClients; i++) {
    Client& c = cl_[i];
    if (c.used) continue;
    memset(&c, 0, sizeof(c));
    c.used = true;
    c.sink = sink;
    c.trusted = trusted;
    c.idleMs = idleMs;
    c.hz = 10;
    return i;
  }
  return -1;
}

void Server::detach(int id) {
  if (id >= 0 && id < kMaxClients) cl_[id].used = false;
}

int Server::activeClients() const {
  int n = 0;
  for (int i = 0; i < kMaxClients; i++) n += cl_[i].used && cl_[i].hello;
  return n;
}

uint8_t Server::maxHz() const {
  uint8_t h = 0;
  for (int i = 0; i < kMaxClients; i++)
    if (cl_[i].used && cl_[i].hello && cl_[i].hz > h) h = cl_[i].hz;
  return h;
}

void Server::receive(int id, const uint8_t* d, size_t n) {
  if (id < 0 || id >= kMaxClients || !cl_[id].used) return;
  Client& c = cl_[id];
  c.lastRxMs = host_.nowMs();
  for (size_t i = 0; i < n; i++) {
    char ch = (char)d[i];
    if (ch == '\n') {
      if (!c.skip && c.len) {
        c.line[c.len] = 0;
        handle(c, c.line);
      }
      c.len = 0;
      c.skip = false;
    } else if (ch != '\r') {
      if (c.len + 1u < kLineCap && ch != 0) c.line[c.len++] = ch;
      else c.skip = true;   // dòng quá dài hoặc có byte 0: bỏ cả dòng
    }
  }
}

bool Server::sendJson(Client& c, bool droppable) {
  size_t n = strlen(out_);
  if (!n || n + 2 > kOutCap) return false;
  out_[n] = '\n';
  bool ok = c.sink->send((const uint8_t*)out_, n + 1, droppable);
  out_[n] = 0;
  return ok;
}

void Server::sendErr(Client& c, const char* code, const char* msg) {
  JsonBuf j(out_, kOutCap - 1);
  j.raw("{\"t\":\"err\",\"code\":");
  j.str(code);
  j.raw(",\"msg\":");
  j.str(msg);
  j.raw("}");
  if (j.ok()) sendJson(c);
}

void Server::sendHello(Client& c) {
  DeviceStats st = DeviceStats();
  host_.stats(st);
  JsonBuf j(out_, kOutCap - 1);
  j.raw("{\"t\":\"hello\",\"proto\":1,\"dev\":\"MotoECU\",\"name\":");
  j.str(host_.deviceName());
  j.raw(",\"fw\":");
  j.str(host_.fwVersion());
  j.fmt(",\"codec\":\"%s\",\"codecs\":[\"jsonl\",\"bin1\"],\"sim\":false,\"metrics\":[", c.bin ? "bin1" : "jsonl");
  for (int i = 0; i < ui::M_COUNT; i++) j.fmt("%s\"%s\"", i ? "," : "", kMetricId[i]);
  j.raw("],\"scale\":[");
  for (int i = 0; i < ui::M_COUNT; i++) j.fmt("%s%u", i ? "," : "", kMetricScale[i]);
  j.fmt("],\"caps\":[\"live\",\"link\",\"dtc\",\"stat\"%s%s],\"hz_max\":%u,\"uptime\":%u,\"auth\":%s",
        host_.hasConfig() ? ",\"cfg\"" : "", host_.hasStorage() ? ",\"store\"" : "", kMaxHz, (unsigned)st.uptimeS, allowed(c) ? "true" : "false");
  // Chỉ máy đã có quyền mới được biết mã ghép nối (để trang nhớ cho lần nối không dây sau).
  if (allowed(c)) {
    j.raw(",\"key\":");
    j.str(host_.pairKey());
  }
  j.raw("}");
  if (j.ok()) sendJson(c);
}

void Server::sendCfg(Client& c) {
  NetConfig n;
  memset(&n, 0, sizeof n);
  host_.getConfig(n);
  static const char* const wm[] = {"off", "ap", "sta"};
  static const char* const um[] = {"serial", "net", "midi"};
  JsonBuf j(out_, kOutCap - 1);
  j.fmt("{\"t\":\"cfg\",\"ble\":%s,\"wifi\":\"%s\",\"usb\":\"%s\",\"ssid\":", n.ble ? "true" : "false", wm[n.wifi % 3], um[n.usb % 3]);
  j.str(n.ssid);
  j.fmt(",\"pass_set\":%s,\"ap_ssid\":", n.passSet ? "true" : "false");
  j.str(n.apSsid);
  j.raw(",\"ap_pass\":");
  j.str(n.apPass);
  j.raw(",\"host\":");
  j.str(n.host);
  j.raw(",\"ip\":");
  j.str(n.ip);
  j.raw(",\"key\":");
  j.str(host_.pairKey());
  j.fmt(",\"reboot_needed\":%s}", n.rebootNeeded ? "true" : "false");
  if (j.ok()) sendJson(c);
}

void Server::sendStat(Client& c) {
  DeviceStats s = DeviceStats();
  host_.stats(s);
  JsonBuf j(out_, kOutCap - 1);
  j.fmt("{\"t\":\"stat\",\"heap\":%u,\"heap_min\":%u,\"heap_big\":%u,\"psram\":%u,\"psram_total\":%u,\"uptime\":%u,\"clients\":%d}",
        (unsigned)s.heapFree, (unsigned)s.heapMin, (unsigned)s.heapLargest, (unsigned)s.psramFree, (unsigned)s.psramTotal,
        (unsigned)s.uptimeS, activeClients());
  if (j.ok()) sendJson(c);
}

void Server::handle(Client& c, const char* line) {
  if (line[0] != '{') return;
  char t[10];
  if (!jsonStr(line, "t", t, sizeof t)) return;

  if (!strcmp(t, "hi")) {
    char key[24], codec[8];
    uint32_t now = host_.nowMs();
    if (locked_ && (int32_t)(now - lockUntil_) >= 0) { locked_ = false; badKeys_ = 0; }
    bool badKey = false;
    if (jsonStr(line, "key", key, sizeof key) && key[0]) {
      if (!locked_ && sameKey(key, host_.pairKey())) c.authed = true;
      else {
        badKey = true;
        if (!locked_ && ++badKeys_ >= kBadKeyLimit) { locked_ = true; lockUntil_ = now + kLockMs; }
      }
    }
    if (jsonStr(line, "codec", codec, sizeof codec)) c.bin = !strcmp(codec, "bin1");
    c.hello = true;
    c.lastSeq = 0;
    c.linkHash = 0;
    c.dtcHash = 0;
    c.rawHash = 0;
    c.lastRawMs = 0;
    c.lastLiveMs = 0;
    sendHello(c);
    if (badKey) sendErr(c, "bad_key", locked_ ? "Thử sai quá nhiều lần, chờ 30 giây" : "Sai mã ghép nối");
    return;
  }
  if (!c.hello) return;

  if (!strcmp(t, "ping")) {
    long id = 0;
    jsonInt(line, "id", &id);
    JsonBuf j(out_, kOutCap - 1);
    j.fmt("{\"t\":\"pong\",\"id\":%ld,\"dts\":%u}", id, (unsigned)host_.nowMs());
    if (j.ok()) sendJson(c);
  } else if (!strcmp(t, "sub")) {
    long hz = 0;
    if (jsonInt(line, "hz", &hz)) c.hz = (uint8_t)(hz < 1 ? 1 : (hz > kMaxHz ? kMaxHz : hz));
    char codec[8];
    if (jsonStr(line, "codec", codec, sizeof codec)) c.bin = !strcmp(codec, "bin1");
  } else if (!strcmp(t, "cmd")) {
    // Danh sách trắng. KHÔNG có lệnh ghi hay xóa ECU.
    char cmd[20], be[8];
    if (!jsonStr(line, "c", cmd, sizeof cmd)) return;
    EcuCmd e;
    if (!strcmp(cmd, "ecu_connect")) {
      if (!jsonStr(line, "backend", be, sizeof be) || (strcmp(be, "sim") && strcmp(be, "kline"))) {
        sendErr(c, "cmd_bad", "Thiếu nguồn ECU");
        return;
      }
      e = strcmp(be, "sim") ? ECU_CONNECT_KLINE : ECU_CONNECT_SIM;
    } else if (!strcmp(cmd, "ecu_disconnect")) {
      e = ECU_DISCONNECT;
    } else if (!strcmp(cmd, "ecu_cancel")) {
      e = ECU_CANCEL;
    } else if (!strcmp(cmd, "dtc_read")) {
      e = ECU_DTC;
    } else {
      sendErr(c, "cmd_denied", "Lệnh không được phép");
      return;
    }
    if (!allowed(c)) { sendErr(c, "need_key", "Cần mã ghép nối để gửi lệnh"); return; }
    host_.ecuCommand(e);
  } else if (!strcmp(t, "st")) {
    // Dữ liệu lưu trên máy (tên xe, biển số, nhật ký chat) là riêng tư: chỉ máy đã có quyền mới được xem / sửa.
    if (!host_.hasStorage()) { sendErr(c, "unsupported", "Thiết bị không có bộ nhớ lưu trữ"); return; }
    if (!allowed(c)) { sendErr(c, "need_key", "Cần mã ghép nối để xem dữ liệu lưu trên máy"); return; }
    if (!host_.storageSubmit((int)(&c - cl_), line)) sendErr(c, "busy", "Đang bận, thử lại sau");
  } else if (!strcmp(t, "stat_get")) {
    sendStat(c);
  } else if (!strcmp(t, "cfg_get") || !strcmp(t, "cfg_set")) {
    if (!host_.hasConfig()) { sendErr(c, "unsupported", "Thiết bị không có phần cấu hình"); return; }
    if (!allowed(c)) { sendErr(c, "need_key", "Cần mã ghép nối để đổi cấu hình"); return; }
    if (!strcmp(t, "cfg_set")) {
      NetConfigSet s;
      memset(&s, 0, sizeof s);
      s.ble = s.wifi = s.usb = -1;
      bool b = false;
      char v[8];
      if (jsonBool(line, "ble", &b)) s.ble = b ? 1 : 0;
      if (jsonStr(line, "wifi", v, sizeof v)) s.wifi = !strcmp(v, "off") ? NW_OFF : !strcmp(v, "ap") ? NW_AP : !strcmp(v, "sta") ? NW_STA : -1;
      if (jsonStr(line, "usb", v, sizeof v)) s.usb = !strcmp(v, "serial") ? NU_SERIAL : !strcmp(v, "net") ? NU_NET : !strcmp(v, "midi") ? NU_MIDI : -1;
      s.hasSsid = jsonStr(line, "ssid", s.ssid, sizeof s.ssid);
      s.hasPass = jsonStr(line, "pass", s.pass, sizeof s.pass);
      size_t pl = strlen(s.pass);
      if (s.hasPass && pl != 0 && pl < 8) { sendErr(c, "cfg_bad", "Mật khẩu WiFi phải từ 8 ký tự"); return; }
      jsonBool(line, "reboot", &s.reboot);
      if (!host_.setConfig(s)) { sendErr(c, "cfg_bad", "Cấu hình không hợp lệ"); return; }
    }
    sendCfg(c);
  }
}

void Server::buildLink(bool withFrames) {
  static const char* const st[] = {"idle", "probing", "connected", "lost", "failed"};
  static const char* const sg[] = {"none", "pre", "wake", "identify", "tables", "layout", "done"};
  static const char* const fl[] = {"none", "stuck", "busy", "noresp", "abort", "block"};
  static const char* const vd[] = {"none", "ambiguous", "confident"};
  const ui::LinkInfo& L = link_;
  char ecm[16] = "";
  if (L.ecmValid) {
    JsonBuf e(ecm, sizeof ecm);
    for (int i = 0; i < 5; i++) e.fmt("%s%02X", i ? " " : "", L.ecm[i]);
  }
  JsonBuf j(out_, kOutCap - 1);
  j.fmt("{\"t\":\"link\",\"sim\":%s,\"state\":\"%s\",\"stage\":\"%s\",\"fail\":\"%s\",\"attempt\":%u,\"attempt_max\":%u,\"tables\":[%u,%u],\"ecm\":\"%s\",\"ecm_label\":",
        L.simulated ? "true" : "false", st[L.state % 5], sg[L.stage % 7], fl[L.fail % 6], L.attempt, L.attemptMax, L.tblDone, L.tblTotal, ecm);
  j.str(L.ecmLabel);
  j.raw(",\"profile\":");
  j.str(L.profileId);
  j.raw(",\"layout\":");
  j.str(L.layoutId);
  j.fmt(",\"verdict\":\"%s\",\"conf\":%u,\"cand\":%u,\"reconn\":%u,\"wake\":\"%s\",\"primary\":%u", vd[L.verdict % 3], L.nConfirmed,
        L.nCandidate, (unsigned)L.reconnects, L.wakeVariant == 0 ? "A" : L.wakeVariant == 1 ? "B" : "", L.primaryTable);
  if (withFrames) j.fmt(",\"frames\":%u", (unsigned)L.framesRx);
  j.raw("}");
  if (!j.ok()) out_[0] = 0;
}

void Server::buildDtc() {
  const ui::LinkInfo& L = link_;
  JsonBuf j(out_, kOutCap - 1);
  j.fmt("{\"t\":\"dtc\",\"read\":%s,\"cur\":[", L.dtcRead ? "true" : "false");
  for (int i = 0; i < L.nDtcCur && i < ui::kLinkDtc; i++) j.fmt("%s\"%u-%u\"", i ? "," : "", L.dtcCur[i][0], L.dtcCur[i][1]);
  j.raw("],\"sto\":[");
  for (int i = 0; i < L.nDtcSto && i < ui::kLinkDtc; i++) j.fmt("%s\"%u-%u\"", i ? "," : "", L.dtcSto[i][0], L.dtcSto[i][1]);
  j.raw("]}");
}

void Server::buildRaw() {
  const ui::LinkInfo& L = link_;
  out_[0] = 0;
  if (L.nAux == 0 || L.state != ui::LS_CONNECTED) return;
  JsonBuf j(out_, kOutCap - 1);
  j.raw("{\"t\":\"raw\",\"tb\":[");
  bool any = false;
  for (int i = 0; i < L.nAux && i < ui::kLinkAux; i++) {
    if (L.auxLen[i] == 0) continue;
    j.fmt("%s[%u,\"", any ? "," : "", (unsigned)L.auxId[i]);
    for (int k = 0; k < L.auxLen[i] && k < ui::kLinkAuxBytes; k++) j.fmt("%02X", (unsigned)L.auxData[i][k]);
    j.raw("\"]");
    any = true;
  }
  j.raw("]}");
  if (!j.ok() || !any) out_[0] = 0;
}

void Server::storageTick() {
  int id = -1;
  for (int guard = 0; guard < 8; guard++) {
    int n = host_.storagePoll(&id, out_, kOutCap - 1);
    if (n <= 0) break;
    out_[n] = 0;
    if (id >= 0 && id < kMaxClients && cl_[id].used && cl_[id].hello) sendJson(cl_[id]);
  }
}

void Server::tick() {
  if (host_.hasStorage()) storageTick();
  uint32_t now = host_.nowMs();
  bool any = false;
  for (int i = 0; i < kMaxClients; i++) {
    Client& c = cl_[i];
    if (c.used && c.hello && c.idleMs && now - c.lastRxMs > c.idleMs) c.hello = false;
    any = any || (c.used && c.hello);
  }
  if (!any) return;
  seq_ = host_.snapshot(data_, link_, age_);
  bool connected = link_.state == ui::LS_CONNECTED;

  for (int i = 0; i < kMaxClients; i++) {
    Client& c = cl_[i];
    if (!c.used || !c.hello) continue;

    buildLink(false);
    uint32_t lh = fnv(out_);
    if (out_[0] && (lh != c.linkHash || now - c.lastLinkMs >= kLinkEveryMs)) {
      buildLink(true);
      if (sendJson(c)) { c.linkHash = lh; c.lastLinkMs = now; }
    }
    buildDtc();
    uint32_t dh = fnv(out_);
    if (dh != c.dtcHash && sendJson(c)) c.dtcHash = dh;
    buildRaw();
    if (out_[0] && now - c.lastRawMs >= 200) {   // tối đa ~5 tin/giây; chỉ gửi khi byte đổi
      uint32_t rh = fnv(out_);
      if (rh != c.rawHash && sendJson(c, true)) { c.rawHash = rh; c.lastRawMs = now; }
    }

    // Gửi ngay khi có số mới, chỉ bị giới hạn bởi tần số máy kia yêu cầu.
    uint32_t every = 1000u / c.hz;
    if (!connected && every < kIdleLiveMs) every = kIdleLiveMs;
    // Cho đi sớm tới 1/4 chu kỳ: nhịp đọc ECU (pollMsFor) đặt đúng bằng mốc này nên mỗi số mới được gửi ngay,
    // không phải nằm chờ do hai nhịp lệch pha.
    if (seq_ == c.lastSeq || (c.lastLiveMs && now - c.lastLiveMs < every - every / 4)) continue;
    liveN_++;
    uint16_t q = age_ > 65535u ? 65535u : (uint16_t)age_;
    bool sent;
    if (c.bin) {
      size_t n = encodeLive((uint8_t*)out_, kOutCap, now, liveN_, q, data_);
      sent = n && c.sink->send((const uint8_t*)out_, n, true);
    } else {
      uint32_t ok = 0, cand = 0;
      JsonBuf j(out_, kOutCap - 1);
      j.fmt("{\"t\":\"live\",\"ts\":%u,\"n\":%u,\"q\":%u,\"v\":[", (unsigned)now, liveN_, q);
      for (int k = 0; k < ui::M_COUNT; k++) {
        bool v = data_.valid[k] && isfinite(data_.v[k]);
        if (v) {
          ok |= 1u << k;
          if (data_.candidate[k]) cand |= 1u << k;
        }
        double x = v ? (double)roundf(data_.v[k] * kMetricScale[k]) / kMetricScale[k] : 0.0;
        j.fmt("%s%.7g", k ? "," : "", x);
      }
      j.fmt("],\"ok\":%u,\"cand\":%u}", (unsigned)ok, (unsigned)cand);
      sent = j.ok() && sendJson(c, true);
    }
    // Đường nghẽn: vẫn đánh dấu đã qua nhịp này, nhịp sau gửi số mới hơn thay vì dồn số cũ.
    c.lastLiveMs = now ? now : 1;
    if (sent) c.lastSeq = seq_;
  }
}

}  // namespace link
}  // namespace moto
