#!/usr/bin/env python3
"""make_arduino_package.py - dựng gói cho khách nạp bằng Arduino IDE: một sketch `MotoECU` mở là nạp được.

  py -X utf8 tools/release/make_arduino_package.py [--out dist]

Ra dist/MotoECU_arduino_<số bản>.zip chứa thư mục MotoECU/:
  MotoECU.ino, src/ (toàn bộ mã, gồm trang web đã đóng gói), partitions.csv (hai khe app, Arduino IDE tự dùng),
  build_opt.h (cờ biên dịch của bản bán ra: DevLink tắt), HUONG_DAN_NAP.txt.
Cần có src/web/web_assets.h (sinh khi `pio run` hoặc `python tools/web_pack/pack.py`); thiếu thì dừng.
Kiểm thử gói: tools/release/verify_arduino_package.py (biên dịch đúng gói này bằng PlatformIO với cờ giống Arduino IDE).
"""
import argparse, os, re, shutil, sys, zipfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
SK = os.path.join(ROOT, 'firmware', 'MotoECU')

BUILD_OPT = """\
-DFEATURE_DEVLINK=0
-DCONFIG_BT_NIMBLE_MAX_CONNECTIONS=1
-DCONFIG_BT_NIMBLE_ROLE_CENTRAL_DISABLED
-DCONFIG_BT_NIMBLE_ROLE_OBSERVER_DISABLED
-DCONFIG_BT_NIMBLE_MEM_ALLOC_MODE_EXTERNAL=1
-fno-exceptions
-fno-unwind-tables
-fno-asynchronous-unwind-tables
"""

GUIDE = """\
NẠP FIRMWARE MotoECU BẰNG ARDUINO IDE   (bản {ver})
===========================================================

Chỉ làm MỘT LẦN cho mỗi máy. Sau đó cập nhật ngay trên màn hình máy: Cài đặt -> Cập nhật.

1. CÀI PHẦN MỀM (một lần cho máy tính)
   a. Cài Arduino IDE 2.x  (arduino.cc/en/software).
   b. File -> Preferences -> "Additional boards manager URLs", thêm:
        https://espressif.github.io/arduino-esp32/package_esp32_index.json
   c. Tools -> Board -> Boards Manager -> tìm "esp32" của Espressif Systems -> chọn ĐÚNG phiên bản 2.0.17 -> Install.
      (KHÔNG dùng 3.x: mã được viết cho 2.0.17.)
   d. Sketch -> Include Library -> Manage Libraries, cài đúng:
        LovyanGFX         phiên bản 1.2.21   (tác giả lovyan03)
        NimBLE-Arduino    phiên bản 1.4.3    (tác giả h2zero)

2. MỞ SKETCH
   Giải nén gói, mở tệp MotoECU/MotoECU.ino. Giữ nguyên các tệp bên cạnh (src, partitions.csv, build_opt.h).
   Thư mục chứa phải tên là MotoECU.

3. CHỌN CẤU HÌNH (menu Tools) - sai một mục là biên dịch báo lỗi hoặc máy chạy sai
   Board ............................. ESP32S3 Dev Module
   USB CDC On Boot ................... Enabled
   Flash Size ........................ 4MB (32Mb)
   Flash Mode ........................ QIO 80MHz
   PSRAM ............................. QSPI PSRAM
   USB Mode .......................... Hardware CDC and JTAG
   Partition Scheme .................. bất kỳ (tệp partitions.csv trong sketch được dùng thay thế)
   Erase All Flash Before Sketch Upload  Enabled   (CHỈ lần nạp đầu tiên; các lần sau để Disabled)
   Port .............................. cổng COM của máy khi cắm cáp USB-C

4. NẠP
   Cắm cáp USB-C, bấm nút Upload (mũi tên). Chờ "Hard resetting via RTS pin...". Máy tự khởi động.
   Nếu không thấy cổng: giữ nút BOOT, cắm cáp (hoặc bấm RESET), thả BOOT, chọn lại cổng, nạp lại.
   Biên dịch lần đầu mất vài phút.

5. SAU KHI NẠP
   Lần sau cập nhật phần mềm ngay trên máy (Cài đặt -> Cập nhật), không cần cáp.
   Lần nạp đầu có "Erase All Flash" nên máy mất cài đặt cũ (WiFi, độ sáng...) và có thể hỏi lại hiệu chuẩn cảm ứng.

GẶP LỖI
   "PSRAM ... QSPI" hoặc "USB CDC On Boot"  -> sai mục ở Tools, chỉnh đúng mục 3.
   "Sketch too big"                         -> sai Flash Size hoặc phiên bản esp32 không phải 2.0.17.
   Không tìm thấy LovyanGFX/NimBLE          -> cài thư viện ở mục 1d đúng phiên bản.
"""


def version():
    m = re.search(r'kFwVersion\s*=\s*"fw-([^"]+)"', open(os.path.join(SK, 'MotoECU.ino'), encoding='utf8').read())
    if not m:
        sys.exit('Không thấy kFwVersion')
    return m.group(1)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--out', default=os.path.join(ROOT, 'dist'))
    a = ap.parse_args()
    if not os.path.exists(os.path.join(SK, 'src', 'web', 'web_assets.h')):
        sys.exit('Thiếu src/web/web_assets.h: chạy `python tools/web_pack/pack.py` (hoặc `pio run`) trước.')
    ver = version()
    pkg = os.path.join(a.out, 'arduino', 'MotoECU')
    if os.path.exists(pkg):
        shutil.rmtree(pkg)
    os.makedirs(pkg)
    shutil.copy(os.path.join(SK, 'MotoECU.ino'), pkg)
    shutil.copy(os.path.join(SK, 'partitions.csv'), pkg)
    shutil.copytree(os.path.join(SK, 'src'), os.path.join(pkg, 'src'), ignore=shutil.ignore_patterns('__pycache__', '*.pyc'))
    open(os.path.join(pkg, 'build_opt.h'), 'w', newline='\n').write(BUILD_OPT)
    open(os.path.join(pkg, 'HUONG_DAN_NAP.txt'), 'w', encoding='utf-8-sig', newline='\r\n').write(GUIDE.format(ver=ver))
    zp = os.path.join(a.out, 'MotoECU_arduino_%s.zip' % ver)
    with zipfile.ZipFile(zp, 'w', zipfile.ZIP_DEFLATED) as z:
        for d, _, fs in os.walk(pkg):
            for f in sorted(fs):
                full = os.path.join(d, f)
                z.write(full, os.path.join('MotoECU', os.path.relpath(full, pkg)))
    print('Sketch: %s' % pkg)
    print('Gói:    %s (%d KB)' % (zp, os.path.getsize(zp) // 1024))


if __name__ == '__main__':
    main()
