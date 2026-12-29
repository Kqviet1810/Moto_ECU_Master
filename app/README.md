# Ứng dụng OCDDOS (Flutter)

Khung app Android/iPhone: quét thiết bị BLE (dịch vụ NUS), kết nối, hiện nhật ký thô. **Chưa có** giải mã ECU, dẫn đường, dịch vụ nền. Kế hoạch: `docs/21_ke_hoach_dan_duong.md` mục 11.

An toàn: app chỉ nhận dữ liệu từ thiết bị; không có đường ghi/xóa ECU. Không đặt khóa API/mật khẩu vào repo.

## Dựng (WSL Ubuntu-24.04, Windows không cài gì)
```
export JAVA_HOME=$HOME/dev/jdk17 ANDROID_HOME=$HOME/dev/android-sdk
export PATH=$HOME/dev/flutter/bin:$JAVA_HOME/bin:$ANDROID_HOME/platform-tools:$PATH
cd app && flutter pub get && flutter analyze && flutter test
flutter build apk --debug      # build/app/outputs/flutter-apk/app-debug.apk
```
Nên chép repo sang ổ WSL (hoặc đặt `GRADLE_USER_HOME`) nếu build chậm trên `/mnt/d`.
