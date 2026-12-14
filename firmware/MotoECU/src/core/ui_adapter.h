// ui_adapter.h - cầu nối SignalRegistry → ui::Data (ranh giới giữa lõi giao thức và giao diện).
// Giao diện chỉ biết ui::Data; thêm tín hiệu mới = thêm một dòng ánh xạ ở đây.
#pragma once
#include "signal_registry.h"
#include "../ui/ecu_data.h"

namespace moto {

inline void fillUiData(const SignalRegistry& r, ui::Data& d) {
  d.clear();
  d.connected = r.connected;
  struct Map { ui::Metric m; SignalId s; SignalId alt; };
  static const Map map[] = {
      {ui::M_RPM, SGN_RPM, SGN_RPM},   {ui::M_ECT, SGN_ECT, SGN_EOT}, {ui::M_IAT, SGN_IAT, SGN_IAT},
      {ui::M_TPS, SGN_TPS, SGN_TPS},   {ui::M_MAP, SGN_MAP, SGN_MAP}, {ui::M_O2, SGN_O2, SGN_O2},
      {ui::M_BATT, SGN_VBAT, SGN_VBAT}, {ui::M_SPEED, SGN_SPEED, SGN_SPEED},
      {ui::M_INJ, SGN_INJ, SGN_INJ},   {ui::M_IGN, SGN_IGN, SGN_IGN},
  };
  for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
    const SignalValue* sv = &r.s[map[i].s];
    if (!sv->valid) sv = &r.s[map[i].alt];
    if (!r.connected || !sv->valid) continue;
    d.v[map[i].m] = sv->v;
    d.valid[map[i].m] = true;
    d.candidate[map[i].m] = (sv->conf != CONF_CONFIRMED);
  }
  if (r.s[SGN_TPS_V].valid) d.tpsRaw = r.s[SGN_TPS_V].v;
  if (r.connected) { d.v[ui::M_DTC] = r.dtcCount; d.valid[ui::M_DTC] = true; }
}

}  // namespace moto
