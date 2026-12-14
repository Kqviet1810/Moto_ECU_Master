#!/bin/bash
# Kiểm tra "bộ test có thật sự bắt lỗi không": cài lỗi cố ý vào BẢN SAO firmware, build, chạy bộ giả lập; mong muốn: trượt.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$HERE/../../firmware/MotoECU/src"
W=$(mktemp -d)
mut() {  # name file sed-expr
  rm -rf "$W/src"; cp -r "$SRC" "$W/src"
  sed -i "$3" "$W/src/$2"
  if diff -q "$SRC/$2" "$W/src/$2" >/dev/null; then echo "MUTANT $1: sed không đổi gì (bỏ qua)"; return; fi
  if ! g++ -std=c++11 -O1 -I"$W/src" "$HERE/dut_runner.cpp" $(find "$W/src" -name '*.cpp') -o "$W/dut" 2>"$W/err"; then
    echo "MUTANT $1: không build được"; head -3 "$W/err"; return; fi
  g++ -std=c++11 -O1 -I"$W/src" "$HERE/unit_tests.cpp" $(find "$W/src" -name '*.cpp') -o "$W/ut" 2>/dev/null
  U=0; [ -x "$W/ut" ] && ! "$W/ut" >"$W/uout" 2>&1 && U=$(grep -c FAIL "$W/uout")
  if python3 "$HERE/../ecu_sim/run_tests.py" --dut "$W/dut" --fuzz 20 >"$W/out" 2>&1 && [ "$U" = 0 ]; then
    echo "MUTANT $1: *** SỐNG SÓT (test không bắt được) ***"
  else
    echo "MUTANT $1: bị bắt (giả lập trượt $(grep -c FAIL "$W/out"), unit trượt $U)"
  fi
  rm -f "$W/ut" "$W/uout"
}
mut "cho phép xóa DTC 0x60"        core/safety_policy.cpp 's/ok = allowWrite_ \&\&/ok = true \&\&/'
mut "ECT AB2023 sai offset d8"     profiles/profile_db.cpp '27s/ 9, 1,/ 8, 1,/'
mut "VBAT hệ số 0.1→0.2"          profiles/profile_db.cpp '0,/{SGN_VBAT, 10, 1, 0.1f/s//{SGN_VBAT, 10, 1, 0.2f/'
mut "checksum codec lệch 1"        protocol/honda/honda_codec.cpp '9s/return (uint8_t)(/return (uint8_t)(1 + /'
# (tương đương: giữa hai xung luôn có nghỉ ≥1000 ms nên bỏ idle không đổi hành vi quan sát được)
mut "bỏ chờ idle trước xung [mutant tương đương]"        protocol/honda/honda_session.cpp 's/t_.idleHigh(idleMs)/t_.idleHigh(0)/'
mut "khoảng nghỉ giữa xung = 0"    config/build_flags.h 's/PROBE_MIN_GAP_MS *[0-9]*/PROBE_MIN_GAP_MS 0/'
# (tương đương: ma trận 2 lượt × 3 biến thể × 3 timing = 18 < 24 nên trần 24 không bao giờ chạm trong cấu hình mặc định)
mut "trần thử đánh thức 24→200 [mutant tương đương]"   config/build_flags.h 's/PROBE_MAX_WAKE_ATTEMPTS *[0-9]*/PROBE_MAX_WAKE_ATTEMPTS 200/'
mut "scorer dễ dãi: minBest=-99 margin=-99" decode/layout_scorer.h 's/minBestScore(40), minMargin(15)/minBestScore(-99), minMargin(-99)/'
rm -rf "$W"
