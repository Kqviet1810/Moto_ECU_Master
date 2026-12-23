#!/usr/bin/env python3
"""verify_arduino_package.py - biên dịch gói dist/arduino/MotoECU đúng như Arduino IDE sẽ làm (cờ từ build_opt.h, bảng phân
vùng từ partitions.csv của sketch, cấu hình Tools tương đương) bằng PlatformIO, rồi so cỡ ảnh với khe app.

  py -X utf8 tools/release/verify_arduino_package.py

Chỉ gần đúng Arduino IDE (cùng core 2.0.17, cùng thư viện, cùng cờ); vẫn phải thử một lần bằng IDE thật.
"""
import os, re, subprocess, sys, tempfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
PKG = os.path.join(ROOT, 'dist', 'arduino', 'MotoECU')
PIO = os.path.join(os.path.expanduser('~'), '.platformio', 'penv', 'Scripts', 'pio.exe')
if not os.path.exists(PIO):
    PIO = 'pio'
LIBS = os.path.join(ROOT, '.pio', 'libdeps', 'esp32s3')
SLOT = 0x1F0000


def fwd(p):
    return p.replace(os.sep, '/')


def main():
    if not os.path.isdir(PKG):
        sys.exit('Chưa có gói: chạy make_arduino_package.py trước.')
    work = tempfile.mkdtemp(prefix='moto_pkgcheck_')
    ini = os.path.join(work, 'platformio.ini')
    opt = ' '.join(open(os.path.join(PKG, 'build_opt.h')).read().split())   # Arduino IDE đọc tệp này (@build_opt.h); PlatformIO thì khai triển tay
    open(ini, 'w', encoding='utf8').write('''[platformio]
src_dir = %s
build_dir = %s/build
[env:pkg]
platform = espressif32@6.12.0
board = esp32-s3-devkitc-1
framework = arduino
board_upload.flash_size = 4MB
board_upload.maximum_size = 4194304
board_build.arduino.memory_type = qio_qspi
board_build.flash_mode = qio
board_build.partitions = %s/partitions.csv
; Tools: PSRAM = QSPI PSRAM, USB CDC On Boot = Enabled (menu Arduino IDE) + build_opt.h (cờ trong sketch)
build_flags = -DBOARD_HAS_PSRAM -DARDUINO_USB_CDC_ON_BOOT=1 %s
lib_extra_dirs = %s
lib_deps = LovyanGFX, NimBLE-Arduino
lib_ldf_mode = chain+
''' % (fwd(PKG), fwd(work), fwd(PKG), opt, fwd(LIBS)))
    env = dict(os.environ, PYTHONUTF8='1')
    r = subprocess.run([PIO, 'run', '-c', ini], env=env, capture_output=True, text=True, encoding='utf8', errors='replace')
    out = r.stdout + r.stderr
    if r.returncode != 0:
        print(out[-3000:])
        sys.exit('BIÊN DỊCH GÓI LỖI')
    m = re.search(r'Flash:.*used (\d+) bytes from (\d+) bytes', out)
    used = int(m.group(1)) if m else 0
    print('Biên dịch gói: ĐẠT. Ảnh %d byte / khe %d byte (%.1f%%)' % (used, SLOT, 100.0 * used / SLOT))
    if used > SLOT:
        sys.exit('Ảnh lớn hơn khe app: Arduino IDE sẽ báo "Sketch too big"')


if __name__ == '__main__':
    main()
