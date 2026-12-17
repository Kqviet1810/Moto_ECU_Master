// storage_api.cpp - xem storage_api.h
#include "storage_api.h"
#include <stdio.h>
#include <string.h>
#include "../link/json_min.h"

namespace moto {
namespace store {

using link::JsonBuf;
using link::jsonBool;
using link::jsonInt;
using link::jsonStr;

size_t base64Encode(const uint8_t* in, size_t n, char* out, size_t cap) {
  static const char T[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  size_t need = (n + 2) / 3 * 4;
  if (cap < need + 1) return 0;
  size_t o = 0;
  for (size_t i = 0; i < n; i += 3) {
    uint32_t v = (uint32_t)in[i] << 16;
    if (i + 1 < n) v |= (uint32_t)in[i + 1] << 8;
    if (i + 2 < n) v |= in[i + 2];
    out[o++] = T[(v >> 18) & 63];
    out[o++] = T[(v >> 12) & 63];
    out[o++] = i + 1 < n ? T[(v >> 6) & 63] : '=';
    out[o++] = i + 2 < n ? T[v & 63] : '=';
  }
  out[o] = 0;
  return o;
}

static bool vidOk(const char* v) {
  size_t n = strlen(v);
  if (n > 7) return false;
  for (size_t i = 0; i < n; i++) {
    char c = v[i];
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) return false;
  }
  return true;
}
static bool fileOk(const char* f) {
  size_t n = strlen(f);
  if (!n || n > 12 || f[0] == '.') return false;
  for (size_t i = 0; i < n; i++) {
    char c = f[i];
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '_')) return false;
  }
  return strstr(f, "..") == 0;
}
static bool vehicleFile(const char* f) { return !strcmp(f, "vehicle.jsn") || !strcmp(f, "profile.jsn") || !strcmp(f, "changes.log"); }

StorageApi::StorageApi(Store& st, Recorder* rec)
    : st_(st), rec_(rec), media_("flash"), simFn_(0), simUser_(0), reqW_(0), reqR_(0), respW_(0), respR_(0), respDW_(0), respDR_(0) {
  subLock_.clear();
  memset(req_, 0, sizeof req_);
  memset(resp_, 0, sizeof resp_);
  memset(respD_, 0, sizeof respD_);
}

bool StorageApi::submit(int client, const char* line) {
  while (subLock_.test_and_set(std::memory_order_acquire)) {}   // đoạn găng ngắn (vài chục byte)
  uint8_t w = reqW_.load(std::memory_order_relaxed), r = reqR_.load(std::memory_order_acquire);
  bool ok = (uint8_t)(w - r) < kApiQueue;
  if (ok) {
    Req& q = req_[w % kApiQueue];
    q.client = client;
    snprintf(q.line, sizeof q.line, "%s", line);
    reqW_.store((uint8_t)(w + 1), std::memory_order_release);
  }
  subLock_.clear(std::memory_order_release);
  return ok;
}

static int takeResp(const StorageApi::Resp* ring, std::atomic<uint8_t>& rd, std::atomic<uint8_t>& wr, int* client, char* out, size_t cap) {
  uint8_t r = rd.load(std::memory_order_relaxed), w = wr.load(std::memory_order_acquire);
  if (r == w) return 0;
  const StorageApi::Resp& p = ring[r % kApiQueue];
  size_t n = strlen(p.text);
  if (n + 1 > cap) n = 0;
  if (n) memcpy(out, p.text, n + 1);
  if (client) *client = p.client;
  rd.store((uint8_t)(r + 1), std::memory_order_release);
  return (int)n;
}

int StorageApi::poll(int* client, char* out, size_t cap) { return takeResp(resp_, respR_, respW_, client, out, cap); }
int StorageApi::pollDev(char* out, size_t cap) { return takeResp(respD_, respDR_, respDW_, 0, out, cap); }

bool StorageApi::run() {
  uint8_t r = reqR_.load(std::memory_order_relaxed), w = reqW_.load(std::memory_order_acquire);
  if (r == w) return false;
  const Req& q = req_[r % kApiQueue];
  const int client = q.client;   // chép hết ra trước khi trả ô cho luồng gửi: sau đó ô có thể bị ghi đè
  const bool dev = client >= kDevClient;
  std::atomic<uint8_t>& wp = dev ? respDW_ : respW_;
  uint8_t rw = wp.load(std::memory_order_relaxed), rr = (dev ? respDR_ : respR_).load(std::memory_order_acquire);
  if ((uint8_t)(rw - rr) >= kApiQueue) return false;   // chưa có chỗ trả lời: để yêu cầu nằm đó
  Resp& out = (dev ? respD_ : resp_)[rw % kApiQueue];
  out.client = client;
  out.text[0] = 0;
  char line[kApiReqCap];
  memcpy(line, q.line, sizeof line);
  reqR_.store((uint8_t)(r + 1), std::memory_order_release);
  handle(client, line, out);
  wp.store((uint8_t)(rw + 1), std::memory_order_release);
  return true;
}

void StorageApi::fail(Resp& out, const char* op, long rq, const char* err) {
  JsonBuf j(out.text, kApiRespCap);
  j.raw("{\"t\":\"st\",\"op\":");
  j.str(op);
  j.fmt(",\"rq\":%ld,\"ok\":false,\"err\":", rq);
  j.str(err);
  j.raw("}");
}
void StorageApi::okOnly(Resp& out, const char* op, long rq, bool ok) {
  if (!ok) { fail(out, op, rq, "io"); return; }
  JsonBuf j(out.text, kApiRespCap);
  j.raw("{\"t\":\"st\",\"op\":");
  j.str(op);
  j.fmt(",\"rq\":%ld,\"ok\":true}", rq);
}

namespace {
struct FilesCtx {
  JsonBuf* j;
  int n;
};
bool filesCb(void* u, const DirEntry& e) {
  FilesCtx* c = static_cast<FilesCtx*>(u);
  if (e.dir || e.name[0] == '.' || c->n >= 10) return true;
  const char* dot = strrchr(e.name, '.');
  if (dot && !strcmp(dot, ".tmp")) return true;
  c->j->fmt("%s{\"n\":", c->n ? "," : "");
  c->j->str(e.name);
  c->j->fmt(",\"s\":%lu}", (unsigned long)e.size);
  c->n++;
  return true;
}
}  // namespace

void StorageApi::handle(int, const char* line, Resp& out) {
  char op[10] = "";
  long rq = 0;
  jsonInt(line, "rq", &rq);
  if (!jsonStr(line, "op", op, sizeof op)) { fail(out, "?", rq, "bad"); return; }
  if (!st_.ready()) { fail(out, op, rq, "nostore"); return; }
  char vid[10] = "";
  jsonStr(line, "vid", vid, sizeof vid);
  if (!vidOk(vid)) { fail(out, op, rq, "bad"); return; }
  long seq = 0;
  jsonInt(line, "seq", &seq);
  long skip = 0;
  jsonInt(line, "skip", &skip);
  if (skip < 0 || skip > 10000) skip = 0;
  if (seq < 0) seq = 0;
  const bool recording = rec_ && rec_->recording();

  if (!strcmp(op, "info")) {
    StoreInfo in;
    st_.info(in);
    JsonBuf j(out.text, kApiRespCap);
    j.fmt("{\"t\":\"st\",\"op\":\"info\",\"rq\":%ld,\"ok\":true,\"media\":\"%s\",\"total_mb\":%lu,\"free_mb\":%lu,\"veh\":%u,\"ses\":%u,\"unm\":%u,"
          "\"rec\":%s,\"saved\":%lu,\"rec_sim\":%s,\"save_fail\":%s}",
          rq, media_, (unsigned long)(in.total >> 20), (unsigned long)(in.free >> 20), (unsigned)in.vehicles, (unsigned)in.sessions,
          (unsigned)in.unmatched, recording ? "true" : "false", rec_ ? (unsigned long)rec_->savedCount() : 0ul,
          rec_ && rec_->recordSim() ? "true" : "false", rec_ && rec_->lastSaveFailed() ? "true" : "false");
    if (!j.ok()) fail(out, op, rq, "big");
  } else if (!strcmp(op, "veh")) {
    VehicleRow rows[kVehPage + 1];
    int n = st_.listVehicles(rows, kVehPage + 1, (int)skip);
    if (n < 0) { fail(out, op, rq, "io"); return; }
    bool more = n > kVehPage;
    if (n > kVehPage) n = kVehPage;
    JsonBuf j(out.text, kApiRespCap);
    j.fmt("{\"t\":\"st\",\"op\":\"veh\",\"rq\":%ld,\"ok\":true,\"skip\":%ld,\"more\":%s,\"v\":[", rq, skip, more ? "true" : "false");
    for (int i = 0; i < n; i++) {
      j.fmt("%s{\"id\":", i ? "," : "");
      j.str(rows[i].id);
      j.raw(",\"name\":");
      j.str(rows[i].name);
      j.raw(",\"ecm\":");
      j.str(rows[i].ecm);
      j.raw(",\"lab\":");
      j.str(rows[i].ecmLabel);
      j.fmt(",\"n\":%u,\"last\":%lu}", (unsigned)rows[i].sessions, (unsigned long)rows[i].lastSeq);
    }
    j.raw("]}");
    if (!j.ok()) fail(out, op, rq, "big");
  } else if (!strcmp(op, "ses")) {
    SessionRow rows[kSesPage + 1];
    int n = st_.listSessions(vid, rows, kSesPage + 1, (int)skip);
    if (n < 0) { fail(out, op, rq, "io"); return; }
    bool more = n > kSesPage;
    if (n > kSesPage) n = kSesPage;
    JsonBuf j(out.text, kApiRespCap);
    j.raw("{\"t\":\"st\",\"op\":\"ses\",\"rq\":");
    j.fmt("%ld,\"ok\":true,\"vid\":", rq);
    j.str(vid);
    j.fmt(",\"skip\":%ld,\"more\":%s,\"s\":[", skip, more ? "true" : "false");
    for (int i = 0; i < n; i++) {
      j.fmt("%s{\"q\":%lu,\"r\":", i ? "," : "", (unsigned long)rows[i].seq);
      j.str(rows[i].result);
      j.fmt(",\"d\":%lu,\"pin\":%d,\"red\":%d,\"sim\":%d}", (unsigned long)rows[i].durationS, rows[i].pinned ? 1 : 0, rows[i].reduced ? 1 : 0,
            rows[i].simulated ? 1 : 0);
    }
    j.raw("]}");
    if (!j.ok()) fail(out, op, rq, "big");
  } else if (!strcmp(op, "files")) {
    if (seq <= 0) { fail(out, op, rq, "bad"); return; }
    char dir[96];
    st_.sessionDir(vid, (uint32_t)seq, dir, sizeof dir);
    JsonBuf j(out.text, kApiRespCap);
    j.fmt("{\"t\":\"st\",\"op\":\"files\",\"rq\":%ld,\"ok\":true,\"f\":[", rq);
    FilesCtx c = {&j, 0};
    int r = st_.listDir(dir, filesCb, &c);
    j.raw("]}");
    if (r < 0) { fail(out, op, rq, "nofile"); return; }
    if (!j.ok()) fail(out, op, rq, "big");
  } else if (!strcmp(op, "get")) {
    char f[16] = "";
    long off = 0;
    jsonInt(line, "off", &off);
    if (!jsonStr(line, "f", f, sizeof f) || !fileOk(f) || off < 0) { fail(out, op, rq, "bad"); return; }
    char path[128];
    if (seq > 0) {
      char dir[96];
      st_.sessionDir(vid, (uint32_t)seq, dir, sizeof dir);
      snprintf(path, sizeof path, "%s/%s", dir, f);
    } else {
      if (!vid[0] || !vehicleFile(f)) { fail(out, op, rq, "bad"); return; }
      snprintf(path, sizeof path, "/MOTOECU/vehicles/%s/%s", vid, f);
    }
    int64_t size = st_.fileSize(path);
    if (size < 0) { fail(out, op, rq, "nofile"); return; }
    uint8_t buf[kGetChunk];
    int n = st_.readFile(path, (size_t)off, buf, sizeof buf);
    if (n < 0) { fail(out, op, rq, "io"); return; }
    char b64[kGetChunk / 3 * 4 + 8];
    if (!base64Encode(buf, (size_t)n, b64, sizeof b64)) { fail(out, op, rq, "big"); return; }
    uint32_t crc = crc32Update(0, buf, (size_t)n);
    JsonBuf j(out.text, kApiRespCap);
    j.fmt("{\"t\":\"st\",\"op\":\"get\",\"rq\":%ld,\"ok\":true,\"f\":", rq);
    j.str(f);
    j.fmt(",\"off\":%ld,\"n\":%d,\"size\":%lu,\"eof\":%s,\"crc\":\"%08lX\",\"b\":\"%s\"}", off, n, (unsigned long)size,
          (off + n >= size) ? "true" : "false", (unsigned long)crc, b64);
    if (!j.ok()) fail(out, op, rq, "big");
  } else if (!strcmp(op, "pin")) {
    bool on = true;
    jsonBool(line, "on", &on);
    if (!vid[0] || seq <= 0) { fail(out, op, rq, "bad"); return; }
    okOnly(out, op, rq, st_.setPinned(vid, (uint32_t)seq, on));
  } else if (!strcmp(op, "del")) {
    if (recording) { fail(out, op, rq, "busy"); return; }
    if (seq <= 0) { fail(out, op, rq, "bad"); return; }
    okOnly(out, op, rq, st_.deleteSession(vid, (uint32_t)seq));
  } else if (!strcmp(op, "delveh")) {
    if (recording) { fail(out, op, rq, "busy"); return; }
    if (!vid[0]) { fail(out, op, rq, "bad"); return; }
    okOnly(out, op, rq, st_.deleteVehicle(vid));
  } else if (!strcmp(op, "ren")) {
    char name[28];
    if (!vid[0] || !jsonStr(line, "name", name, sizeof name)) { fail(out, op, rq, "bad"); return; }
    okOnly(out, op, rq, st_.renameVehicle(vid, name));
  } else if (!strcmp(op, "fmt")) {
    char cf[10] = "";
    jsonStr(line, "confirm", cf, sizeof cf);
    if (strcmp(cf, "FORMAT")) { fail(out, op, rq, "confirm"); return; }
    if (recording) { fail(out, op, rq, "busy"); return; }
    okOnly(out, op, rq, st_.format());
  } else if (!strcmp(op, "sim")) {
    bool on = false;
    if (!rec_ || !jsonBool(line, "on", &on)) { fail(out, op, rq, "bad"); return; }
    rec_->setRecordSim(on);
    if (simFn_) simFn_(simUser_, on);
    okOnly(out, op, rq, true);
  } else {
    fail(out, op, rq, "unknown");
  }
}

}  // namespace store
}  // namespace moto
