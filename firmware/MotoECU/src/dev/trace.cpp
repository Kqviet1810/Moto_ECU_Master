// trace.cpp - xem trace.h
#include "trace.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../link/json_min.h"
#include "../profiles/profile_db.h"

namespace moto {
namespace dev {

using link::JsonBuf;

static const size_t kHexMax = 96;     // số byte tối đa in ra cho một khung (khung dài hơn: len vẫn đúng, thêm "cut":1)
static const size_t kLineMax = 1100;

void Tracer::enable(bool on) {
  if (on) {
    tail_.store(head_.load(std::memory_order_acquire), std::memory_order_release);   // bỏ phần tồn cũ
    baseline_.store(true, std::memory_order_release);
  }
  on_.store(on, std::memory_order_release);
}

size_t Tracer::read(uint8_t* out, size_t cap) {
  if (!cap_) return 0;
  uint32_t t = tail_.load(std::memory_order_relaxed), h = head_.load(std::memory_order_acquire);
  size_t n = h - t;
  if (n > cap) n = cap;
  for (size_t i = 0; i < n; i++) out[i] = b_[(t + i) % cap_];
  tail_.store(t + (uint32_t)n, std::memory_order_release);
  return n;
}

void Tracer::begin(uint32_t tMs) {
  if (!baseline_.exchange(false)) return;
  char buf[64];
  int m = snprintf(buf, sizeof buf, "{\"k\":\"start\",\"t\":%u,\"v\":1,\"clock\":\"transport\"}", (unsigned)tMs);
  line(buf, (size_t)m);
  lastHash_ = 0;     // buộc ghi lại link + bố cục ngay sau đó
  lastLay_ = 0;
  resync_ = true;
}

void Tracer::line(const char* s, size_t n) {
  if (!cap_) return;
  uint32_t h = head_.load(std::memory_order_relaxed), t = tail_.load(std::memory_order_acquire);
  size_t freeB = cap_ - (h - t);
  char drop[48];
  size_t dn = 0;
  if (drops_) dn = (size_t)snprintf(drop, sizeof drop, "{\"k\":\"drop\",\"n\":%u}\n", (unsigned)drops_);
  if (freeB < dn + n + 1) { drops_++; return; }
  for (size_t i = 0; i < dn; i++) b_[(h + i) % cap_] = (uint8_t)drop[i];
  for (size_t i = 0; i < n; i++) b_[(h + dn + i) % cap_] = (uint8_t)s[i];
  b_[(h + dn + n) % cap_] = '\n';
  if (dn) drops_ = 0;
  head_.store(h + (uint32_t)(dn + n + 1), std::memory_order_release);
}

static void hexOut(JsonBuf& j, const uint8_t* p, size_t n) {
  static const char H[] = "0123456789ABCDEF";
  char b[3 * kHexMax + 1];
  size_t m = n < kHexMax ? n : kHexMax, o = 0;
  for (size_t i = 0; i < m; i++) {
    if (i) b[o++] = ' ';
    b[o++] = H[p[i] >> 4];
    b[o++] = H[p[i] & 15];
  }
  b[o] = 0;
  j.raw("\"");
  j.raw(b);
  j.raw("\"");
}

void Tracer::rec(uint32_t tMs, const char* kind, const uint8_t* p, size_t n, size_t total) {
  char buf[400];
  JsonBuf j(buf, sizeof buf);
  j.fmt("{\"k\":\"%s\",\"t\":%u,\"n\":%u,\"len\":%u,\"h\":", kind, (unsigned)tMs, (unsigned)++seq_, (unsigned)total);
  hexOut(j, p, n);
  if (total > kHexMax) j.raw(",\"cut\":1");
  j.raw("}");
  if (j.ok()) line(buf, j.len());
}

void Tracer::frameTap(void* self, FrameLog::Kind kind, uint32_t tMs, const uint8_t* p, size_t n) {
  Tracer* t = static_cast<Tracer*>(self);
  if (!t->enabled()) return;
  t->begin(tMs);
  if (kind == FrameLog::K_TX) t->rec(tMs, "tx", p, n, n);
  else if (kind == FrameLog::K_RX) t->rec(tMs, "rx", p, n, n);
  else if (kind == FrameLog::K_PULSE && n >= 4) {
    char buf[96];
    int m = snprintf(buf, sizeof buf, "{\"k\":\"pulse\",\"t\":%u,\"lo\":%u,\"hi\":%u}", (unsigned)tMs, (unsigned)(p[0] | p[1] << 8), (unsigned)(p[2] | p[3] << 8));
    t->line(buf, (size_t)m);
  } else if (kind == FrameLog::K_DIAG && n >= sizeof(LineDiag)) {
    LineDiag d;
    memcpy(&d, p, sizeof d);
    char buf[300];
    int m = snprintf(buf, sizeof buf,
                     "{\"k\":\"dg\",\"t\":%u,\"lo_us\":%u,\"hi_us\":%u,\"idle_us\":%u,\"idle_low\":%u,\"idle_n\":%u,\"idle_first_low\":%d,"
                     "\"lv\":[%u,%u,%u],\"nz\":[%u,%u],\"heap\":%u}",
                     (unsigned)tMs, (unsigned)d.lowUs, (unsigned)d.highUs, (unsigned)d.idleUs, (unsigned)d.idleLow, (unsigned)d.idleN,
                     d.idleFirstLow == 0xFFFF ? -1 : (int)d.idleFirstLow, d.lvlPre, d.lvlLowEnd, d.lvlHighEnd, d.noiseBefore, d.noiseAfter,
                     (unsigned)d.heap);
    t->line(buf, (size_t)m);
  } else if (kind == FrameLog::K_MARK) {
    char buf[48];
    int m = snprintf(buf, sizeof buf, "{\"k\":\"mark\",\"t\":%u}", (unsigned)tMs);
    t->line(buf, (size_t)m);
  }
}

uint32_t Tracer::hashLink(const ui::LinkInfo& L) {
  uint32_t h = 2166136261u;
  auto mix = [&h](uint32_t v) { h = (h ^ v) * 16777619u; };
  mix(L.present); mix(L.state); mix(L.stage); mix(L.fail); mix(L.attempt); mix(L.attemptMax); mix(L.wakeVariant); mix(L.timing); mix(L.echo);
  mix(L.ecmValid);
  for (int i = 0; i < 5; i++) mix(L.ecm[i]);
  for (const char* p = L.ecmLabel; *p; p++) mix((uint8_t)*p);
  for (const char* p = L.profileId; *p; p++) mix((uint8_t)*p);
  mix(L.nData); mix(L.nEmpty); mix(L.nSilent); mix(L.nBad); mix(L.tblDone); mix(L.tblTotal); mix(L.nList); mix(L.primaryTable);
  mix(L.verdict); mix(L.nConfirmed); mix(L.nCandidate); mix(L.framesScored); mix(L.reconnects); mix(L.simulated);
  for (const char* p = L.layoutId; *p; p++) mix((uint8_t)*p);
  for (int i = 0; i < L.nRank && i < ui::kLinkRank; i++) { mix((uint32_t)L.rank[i].score); mix(L.rank[i].viol); for (const char* p = L.rank[i].id; *p; p++) mix((uint8_t)*p); }
  mix(L.dtcRead); mix(L.nDtcCur); mix(L.nDtcSto);
  for (int i = 0; i < L.nDtcCur && i < ui::kLinkDtc; i++) { mix(L.dtcCur[i][0]); mix(L.dtcCur[i][1]); }
  for (int i = 0; i < L.nDtcSto && i < ui::kLinkDtc; i++) { mix(L.dtcSto[i][0]); mix(L.dtcSto[i][1]); }
  return h ? h : 1;
}

void Tracer::emitLink(uint32_t tMs, const ui::LinkInfo& L) {
  static const char* const st[] = {"idle", "probing", "connected", "lost", "failed"};
  static const char* const sg[] = {"none", "pre", "wake", "identify", "tables", "layout", "done"};
  static const char* const fl[] = {"none", "stuck", "busy", "noresp", "abort", "block"};
  static const char* const vd[] = {"none", "ambiguous", "confident"};
  char buf[kLineMax];
  JsonBuf j(buf, sizeof buf);
  j.fmt("{\"k\":\"link\",\"t\":%u,\"st\":\"%s\",\"stg\":\"%s\",\"fail\":\"%s\",\"att\":%u,\"max\":%u,\"wake\":\"%s\",\"tim\":%d,\"echo\":%u,", (unsigned)tMs,
        st[L.state % 5], sg[L.stage % 7], fl[L.fail % 6], L.attempt, L.attemptMax, L.wakeVariant == 0xFF ? "" : (L.wakeVariant == 0 ? "A" : L.wakeVariant == 1 ? "B" : "C"),
        L.timing == 0xFF ? -1 : (int)L.timing, (unsigned)L.echo);
  char ecm[16] = "";
  if (L.ecmValid) { JsonBuf e(ecm, sizeof ecm); for (int i = 0; i < 5; i++) e.fmt("%s%02X", i ? " " : "", L.ecm[i]); }
  j.fmt("\"ecm\":\"%s\",\"ecm_label\":", ecm);
  j.str(L.ecmLabel);
  j.raw(",\"profile\":");
  j.str(L.profileId);
  j.fmt(",\"tbl\":[%u,%u],\"cnt\":[%u,%u,%u,%u],\"sweep\":%s,\"tables\":[", L.tblDone, L.tblTotal, L.nData, L.nEmpty, L.nSilent, L.nBad, L.sweep ? "true" : "false");
  for (int i = 0; i < L.nList; i++) j.fmt("%s[%u,%u]", i ? "," : "", L.listId[i], L.listLen[i]);
  j.fmt("],\"primary\":%u,\"verdict\":\"%s\",\"lay\":", L.primaryTable, vd[L.verdict % 3]);
  j.str(L.layoutId);
  j.fmt(",\"conf\":%u,\"cand\":%u,\"scored\":%u,\"rank\":[", L.nConfirmed, L.nCandidate, L.framesScored);
  for (int i = 0; i < L.nRank && i < ui::kLinkRank; i++) { j.fmt("%s[", i ? "," : ""); j.str(L.rank[i].id); j.fmt(",%d,%u]", (int)L.rank[i].score, L.rank[i].viol); }
  j.fmt("],\"reconn\":%u,\"sim\":%s,\"dtc\":{\"read\":%s,\"cur\":[", (unsigned)L.reconnects, L.simulated ? "true" : "false", L.dtcRead ? "true" : "false");
  for (int i = 0; i < L.nDtcCur && i < ui::kLinkDtc; i++) j.fmt("%s\"%u-%u\"", i ? "," : "", L.dtcCur[i][0], L.dtcCur[i][1]);
  j.raw("],\"sto\":[");
  for (int i = 0; i < L.nDtcSto && i < ui::kLinkDtc; i++) j.fmt("%s\"%u-%u\"", i ? "," : "", L.dtcSto[i][0], L.dtcSto[i][1]);
  j.raw("]}}");
  if (j.ok()) line(buf, j.len());
}

void Tracer::emitLayout(uint32_t tMs, const DecodeLayout& d) {
  char buf[kLineMax];
  JsonBuf j(buf, sizeof buf);
  j.fmt("{\"k\":\"lay\",\"t\":%u,\"id\":", (unsigned)tMs);
  j.str(d.id);
  j.fmt(",\"table\":%u,\"min\":%u,\"f\":[", d.table, d.minLen);
  for (int i = 0; i < d.nFields; i++) {
    const FieldSpec& f = d.fields[i];
    j.fmt("%s[\"%s\",%u,%u,%.6g,%.6g,\"%c\",%d]", i ? "," : "", signalName(f.sig), f.off, f.len, (double)f.scale, (double)f.bias,
          f.conf == CONF_CONFIRMED ? 'K' : (f.conf == CONF_CANDIDATE ? 'C' : 'R'), f.naFF ? 1 : 0);
  }
  j.raw("],\"c\":[");
  for (int i = 0; i < d.nConsts && d.consts; i++) j.fmt("%s[%u,%u]", i ? "," : "", d.consts[i].off, d.consts[i].val);
  j.raw("]}");
  if (j.ok()) line(buf, j.len());
}

void Tracer::emitVal(uint32_t tMs, const SignalRegistry& reg) {
  char buf[kLineMax];
  JsonBuf j(buf, sizeof buf);
  j.fmt("{\"k\":\"val\",\"t\":%u,\"n\":%u,\"lay\":", (unsigned)tMs, (unsigned)reg.frames);
  j.str(reg.layoutId ? reg.layoutId : "");
  j.fmt(",\"cf\":%d,\"len\":%u,\"p\":", reg.layoutConfident ? 1 : 0, reg.lastRawLen);
  hexOut(j, reg.lastRaw, reg.lastRawLen);
  j.raw(",\"s\":{");
  bool first = true;
  for (int i = 0; i < SGN_COUNT; i++) {
    const SignalValue& v = reg.s[i];
    if (!v.valid || !isfinite(v.v)) continue;
    j.fmt("%s\"%s\":[%.5g,\"%c\"]", first ? "" : ",", signalName((SignalId)i), (double)v.v, v.conf == CONF_CONFIRMED ? 'K' : (v.conf == CONF_CANDIDATE ? 'C' : 'R'));
    first = false;
  }
  j.raw("}}");
  if (j.ok()) line(buf, j.len());
}

void Tracer::onPublish(uint32_t tMs, const ui::LinkInfo& L, const SignalRegistry& reg) {
  if (!enabled()) return;
  begin(tMs);
  if (resync_) {
    resync_ = false;
    lastFrames_ = reg.frames;   // khung đã nhận trước khi bật vết không sinh bản ghi "val" lẻ loi
  }
  uint32_t h = hashLink(L);
  if (h != lastHash_) { lastHash_ = h; emitLink(tMs, L); }
  const DecodeLayout* best = (reg.layoutId && reg.layoutId[0]) ? layoutById(reg.layoutId) : 0;
  if (best != lastLay_) { lastLay_ = best; if (best) emitLayout(tMs, *best); }
  if (reg.frames != lastFrames_) {
    lastFrames_ = reg.frames;
    if (reg.lastRawLen) emitVal(tMs, reg);
  }
}

}  // namespace dev
}  // namespace moto
