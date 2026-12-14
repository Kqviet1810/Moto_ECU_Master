#!/bin/bash
# Kiểm tra "bộ test có thật sự bắt lỗi không": cài lỗi cố ý vào BẢN SAO firmware, build, chạy bộ giả lập; mong muốn: trượt.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$HERE/../../firmware/MotoECU/src"
W=$(mktemp -d)
mut() {  # name file sed-expr
  # Cây thư mục bản sao giữ nguyên bố cục (firmware/MotoECU/src + tools/pc_tests) để #include "../../firmware/..." của file test
  # trỏ vào BẢN ĐÃ ĐỘT BIẾN (nếu không, lỗi đặt trong file .h sẽ không bao giờ được biên dịch vào bộ test).
  rm -rf "$W/firmware" "$W/tools"
  mkdir -p "$W/firmware/MotoECU" "$W/tools/pc_tests"
  cp -r "$SRC" "$W/firmware/MotoECU/src"
  cp "$HERE/dut_runner.cpp" "$HERE/unit_tests.cpp" "$W/tools/pc_tests/"
  M="$W/firmware/MotoECU/src"
  sed -i "$3" "$M/$2"
  if diff -q "$SRC/$2" "$M/$2" >/dev/null; then echo "MUTANT $1: sed không đổi gì (bỏ qua)"; return; fi
  if ! g++ -std=c++11 -O1 -I"$M" "$W/tools/pc_tests/dut_runner.cpp" $(find "$M" -name '*.cpp') -o "$W/dut" 2>"$W/err"; then
    echo "MUTANT $1: không build được"; head -3 "$W/err"; return; fi
  g++ -std=c++11 -O1 -I"$M" "$W/tools/pc_tests/unit_tests.cpp" $(find "$M" -name '*.cpp') -o "$W/ut" 2>/dev/null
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
# ---- mutant cho phần mới (tiến độ/hủy, nhật ký, phân tích byte, dịch vụ ECU, ánh xạ giao diện) ----
mut "hủy bị bỏ qua"                           core/ecu_manager.h 's/return static_cast<EcuManager\*>(self)->cancel_;/return false;/'
mut "bố cục NONE vẫn hiện số"                 core/ecu_manager.cpp 's/ \&\& rep_.score.verdict != VERDICT_NONE);/);/'
mut "nhật ký bỏ rơi khung TX"                 transport/frame_log.h 's/if (log_ \&\& n) log_->add(FrameLog::K_TX/if (log_ \&\& n \&\& 0) log_->add(FrameLog::K_TX/'
mut "phân tích byte đảo dấu tương quan"       discovery/byte_analyzer.cpp '63s/s.corr >= thr/s.corr <= -thr/'
mut "dịch vụ: Hủy không bỏ lệnh Kết nối chờ"  services/ecu_service.cpp '/^void EcuService::postCancel/,/^}/s/pending_ = (uint8_t)(pending_ \& ~C_CONNECT);/;/'
mut "giao diện: đảo echo có/không"            core/ui_adapter.h 's/s.echoSeen ? 1 : 2/s.echoSeen ? 2 : 1/'
mut "giao diện: chuỗi ASCII không dừng ở '('" core/ui_adapter.h "s/ || c == '(') break;/) break;/"
mut "snapshot: đếm tín hiệu đã xác nhận sai"  core/ecu_manager.cpp 's/if (reg_.s\[i\].conf == CONF_CONFIRMED) s.sigConfirmed++;/if (reg_.s[i].conf != CONF_CONFIRMED) s.sigConfirmed++;/'
mut "dịch vụ: bỏ xuất bản sau mỗi vòng"       services/ecu_service.cpp 's/^  publish();$/  if (live) publish();/'
rm -rf "$W"
