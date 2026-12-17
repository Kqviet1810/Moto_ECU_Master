#include "store.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../link/json_min.h"

namespace moto {
namespace store {

using link::JsonBuf;
using link::jsonInt;
using link::jsonStr;

static const char* const kRoot = "/MOTOECU";

void SessionSummary::clear() {
  memset(this, 0, sizeof(*this));
  strcpy(result, "ended");
  strcpy(fail, "none");
  strcpy(verdict, "none");
}

uint32_t crc32Update(uint32_t crc, const uint8_t* d, size_t n) {
  crc = ~crc;
  for (size_t i = 0; i < n; i++) {
    crc ^= d[i];
    for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

// ---------------------------------------------------------------- tiện ích ----------
static void copyStr(char* dst, size_t cap, const char* src) {
  if (!cap) return;
  size_t n = src ? strlen(src) : 0;
  if (n >= cap) n = cap - 1;
  if (n) memcpy(dst, src, n);
  dst[n] = 0;
}
static void tmpName(const char* path, char* out, size_t cap) {
  copyStr(out, cap, path);
  char* slash = strrchr(out, '/');
  char* dot = strrchr(out, '.');
  if (dot && (!slash || dot > slash)) *dot = 0;
  size_t n = strlen(out);
  if (n + 5 <= cap) memcpy(out + n, ".tmp", 5);
}
static long parseNum(const char* s) {
  if (!*s) return -1;
  long v = 0;
  for (; *s; s++) {
    if (*s < '0' || *s > '9') return -1;
    v = v * 10 + (*s - '0');
    if (v > 100000000L) return -1;
  }
  return v;
}
static long parseVid(const char* s) { return (s[0] == 'v' && s[1]) ? parseNum(s + 1) : -1; }

struct Collect {
  DirEntry e[12];
  int n;
  bool more;
};
static bool collectCb(void* u, const DirEntry& e) {
  Collect* c = static_cast<Collect*>(u);
  if (c->n >= 12) { c->more = true; return false; }
  c->e[c->n++] = e;
  return true;
}

// Giữ N số lớn nhất (giảm dần)
struct Top {
  uint32_t v[40];
  int n, cap;
  uint32_t total;
  explicit Top(int c) : n(0), cap(c > 40 ? 40 : c), total(0) {}
  void add(uint32_t x) {
    total++;
    if (cap <= 0) return;
    int i = n < cap ? n : cap - 1;
    if (n == cap && x <= v[cap - 1]) return;
    if (n < cap) n++;
    while (i > 0 && v[i - 1] < x) { v[i] = v[i - 1]; i--; }
    v[i] = x;
  }
};
struct SeqTop {
  Top* t;
};
static bool seqCb(void* u, const DirEntry& e) {
  long s = parseNum(e.name);
  if (e.dir && s >= 0) static_cast<SeqTop*>(u)->t->add((uint32_t)s);
  return true;
}
struct CountCb {
  uint32_t dirs;
};
static bool countDirs(void* u, const DirEntry& e) {
  if (e.dir) static_cast<CountCb*>(u)->dirs++;
  return true;
}

bool Store::mkdirs(const char* path) {
  char p[96];
  copyStr(p, sizeof p, path);
  for (char* c = p + 1; *c; c++) {
    if (*c != '/') continue;
    *c = 0;
    if (!fs_.isDir(p) && !fs_.mkdir(p)) return false;
    *c = '/';
  }
  return fs_.isDir(p) || fs_.mkdir(p);
}

bool Store::writeAtomic(const char* path, const char* text) {
  char tmp[96];
  tmpName(path, tmp, sizeof tmp);
  if (!fs_.writeFile(tmp, reinterpret_cast<const uint8_t*>(text), strlen(text))) return false;
  if (fs_.exists(path) && !fs_.remove(path)) return false;
  return fs_.rename(tmp, path);
}

// Đọc tệp nhỏ; nếu mất điện giữa "xóa cũ" và "đổi tên" thì tệp .tmp là bản mới: dùng nó.
int Store::readText(const char* path, char* out, size_t cap) {
  if (!cap) return -1;
  char tmp[96];
  tmpName(path, tmp, sizeof tmp);
  if (!fs_.exists(path) && fs_.exists(tmp)) fs_.rename(tmp, path);
  int n = fs_.readFile(path, 0, reinterpret_cast<uint8_t*>(out), cap - 1);
  if (n < 0) { out[0] = 0; return -1; }
  out[n] = 0;
  return n;
}

bool Store::removeTree(const char* path) {
  if (!fs_.exists(path)) return true;
  if (!fs_.isDir(path)) return fs_.remove(path);
  for (int guard = 0; guard < 4000; guard++) {
    Collect c;
    c.n = 0;
    c.more = false;
    if (fs_.list(path, collectCb, &c) < 0) return false;
    if (c.n == 0) break;
    int done = 0;
    for (int i = 0; i < c.n; i++) {
      char child[96];
      snprintf(child, sizeof child, "%s/%s", path, c.e[i].name);
      if (removeTree(child)) done++;
    }
    if (!done) return false;
    if (!c.more) break;
  }
  return fs_.removeDir(path);
}

void Store::sessionDir(const char* vid, uint32_t seq, char* out, size_t cap) const {
  if (vid && vid[0]) snprintf(out, cap, "%s/vehicles/%s/sessions/%06lu", kRoot, vid, (unsigned long)seq);
  else snprintf(out, cap, "%s/unmatch/%06lu", kRoot, (unsigned long)seq);
}

bool Store::pathOk(const char* path) {
  if (!path || strncmp(path, "/MOTOECU", 8) != 0) return false;
  if (path[8] != 0 && path[8] != '/') return false;
  if (strstr(path, "..") || strstr(path, "//") || strchr(path, '\\')) return false;
  return strlen(path) < 90;
}

// ---------------------------------------------------------------- khởi động ----------
bool Store::saveDevice() {
  char b[96];
  JsonBuf j(b, sizeof b);
  j.fmt("{\"fmt\":1,\"seq\":%lu,\"vnum\":%lu}", (unsigned long)seq_, (unsigned long)vnum_);
  char p[48];
  snprintf(p, sizeof p, "%s/device.jsn", kRoot);
  return j.ok() && writeAtomic(p, j.c_str());
}

void Store::scanMax() {
  // device.jsn mất hoặc hỏng: quét tên thư mục để số thứ tự không bao giờ trùng với dữ liệu đã có.
  long maxSeq = 0, maxVid = 0;
  char path[96];
  struct Cb {
    static bool seqs(void* u, const DirEntry& e) { long s = parseNum(e.name); long* m = static_cast<long*>(u); if (s > *m) *m = s; return true; }
    static bool vids(void* u, const DirEntry& e) { long s = parseVid(e.name); long* m = static_cast<long*>(u); if (s > *m) *m = s; return true; }
  };
  snprintf(path, sizeof path, "%s/unmatch", kRoot);
  fs_.list(path, Cb::seqs, &maxSeq);
  snprintf(path, sizeof path, "%s/vehicles", kRoot);
  Collect c;
  c.n = 0;
  c.more = false;
  fs_.list(path, collectCb, &c);
  for (int i = 0; i < c.n; i++) {
    long v = parseVid(c.e[i].name);
    if (v > maxVid) maxVid = v;
    snprintf(path, sizeof path, "%s/vehicles/%s/sessions", kRoot, c.e[i].name);
    fs_.list(path, Cb::seqs, &maxSeq);
  }
  seq_ = (uint32_t)maxSeq;
  vnum_ = (uint32_t)maxVid;
}

bool Store::begin() {
  ready_ = false;
  char p[96];
  const char* const dirs[] = {"", "/vehicles", "/unmatch", "/exports", "/shots"};
  for (size_t i = 0; i < sizeof dirs / sizeof dirs[0]; i++) {
    snprintf(p, sizeof p, "%s%s", kRoot, dirs[i]);
    if (!mkdirs(p)) return false;
  }
  snprintf(p, sizeof p, "%s/device.jsn", kRoot);
  char b[128];
  long seq = 0, vn = 0;
  if (readText(p, b, sizeof b) > 0 && jsonInt(b, "seq", &seq) && jsonInt(b, "vnum", &vn) && seq >= 0 && vn >= 0) {
    seq_ = (uint32_t)seq;
    vnum_ = (uint32_t)vn;
    // device.jsn có thể cũ hơn dữ liệu (mất điện giữa hai lần ghi): lấy số lớn hơn
    uint32_t s0 = seq_, v0 = vnum_;
    scanMax();
    if (seq_ < s0) seq_ = s0;
    if (vnum_ < v0) vnum_ = v0;
  } else {
    scanMax();
  }
  if (!saveDevice()) return false;
  ready_ = true;
  return true;
}

// ---------------------------------------------------------------- ghi phiên ----------
bool Store::openSession(Session& s, uint32_t bootMs, const char* csvHeader) {
  s = Session();
  if (!ready_) return false;
  seq_++;
  if (!saveDevice()) return false;
  s.seq = seq_;
  s.bootMs = bootMs;
  sessionDir("", s.seq, s.dir, sizeof s.dir);
  if (!mkdirs(s.dir)) return false;
  char p[96];
  snprintf(p, sizeof p, "%s/samples.csv", s.dir);
  char h[160];
  snprintf(h, sizeof h, "%s\n", csvHeader ? csvHeader : "t_ms");
  if (!fs_.writeFile(p, reinterpret_cast<const uint8_t*>(h), strlen(h))) return false;
  s.open = true;
  return true;
}

void Store::flushSamples(Session& s) {
  if (!s.sbuf) return;
  char p[96];
  snprintf(p, sizeof p, "%s/samples.csv", s.dir);
  fs_.appendFile(p, reinterpret_cast<const uint8_t*>(s.buf), s.sbuf);
  s.sampleBytes += s.sbuf;
  s.sbuf = 0;
}

void Store::addSample(Session& s, uint32_t tMs, const float* v, const bool* valid, int n) {
  if (!s.open) return;
  char row[160];
  int len = snprintf(row, sizeof row, "%lu", (unsigned long)tMs);
  for (int i = 0; i < n && len < (int)sizeof row - 16; i++) {
    if (valid[i]) len += snprintf(row + len, sizeof row - len, ",%.2f", (double)v[i]);
    else row[len++] = ',';
  }
  row[len++] = '\n';
  if (s.sbuf + len > (int)sizeof s.buf) flushSamples(s);
  memcpy(s.buf + s.sbuf, row, len);
  s.sbuf = (uint16_t)(s.sbuf + len);
  s.samples++;
  if (s.sbuf > sizeof s.buf - 200) flushSamples(s);
}

static size_t lineStart(const char* d, size_t from, size_t len) {   // vị trí bắt đầu dòng kế tiếp tính từ `from`
  while (from < len && d[from - 1] != '\n') from++;
  return from;
}

// -- vehicle.jsn
struct VehRec {
  char id[8], name[28], ecm[40], ecmLabel[24];
  long created, sessions, last;
};

static void vehJson(const VehRec& r, JsonBuf& j) {
  j.raw("{\"fmt\":1,\"id\":");
  j.str(r.id);
  j.raw(",\"name\":");
  j.str(r.name);
  j.raw(",\"ecm\":");
  j.str(r.ecm);
  j.raw(",\"ecm_label\":");
  j.str(r.ecmLabel);
  j.fmt(",\"created\":%ld,\"sessions\":%ld,\"last\":%ld}", r.created, r.sessions, r.last);
}

static bool vehParse(const char* b, VehRec& r) {
  memset(&r, 0, sizeof r);
  long fmt = 0;
  if (!jsonInt(b, "fmt", &fmt)) return false;
  jsonStr(b, "id", r.id, sizeof r.id);
  jsonStr(b, "name", r.name, sizeof r.name);
  jsonStr(b, "ecm", r.ecm, sizeof r.ecm);
  jsonStr(b, "ecm_label", r.ecmLabel, sizeof r.ecmLabel);
  jsonInt(b, "created", &r.created);
  jsonInt(b, "sessions", &r.sessions);
  jsonInt(b, "last", &r.last);
  return r.id[0] != 0;
}

bool Store::newVehicle(const char* ecm, const SessionSummary& sum, uint32_t seq, char* vidOut) {
  vnum_++;
  if (!saveDevice()) return false;
  VehRec r;
  memset(&r, 0, sizeof r);
  snprintf(r.id, sizeof r.id, "v%04lu", (unsigned long)(vnum_ % 10000));
  copyStr(r.ecm, sizeof r.ecm, ecm);
  copyStr(r.ecmLabel, sizeof r.ecmLabel, sum.ecmLabel);
  r.created = (long)seq;
  r.last = (long)seq;
  char dir[96];
  snprintf(dir, sizeof dir, "%s/vehicles/%s/sessions", kRoot, r.id);
  if (!mkdirs(dir)) return false;
  char b[320];
  JsonBuf j(b, sizeof b);
  vehJson(r, j);
  snprintf(dir, sizeof dir, "%s/vehicles/%s/vehicle.jsn", kRoot, r.id);
  if (!j.ok() || !writeAtomic(dir, j.c_str())) return false;
  copyStr(vidOut, 8, r.id);
  return true;
}


bool Store::findVehicleByEcm(const char* ecm, char* vidOut) {
  char dir[64];
  snprintf(dir, sizeof dir, "%s/vehicles", kRoot);
  Collect c;
  c.n = 0;
  c.more = false;
  fs_.list(dir, collectCb, &c);
  for (int i = 0; i < c.n; i++) {
    if (!c.e[i].dir || parseVid(c.e[i].name) < 0) continue;
    char p[96], b[320];
    snprintf(p, sizeof p, "%s/%s/vehicle.jsn", dir, c.e[i].name);
    VehRec r;
    if (readText(p, b, sizeof b) > 0 && vehParse(b, r) && strcmp(r.ecm, ecm) == 0) {
      copyStr(vidOut, 8, r.id);
      return true;
    }
  }
  return false;
}

void Store::touchVehicle(const char* vid, uint32_t seq) {
  char p[96], b[320];
  snprintf(p, sizeof p, "%s/vehicles/%s/vehicle.jsn", kRoot, vid);
  VehRec r;
  if (readText(p, b, sizeof b) <= 0 || !vehParse(b, r)) return;
  r.sessions++;
  r.last = (long)seq;
  JsonBuf j(b, sizeof b);
  vehJson(r, j);
  if (j.ok()) writeAtomic(p, j.c_str());
}

// -- profile.jsn: gộp qua các phiên. Trùng thì chỉ tăng bộ đếm; khác thì ghi bổ sung và đưa vào changes.log.
struct Pf {
  char ecm[40], ecmLabel[24], profile[24], layout[24], wake[4], verdict[12];
  long tables, seen, first, last;
};
static void pfJson(const Pf& p, JsonBuf& j) {
  j.raw("{\"fmt\":1,\"ecm\":");
  j.str(p.ecm);
  j.raw(",\"ecm_label\":");
  j.str(p.ecmLabel);
  j.raw(",\"profile\":");
  j.str(p.profile);
  j.raw(",\"layout\":");
  j.str(p.layout);
  j.raw(",\"wake\":");
  j.str(p.wake);
  j.raw(",\"verdict\":");
  j.str(p.verdict);
  j.fmt(",\"tables\":%ld,\"seen\":%ld,\"first\":%ld,\"last\":%ld}", p.tables, p.seen, p.first, p.last);
}

void Store::mergeProfile(const char* vid, const SessionSummary& sum, uint32_t seq) {
  char path[96], clog[96], b[512];
  snprintf(path, sizeof path, "%s/vehicles/%s/profile.jsn", kRoot, vid);
  snprintf(clog, sizeof clog, "%s/vehicles/%s/changes.log", kRoot, vid);
  Pf p;
  memset(&p, 0, sizeof p);
  bool have = false;
  if (readText(path, b, sizeof b) > 0) {
    long fmt = 0;
    if (jsonInt(b, "fmt", &fmt)) {
      have = true;
      jsonStr(b, "ecm", p.ecm, sizeof p.ecm);
      jsonStr(b, "ecm_label", p.ecmLabel, sizeof p.ecmLabel);
      jsonStr(b, "profile", p.profile, sizeof p.profile);
      jsonStr(b, "layout", p.layout, sizeof p.layout);
      jsonStr(b, "wake", p.wake, sizeof p.wake);
      jsonStr(b, "verdict", p.verdict, sizeof p.verdict);
      jsonInt(b, "tables", &p.tables);
      jsonInt(b, "seen", &p.seen);
      jsonInt(b, "first", &p.first);
      jsonInt(b, "last", &p.last);
    }
  }
  if (!have) {
    p.first = (long)seq;
    copyStr(p.ecm, sizeof p.ecm, sum.ecm);
  }
  const bool trusted = strcmp(sum.result, "failed") != 0 && strcmp(sum.result, "cancelled") != 0;
  if (trusted) {
    struct F { const char* name; char* cur; size_t cap; const char* now; };
    F f[] = {{"ecm_label", p.ecmLabel, sizeof p.ecmLabel, sum.ecmLabel}, {"profile", p.profile, sizeof p.profile, sum.profile},
             {"layout", p.layout, sizeof p.layout, sum.layout}, {"wake", p.wake, sizeof p.wake, sum.wake},
             {"verdict", p.verdict, sizeof p.verdict, sum.verdict}};
    for (size_t i = 0; i < sizeof f / sizeof f[0]; i++) {
      if (!f[i].now[0] || strcmp(f[i].cur, f[i].now) == 0) continue;
      if (strcmp(f[i].name, "verdict") == 0 && !strcmp(f[i].now, "none")) continue;
      char line[120];
      int n = have ? snprintf(line, sizeof line, "%06lu %s %s>%s\n", (unsigned long)seq, f[i].name, f[i].cur[0] ? f[i].cur : "-", f[i].now) : 0;
      if (n > 0) fs_.appendFile(clog, reinterpret_cast<const uint8_t*>(line), (size_t)n);
      copyStr(f[i].cur, f[i].cap, f[i].now);
    }
    if (sum.tablesTotal && p.tables != sum.tablesTotal) {
      char line[80];
      int n = !have ? 0 : snprintf(line, sizeof line, "%06lu tables %ld>%u\n", (unsigned long)seq, p.tables, (unsigned)sum.tablesTotal);
      if (n > 0) fs_.appendFile(clog, reinterpret_cast<const uint8_t*>(line), (size_t)n);
      p.tables = sum.tablesTotal;
    }
  }
  p.seen++;
  p.last = (long)seq;
  JsonBuf j(b, sizeof b);
  pfJson(p, j);
  if (j.ok()) writeAtomic(path, j.c_str());
}

bool Store::closeSession(Session& s, const SessionSummary& sum, const char* chatHead, size_t headLen, const char* chatTail, size_t tailLen,
                         const char* dtcJson, const char* extraJson) {
  if (!s.open) return false;
  flushSamples(s);
  char p[100];
  // ---- chat.hex: đầu (lúc dò) + đuôi (cuối phiên), cắt theo dòng, không vượt hạn mức
  uint32_t chatBytes = 0;
  if ((headLen && chatHead) || (tailLen && chatTail)) {
    size_t cap = lim_.chatCap;
    size_t tailUse = tailLen < cap / 4 ? tailLen : cap / 4;
    size_t headUse = headLen < cap - tailUse - 64 ? headLen : cap - tailUse - 64;
    bool headCut = headUse < headLen, tailCut = tailUse < tailLen;
    if (headCut) { while (headUse > 0 && chatHead[headUse - 1] != '\n') headUse--; }
    size_t tailFrom = tailLen - tailUse;
    if (tailCut) tailFrom = lineStart(chatTail, tailFrom ? tailFrom : 1, tailLen);
    snprintf(p, sizeof p, "%s/chat.hex", s.dir);
    fs_.writeFile(p, reinterpret_cast<const uint8_t*>(""), 0);
    if (headUse) { fs_.appendFile(p, reinterpret_cast<const uint8_t*>(chatHead), headUse); chatBytes += (uint32_t)headUse; }
    if (headCut || tailCut || (headUse && tailLen)) {
      const char* gap = headCut || tailCut ? "# ... bo bot doan giua (qua han muc) ...\n" : "# --- cuoi phien ---\n";
      fs_.appendFile(p, reinterpret_cast<const uint8_t*>(gap), strlen(gap));
      chatBytes += (uint32_t)strlen(gap);
    }
    if (tailLen > tailFrom) { fs_.appendFile(p, reinterpret_cast<const uint8_t*>(chatTail + tailFrom), tailLen - tailFrom); chatBytes += (uint32_t)(tailLen - tailFrom); }
  }
  if (dtcJson && *dtcJson) { snprintf(p, sizeof p, "%s/dtc.jsn", s.dir); fs_.writeFile(p, reinterpret_cast<const uint8_t*>(dtcJson), strlen(dtcJson)); }
  if (extraJson && *extraJson) { snprintf(p, sizeof p, "%s/extra.jsn", s.dir); fs_.writeFile(p, reinterpret_cast<const uint8_t*>(extraJson), strlen(extraJson)); }

  // ---- tổng kiểm: đọc lại chat.hex + samples.csv (vừa kiểm dữ liệu đã thật sự nằm trên thẻ)
  uint32_t crc = 0;
  const char* const files[] = {"chat.hex", "samples.csv"};
  for (int f = 0; f < 2; f++) {
    snprintf(p, sizeof p, "%s/%s", s.dir, files[f]);
    uint8_t blk[256];
    for (size_t off = 0;;) {
      int n = fs_.readFile(p, off, blk, sizeof blk);
      if (n <= 0) break;
      crc = crc32Update(crc, blk, (size_t)n);
      off += (size_t)n;
    }
  }

  // ---- gán xe
  s.vid[0] = 0;
  if (sum.ecm[0]) {
    if (!findVehicleByEcm(sum.ecm, s.vid) && !newVehicle(sum.ecm, sum, s.seq, s.vid)) s.vid[0] = 0;
  }

  // ---- meta.jsn
  char b[900];
  JsonBuf j(b, sizeof b);
  j.fmt("{\"fmt\":1,\"seq\":%lu,\"vid\":", (unsigned long)s.seq);
  j.str(s.vid);
  j.raw(",\"result\":");
  j.str(sum.result);
  j.raw(",\"fail\":");
  j.str(sum.fail);
  j.raw(",\"verdict\":");
  j.str(sum.verdict);
  j.raw(",\"ecm\":");
  j.str(sum.ecm);
  j.raw(",\"ecm_label\":");
  j.str(sum.ecmLabel);
  j.raw(",\"profile\":");
  j.str(sum.profile);
  j.raw(",\"layout\":");
  j.str(sum.layout);
  j.raw(",\"wake\":");
  j.str(sum.wake);
  j.fmt(",\"timing\":%u,\"attempts\":%u,\"tables_done\":%u,\"tables_total\":%u,\"frames\":%lu,\"reconn\":%lu,\"probe_ms\":%lu,\"dur_ms\":%lu,",
        (unsigned)sum.timing, (unsigned)sum.attempts, (unsigned)sum.tablesDone, (unsigned)sum.tablesTotal, (unsigned long)sum.frames,
        (unsigned long)sum.reconn, (unsigned long)sum.probeMs, (unsigned long)sum.durationMs);
  j.fmt("\"vbat_mv\":%u,\"sim\":%d,\"boot_ms\":%lu,\"clock\":%lu,\"samples\":%lu,\"chat_bytes\":%lu,\"crc\":\"%08lX\",\"fw\":", (unsigned)sum.vbatMv,
        sum.simulated ? 1 : 0, (unsigned long)s.bootMs, (unsigned long)sum.clockUnix, (unsigned long)s.samples, (unsigned long)chatBytes,
        (unsigned long)crc);
  j.str(sum.fw);
  j.raw(",\"decoder\":");
  j.str(sum.decoder);
  j.raw("}");
  bool ok = j.ok();
  if (ok) { snprintf(p, sizeof p, "%s/meta.jsn", s.dir); ok = writeAtomic(p, j.c_str()); }

  // ---- hồ sơ ECU + chuyển phiên vào thư mục của xe
  if (s.vid[0]) {
    mergeProfile(s.vid, sum, s.seq);
    touchVehicle(s.vid, s.seq);
    char dst[96], parent[96];
    sessionDir(s.vid, s.seq, dst, sizeof dst);
    snprintf(parent, sizeof parent, "%s/vehicles/%s/sessions", kRoot, s.vid);
    if (mkdirs(parent) && fs_.rename(s.dir, dst)) copyStr(s.dir, sizeof s.dir, dst);
  }
  s.open = false;
  enforceQuota();
  return ok;
}

void Store::abandonSession(Session& s) {
  if (s.open) removeTree(s.dir);
  s.open = false;
}

// ---------------------------------------------------------------- đọc / quản lý ----------
bool Store::info(StoreInfo& o) {
  memset(&o, 0, sizeof o);
  o.ready = ready_;
  if (!ready_) return false;
  o.total = fs_.totalBytes();
  o.free = fs_.freeBytes();
  char dir[64];
  snprintf(dir, sizeof dir, "%s/unmatch", kRoot);
  CountCb cc = {0};
  fs_.list(dir, countDirs, &cc);
  o.unmatched = (uint16_t)cc.dirs;
  snprintf(dir, sizeof dir, "%s/vehicles", kRoot);
  Collect c;
  c.n = 0;
  c.more = false;
  fs_.list(dir, collectCb, &c);
  for (int i = 0; i < c.n; i++) {
    if (parseVid(c.e[i].name) < 0) continue;
    o.vehicles++;
    char p[96];
    snprintf(p, sizeof p, "%s/%s/sessions", dir, c.e[i].name);
    CountCb k = {0};
    fs_.list(p, countDirs, &k);
    o.sessions = (uint16_t)(o.sessions + k.dirs);
  }
  o.sessions = (uint16_t)(o.sessions + o.unmatched);
  return true;
}

int Store::listVehicles(VehicleRow* out, int max, int skip) {
  if (!ready_) return -1;
  char dir[64];
  snprintf(dir, sizeof dir, "%s/vehicles", kRoot);
  Top top(skip + max);
  struct Cb {
    static bool f(void* u, const DirEntry& e) { long v = parseVid(e.name); if (e.dir && v >= 0) static_cast<Top*>(u)->add((uint32_t)v); return true; }
  };
  fs_.list(dir, Cb::f, &top);
  int n = 0;
  for (int i = skip; i < top.n && n < max; i++, n++) {
    VehicleRow& r = out[n];
    memset(&r, 0, sizeof r);
    snprintf(r.id, sizeof r.id, "v%04lu", (unsigned long)(top.v[i] % 10000));
    char p[96], b[320];
    snprintf(p, sizeof p, "%s/%s/vehicle.jsn", dir, r.id);
    VehRec v;
    if (readText(p, b, sizeof b) > 0 && vehParse(b, v)) {
      copyStr(r.name, sizeof r.name, v.name);
      copyStr(r.ecm, sizeof r.ecm, v.ecm);
      copyStr(r.ecmLabel, sizeof r.ecmLabel, v.ecmLabel);
      r.sessions = (uint16_t)v.sessions;
      r.lastSeq = (uint32_t)v.last;
    }
  }
  return n;
}

int Store::listSessions(const char* vid, SessionRow* out, int max, int skip) {
  if (!ready_) return -1;
  char dir[96];
  if (vid && vid[0]) snprintf(dir, sizeof dir, "%s/vehicles/%s/sessions", kRoot, vid);
  else snprintf(dir, sizeof dir, "%s/unmatch", kRoot);
  Top top(skip + max);
  SeqTop st = {&top};
  fs_.list(dir, seqCb, &st);
  int n = 0;
  for (int i = skip; i < top.n && n < max; i++, n++) {
    SessionRow& r = out[n];
    memset(&r, 0, sizeof r);
    r.seq = top.v[i];
    copyStr(r.vid, sizeof r.vid, vid);
    char sd[96], p[110], b[900];
    sessionDir(vid, r.seq, sd, sizeof sd);
    snprintf(p, sizeof p, "%s/meta.jsn", sd);
    if (readText(p, b, sizeof b) > 0) {
      jsonStr(b, "result", r.result, sizeof r.result);
      jsonStr(b, "ecm", r.ecm, sizeof r.ecm);
      long d = 0, sim = 0;
      if (jsonInt(b, "dur_ms", &d)) r.durationS = (uint32_t)(d / 1000);
      if (jsonInt(b, "sim", &sim)) r.simulated = sim != 0;
    } else {
      copyStr(r.result, sizeof r.result, "?");
    }
    snprintf(p, sizeof p, "%s/pin", sd);
    r.pinned = fs_.exists(p);
    snprintf(p, sizeof p, "%s/reduced", sd);
    r.reduced = fs_.exists(p);
  }
  return n;
}

bool Store::setPinned(const char* vid, uint32_t seq, bool pin) {
  char sd[96], p[110];
  sessionDir(vid, seq, sd, sizeof sd);
  if (!fs_.isDir(sd)) return false;
  snprintf(p, sizeof p, "%s/pin", sd);
  if (pin) return fs_.exists(p) || fs_.writeFile(p, reinterpret_cast<const uint8_t*>("1"), 1);
  return !fs_.exists(p) || fs_.remove(p);
}

bool Store::deleteSession(const char* vid, uint32_t seq) {
  char sd[96];
  sessionDir(vid, seq, sd, sizeof sd);
  if (!fs_.isDir(sd)) return false;
  return removeTree(sd);
}

bool Store::deleteVehicle(const char* vid) {
  if (!vid || parseVid(vid) < 0) return false;
  char d[96];
  snprintf(d, sizeof d, "%s/vehicles/%s", kRoot, vid);
  return removeTree(d);
}

bool Store::renameVehicle(const char* vid, const char* name) {
  if (!vid || parseVid(vid) < 0 || !name) return false;
  char p[96], b[320];
  snprintf(p, sizeof p, "%s/vehicles/%s/vehicle.jsn", kRoot, vid);
  VehRec r;
  if (readText(p, b, sizeof b) <= 0 || !vehParse(b, r)) return false;
  copyStr(r.name, sizeof r.name, name);
  JsonBuf j(b, sizeof b);
  vehJson(r, j);
  return j.ok() && writeAtomic(p, j.c_str());
}

bool Store::format() {
  ready_ = false;
  if (!removeTree(kRoot)) return false;
  seq_ = vnum_ = 0;
  return begin();
}

int Store::readFile(const char* path, size_t offset, uint8_t* out, size_t cap) {
  if (!pathOk(path)) return -1;
  return fs_.readFile(path, offset, out, cap);
}
int64_t Store::fileSize(const char* path) {
  if (!pathOk(path)) return -1;
  return fs_.fileSize(path);
}
int Store::listDir(const char* path, IFs::ListFn fn, void* user) {
  if (!pathOk(path)) return -1;
  return fs_.list(path, fn, user);
}

// ---------------------------------------------------------------- hạn mức ----------
bool Store::reduceSession(const char* dir) {
  char p[110];
  snprintf(p, sizeof p, "%s/reduced", dir);
  if (fs_.exists(p)) return false;
  const char* const drop[] = {"chat.hex", "samples.csv", "extra.jsn"};
  for (size_t i = 0; i < sizeof drop / sizeof drop[0]; i++) {
    snprintf(p, sizeof p, "%s/%s", dir, drop[i]);
    if (fs_.exists(p)) fs_.remove(p);
  }
  snprintf(p, sizeof p, "%s/reduced", dir);
  return fs_.writeFile(p, reinterpret_cast<const uint8_t*>("1"), 1);
}

void Store::reduceOld() {
  char vroot[64];
  snprintf(vroot, sizeof vroot, "%s/vehicles", kRoot);
  Collect c;
  c.n = 0;
  c.more = false;
  fs_.list(vroot, collectCb, &c);
  for (int i = 0; i < c.n; i++) {
    if (parseVid(c.e[i].name) < 0) continue;
    char sdir[96];
    snprintf(sdir, sizeof sdir, "%s/%s/sessions", vroot, c.e[i].name);
    int keep = lim_.keepFull > 32 ? 32 : lim_.keepFull;
    Top top(keep);
    SeqTop st = {&top};
    fs_.list(sdir, seqCb, &st);
    if (top.total <= (uint32_t)keep || top.n == 0) continue;
    uint32_t threshold = top.v[top.n - 1];   // các phiên cũ hơn mức này bị rút gọn
    // duyệt từng đợt 12 phiên cũ nhất còn đầy đủ
    for (int round = 0; round < 200; round++) {
      Collect s;
      s.n = 0;
      s.more = false;
      struct Pick {
        static bool f(void* u, const DirEntry& e) {
          Collect* cc = static_cast<Collect*>(u);
          long q = parseNum(e.name);
          if (!e.dir || q < 0 || cc->n >= 12) return true;
          cc->e[cc->n++] = e;
          return true;
        }
      };
      fs_.list(sdir, Pick::f, &s);
      int did = 0;
      for (int k = 0; k < s.n; k++) {
        long q = parseNum(s.e[k].name);
        if (q < 0 || (uint32_t)q >= threshold) continue;
        char sd[110], pin[120];
        snprintf(sd, sizeof sd, "%s/%s", sdir, s.e[k].name);
        snprintf(pin, sizeof pin, "%s/pin", sd);
        if (fs_.exists(pin)) continue;
        if (reduceSession(sd)) did++;
      }
      if (!did) break;
    }
  }
}

void Store::trimUnmatched() {
  char dir[64];
  snprintf(dir, sizeof dir, "%s/unmatch", kRoot);
  Top top(lim_.unmatchedKeep > 40 ? 40 : lim_.unmatchedKeep);
  SeqTop st = {&top};
  fs_.list(dir, seqCb, &st);
  if (top.total <= (uint32_t)top.cap || top.n == 0) return;
  uint32_t threshold = top.v[top.n - 1];
  for (int round = 0; round < 50; round++) {
    Collect c;
    c.n = 0;
    c.more = false;
    fs_.list(dir, collectCb, &c);
    int did = 0;
    for (int i = 0; i < c.n; i++) {
      long q = parseNum(c.e[i].name);
      if (q < 0 || (uint32_t)q >= threshold) continue;
      char sd[96], pin[110];
      snprintf(sd, sizeof sd, "%s/%s", dir, c.e[i].name);
      snprintf(pin, sizeof pin, "%s/pin", sd);
      if (fs_.exists(pin)) continue;
      if (removeTree(sd)) did++;
    }
    if (!did) break;
  }
}

// Số thứ tự nhỏ nhất chưa ghim trong một thư mục phiên (kiểm 3 số nhỏ nhất đủ vì ghim hiếm). false nếu không có.
struct Smallest {
  uint32_t v[3];
  int n;
};
static bool smallestCb(void* u, const DirEntry& e) {
  Smallest* s = static_cast<Smallest*>(u);
  long q = parseNum(e.name);
  if (!e.dir || q < 0) return true;
  uint32_t x = (uint32_t)q;
  if (s->n == 3 && x >= s->v[2]) return true;
  int i = s->n < 3 ? s->n : 2;
  if (s->n < 3) s->n++;
  while (i > 0 && s->v[i - 1] > x) { s->v[i] = s->v[i - 1]; i--; }
  s->v[i] = x;
  return true;
}

// Phiên cũ nhất không ghim ở mọi nơi (dùng khi sắp hết chỗ).
bool Store::oldestSession(char* vidOut, uint32_t* seqOut) {
  bool found = false;
  uint32_t best = 0xFFFFFFFFu;
  char bestVid[8] = "";
  char d[96];
  Collect c;
  c.n = 0;
  c.more = false;
  snprintf(d, sizeof d, "%s/vehicles", kRoot);
  fs_.list(d, collectCb, &c);
  // mục 0 = chưa ra xe, các mục sau = từng xe
  for (int i = -1; i < c.n; i++) {
    const char* vid = "";
    char dir[110];
    if (i < 0) snprintf(dir, sizeof dir, "%s/unmatch", kRoot);
    else {
      if (parseVid(c.e[i].name) < 0) continue;
      vid = c.e[i].name;
      snprintf(dir, sizeof dir, "%s/%s/sessions", d, vid);
    }
    Smallest sm;
    sm.n = 0;
    fs_.list(dir, smallestCb, &sm);
    for (int k = 0; k < sm.n; k++) {
      char pin[130];
      snprintf(pin, sizeof pin, "%s/%06lu/pin", dir, (unsigned long)sm.v[k]);
      if (fs_.exists(pin)) continue;
      if (sm.v[k] < best) { best = sm.v[k]; copyStr(bestVid, sizeof bestVid, vid); found = true; }
      break;
    }
  }
  if (found) { copyStr(vidOut, 8, bestVid); *seqOut = best; }
  return found;
}

void Store::enforceQuota() {
  if (!ready_) return;
  reduceOld();
  trimUnmatched();
  for (int i = 0; i < 60 && fs_.freeBytes() < lim_.minFreeBytes; i++) {
    char vid[8];
    uint32_t seq;
    if (!oldestSession(vid, &seq)) break;
    if (!deleteSession(vid, seq)) break;
  }
}

}  // namespace store
}  // namespace moto
