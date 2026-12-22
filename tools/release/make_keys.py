#!/usr/bin/env python3
"""make_keys.py - tạo cặp khóa ký firmware (ECDSA P-256) MỘT LẦN.

  py -X utf8 tools/release/make_keys.py

* Khóa RIÊNG lưu ở ~/.ocddos-keys/release_p256.pem (NGOÀI repo, repo công khai). Mất khóa này thì không ký được bản cập nhật
  mới cho các máy đã bán (máy chỉ tin khóa công khai đã nạp sẵn) → SAO LƯU ở nơi an toàn (USB, trình quản lý mật khẩu).
* Khóa CÔNG KHAI ghi vào firmware/MotoECU/src/update/update_pubkey.h (được phép công khai).
Từ chối chạy nếu khóa đã có (không bao giờ ghi đè).
"""
import os, sys
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives import serialization

KEY_DIR = os.path.join(os.path.expanduser('~'), '.ocddos-keys')
KEY_PATH = os.path.join(KEY_DIR, 'release_p256.pem')
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
HDR = os.path.join(ROOT, 'firmware', 'MotoECU', 'src', 'update', 'update_pubkey.h')


def write_header(pub65):
    rows = []
    for i in range(0, 65, 13):
        rows.append('  ' + ', '.join('0x%02X' % b for b in pub65[i:i + 13]) + ',')
    open(HDR, 'w', encoding='utf8', newline='\n').write(
        '// update_pubkey.h - khóa CÔNG KHAI kiểm chữ ký bản cập nhật (ECDSA P-256, điểm không nén 65 byte).\n'
        '// Sinh bởi tools/release/make_keys.py. Khóa riêng KHÔNG nằm trong repo.\n'
        '#pragma once\n#include <stdint.h>\nnamespace moto {\n'
        'static const uint8_t kUpdatePubKey[65] = {\n' + '\n'.join(rows) + '\n};\n}  // namespace moto\n')


def main():
    if os.path.exists(KEY_PATH):
        sys.exit('Khóa đã có ở %s: không ghi đè.' % KEY_PATH)
    os.makedirs(KEY_DIR, exist_ok=True)
    key = ec.generate_private_key(ec.SECP256R1())
    pem = key.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8, serialization.NoEncryption())
    with open(KEY_PATH, 'wb') as f:
        f.write(pem)
    pub = key.public_key().public_bytes(serialization.Encoding.X962, serialization.PublicFormat.UncompressedPoint)
    write_header(pub)
    print('Đã tạo khóa riêng: %s  (SAO LƯU file này, không đưa lên repo)' % KEY_PATH)
    print('Đã ghi khóa công khai: %s' % HDR)


if __name__ == '__main__':
    main()
