#!/usr/bin/env bash
# Kiểm tra nhanh app trước khi commit: phân tích + test. Dùng: bash tools/setup/app_check.sh
set -e
source "$(dirname "$0")/app_env.sh"
cd "$(dirname "$0")/../../app"
flutter pub get >/dev/null
flutter analyze 2>&1 | grep -v deprecated_member_use | tail -5 || true
flutter test 2>&1 | tail -3
