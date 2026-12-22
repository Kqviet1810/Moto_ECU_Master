#!/usr/bin/env python3
"""sign_fw.py - đóng gói và ký firmware thành bản cập nhật cho máy khách.

  pio run -e esp32s3                       (hoặc -e release)
  py -X utf8 tools/release/sign_fw.py [--bin .pio/build/esp32s3/firmware.bin] [--out dist]

Sinh trong dist/:  oc-<ver>.ocfw  (gói đã ký)  và  latest.json  (máy khách hỏi tệp này).
Cả hai tải lên GitHub Release mới (tệp mới nhất của repo): máy đọc
  https://github.com/Kqviet1810/Moto_ECU_Master/releases/latest/download/latest.json
Số bản lấy từ kFwVersion trong MotoECU.ino (máy tự biết mình bản nào qua chuỗi đó), nên khỏi nhập tay và không lệch.
Khóa ký: ~/.ocddos-keys/release_p256.pem (tạo bằng make_keys.py).

Định dạng gói (đầu 128 byte, little-endian; ảnh app ESP32 nối ngay sau):
   0 "OCFW"  4 u8 fmt=1  5 u8 chip(9=ESP32-S3)  6 u16 0  8 u32 cỡ ảnh  12 u32 số bản (major<<16|minor<<8|patch)
  16 sha256 của ảnh (32)  48 tên sản phẩm (16, đệm 0)  64 chữ ký ECDSA P-256 raw r||s (64) của sha256(byte 0..63)
"""
import argparse, hashlib, json, os, re, struct, sys
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.asymmetric.utils import decode_dss_signature

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
KEY_PATH = os.path.join(os.path.expanduser('~'), '.ocddos-keys', 'release_p256.pem')
INO = os.path.join(ROOT, 'firmware', 'MotoECU', 'MotoECU.ino')
PRODUCT = b'MOTOECU'
CHIP_ESP32S3 = 9
SLOT = 0x1F0000


def fw_version():
    m = re.search(r'kFwVersion\s*=\s*"([^"]+)"', open(INO, encoding='utf8').read())
    if not m:
        sys.exit('Không thấy kFwVersion trong MotoECU.ino')
    s = m.group(1)
    n = re.search(r'(\d+)\.(\d+)\.(\d+)', s)
    if not n:
        sys.exit('kFwVersion "%s" không có dạng x.y.z' % s)
    return s, tuple(int(x) for x in n.groups())


def build_header(img, ver):
    code = (ver[0] << 16) | (ver[1] << 8) | ver[2]
    h = bytearray(128)
    h[0:4] = b'OCFW'
    h[4] = 1
    h[5] = CHIP_ESP32S3
    struct.pack_into('<II', h, 8, len(img), code)
    h[16:48] = hashlib.sha256(img).digest()
    h[48:48 + len(PRODUCT)] = PRODUCT
    key = serialization.load_pem_private_key(open(KEY_PATH, 'rb').read(), None)
    der = key.sign(bytes(h[0:64]), ec.ECDSA(hashes.SHA256()))
    r, s = decode_dss_signature(der)
    h[64:128] = r.to_bytes(32, 'big') + s.to_bytes(32, 'big')
    return bytes(h), key.public_key()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--bin', default=os.path.join(ROOT, '.pio', 'build', 'esp32s3', 'firmware.bin'))
    ap.add_argument('--out', default=os.path.join(ROOT, 'dist'))
    ap.add_argument('--notes', default='')
    a = ap.parse_args()
    if not os.path.exists(KEY_PATH):
        sys.exit('Chưa có khóa ký: chạy tools/release/make_keys.py trước.')
    s, ver = fw_version()
    img = open(a.bin, 'rb').read()
    if img[0] != 0xE9:
        sys.exit('%s không phải ảnh ứng dụng ESP32 (byte đầu phải là 0xE9)' % a.bin)
    if len(img) > SLOT:
        sys.exit('Ảnh %d byte lớn hơn khe %d byte' % (len(img), SLOT))
    if s.encode() not in img:
        sys.exit('Ảnh không chứa chuỗi phiên bản "%s": build lại trước khi ký (máy sẽ tưởng mình vẫn là bản cũ rồi cập nhật lặp).' % s)
    hdr, pub = build_header(img, ver)
    vs = '%d.%d.%d' % ver
    os.makedirs(a.out, exist_ok=True)
    name = 'oc-%s.ocfw' % vs
    open(os.path.join(a.out, name), 'wb').write(hdr + img)
    meta = {'version': vs, 'file': name, 'size': 128 + len(img), 'sha256': hashlib.sha256(hdr + img).hexdigest(), 'notes': a.notes}
    open(os.path.join(a.out, 'latest.json'), 'w', encoding='utf8', newline='\n').write(json.dumps(meta, ensure_ascii=False, indent=1) + '\n')
    print('Đã ký %s (%d byte, bản %s) → %s' % (name, 128 + len(img), vs, a.out))
    print('Tải CẢ HAI tệp lên GitHub Release mới: %s và latest.json' % name)


if __name__ == '__main__':
    main()
