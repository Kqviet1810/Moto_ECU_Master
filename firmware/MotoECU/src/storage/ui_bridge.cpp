// ui_bridge.cpp - xem ui_bridge.h
#include "ui_bridge.h"
#include <stdio.h>
#include <string.h>

namespace moto {
namespace store {

void asciiOnly(const char* in, char* out, size_t cap) {
  if (!cap) return;
  size_t n = 0;
  for (const unsigned char* p = (const unsigned char*)in; *p && n + 1 < cap; p++) {
    if (*p >= 0x80) {
      if (*p >= 0xC0) out[n++] = '?';     // byte đầu của ký tự nhiều byte; các byte nối (0x80..0xBF) bỏ qua
    } else if (*p >= 0x20) {
      out[n++] = (char)*p;
    }
  }
  out[n] = 0;
}

static void copyId(char* dst, size_t cap, const char* src) {
  size_t n = 0;
  while (src[n] && n + 1 < cap) { dst[n] = src[n]; n++; }
  dst[n] = 0;
}

static uint8_t resultCode(const char* r) {
  if (!strcmp(r, "failed")) return ui::SR_FAILED;
  if (!strcmp(r, "lost")) return ui::SR_LOST;
  if (!strcmp(r, "ended") || !strcmp(r, "connected")) return ui::SR_ENDED;
  return ui::SR_CANCELLED;
}

void buildStoreView(Store& st, Recorder* rec, bool onSd, const ui::StoreReq& req, ui::StoreView& v) {
  v.clear();
  v.present = true;
  v.ready = st.ready();
  if (!v.ready) return;
  StoreInfo in;
  st.info(in);
  v.onSd = onSd;
  v.rec = rec && rec->recording();
  v.recSim = rec && rec->recordSim();
  v.saveFail = rec && rec->lastSaveFailed();
  v.totalMb = (uint32_t)(in.total >> 20);
  v.freeMb = (uint32_t)(in.free >> 20);
  v.veh = in.vehicles;
  v.unm = in.unmatched;
  v.ses = in.sessions;

  // danh sách xe + (nếu có) nhóm "chưa ra xe" ở cuối, chia trang 3 hàng
  const int total = (int)in.vehicles + (in.unmatched ? 1 : 0);
  v.vehSkip = req.vehSkip;
  VehicleRow rows[3];
  int want = 0;
  if ((int)req.vehSkip < (int)in.vehicles) {
    want = (int)in.vehicles - (int)req.vehSkip;
    if (want > 3) want = 3;
    int got = st.listVehicles(rows, want, (int)req.vehSkip);
    for (int i = 0; i < got; i++) {
      ui::StoreVehRow& o = v.vrow[v.nVeh++];
      copyId(o.id, sizeof o.id, rows[i].id);
      asciiOnly(rows[i].name[0] ? rows[i].name : rows[i].ecmLabel, o.name, sizeof o.name);
      o.sessions = rows[i].sessions;
    }
  }
  if (v.nVeh < 3 && in.unmatched && (int)req.vehSkip + v.nVeh == (int)in.vehicles) {
    ui::StoreVehRow& o = v.vrow[v.nVeh++];
    snprintf(o.id, sizeof o.id, "-");
    o.name[0] = 0;
    o.sessions = in.unmatched;
  }
  v.vehMore = (int)req.vehSkip + 3 < total;

  // phiên của xe đang mở
  copyId(v.vid, sizeof v.vid, req.openVid);
  v.sesSkip = req.sesSkip;
  if (req.openVid[0]) {
    const char* vid = req.openVid[0] == '-' ? "" : req.openVid;
    SessionRow sr[5];
    int n = st.listSessions(vid, sr, 5, (int)req.sesSkip);
    if (n < 0) n = 0;
    v.sesMore = n > 4;
    if (n > 4) n = 4;
    for (int i = 0; i < n; i++) {
      ui::StoreSesRow& o = v.srow[v.nSes++];
      o.seq = sr[i].seq;
      o.result = resultCode(sr[i].result);
      o.pinned = sr[i].pinned;
      o.reduced = sr[i].reduced;
      o.simulated = sr[i].simulated;
      o.durS = sr[i].durationS;
    }
  }
}

bool applyStoreReq(Store& st, Recorder* rec, const ui::StoreReq& r, void (*simHook)(bool on)) {
  const bool recording = rec && rec->recording();
  const char* vid = r.vid[0] == '-' ? "" : r.vid;
  switch (r.kind) {
    case ui::SQ_PIN: return r.vid[0] && r.vid[0] != '-' && st.setPinned(vid, r.seq, r.arg != 0);
    case ui::SQ_DEL: return !recording && r.seq && st.deleteSession(vid, r.seq);
    case ui::SQ_DELVEH: return !recording && r.vid[0] && r.vid[0] != '-' && st.deleteVehicle(r.vid);
    case ui::SQ_FORMAT: return !recording && st.format();
    case ui::SQ_SIM:
      if (!rec) return false;
      rec->setRecordSim(r.arg != 0);
      if (simHook) simHook(r.arg != 0);
      return true;
    default: return false;
  }
}

}  // namespace store
}  // namespace moto
