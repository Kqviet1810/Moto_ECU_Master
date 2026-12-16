#!/usr/bin/env python3
"""Đóng gói thư mục web/ thành firmware/MotoECU/src/web/web_assets.h (nén gzip) để thiết bị tự phát trang.

Chạy tay:  python tools/web_pack/pack.py
PlatformIO tự chạy trước mỗi lần build (extra_scripts trong platformio.ini). Chỉ dùng thư viện chuẩn.
"""
import gzip
import hashlib
import os
import sys

try:                                    # chạy trong PlatformIO (SCons không có __file__)
    Import("env")                       # noqa: F821
    ROOT = env.subst("$PROJECT_DIR")    # noqa: F821
except NameError:
    ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))

WEB = os.path.join(ROOT, "web")
OUT = os.path.join(ROOT, "firmware", "MotoECU", "src", "web", "web_assets.h")

MIME = {
    ".html": "text/html; charset=utf-8",
    ".js": "text/javascript; charset=utf-8",
    ".css": "text/css; charset=utf-8",
    ".json": "application/json; charset=utf-8",
    ".svg": "image/svg+xml",
    ".webmanifest": "application/manifest+json",
}
# Không đưa vào chip: ảnh PNG (chỉ để cài app từ bản trên mạng), thư viện quét QR (camera cần HTTPS nên trên thiết bị
# không dùng được), service worker (trang http không đăng ký được).
SKIP_DIRS = {"vendor"}
SKIP_FILES = {"sw.js", "package.json"}


def collect():
    items = []
    for base, dirs, files in os.walk(WEB):
        dirs[:] = sorted(d for d in dirs if d not in SKIP_DIRS)
        for name in sorted(files):
            ext = os.path.splitext(name)[1].lower()
            if ext not in MIME or name in SKIP_FILES:
                continue
            path = os.path.join(base, name)
            url = "/" + os.path.relpath(path, WEB).replace(os.sep, "/")
            with open(path, "rb") as f:
                data = f.read().replace(b"\r\n", b"\n")   # hai máy (CRLF/LF) cho ra cùng một gói
            if url == "/index.html":
                mark = b'<meta charset="utf-8">'
                if mark not in data:
                    sys.exit("pack.py: index.html thiếu thẻ meta charset")
                data = data.replace(mark, mark + b'\n<meta name="moto-device" content="1">', 1)
            items.append((url, MIME[ext], data))
    return sorted(items)


def build():
    items = collect()
    if not items:
        sys.exit("pack.py: không thấy tệp web nào trong " + WEB)
    digest = hashlib.sha256()
    packed = []
    for url, mime, data in items:
        digest.update(url.encode() + b"\0" + data + b"\0")
        z = gzip.compress(data, 9, mtime=0)
        z = z[:9] + b"\xff" + z[10:]                       # byte "hệ điều hành": cố định để gói giống nhau
        use = len(z) < len(data)
        packed.append((url, mime, z if use else data, use, len(data)))
    out = ["// Tệp SINH TỰ ĐỘNG bởi tools/web_pack/pack.py từ web/ - không sửa tay, không đưa vào git.",
           "#pragma once", "#include <stdint.h>", "",
           "struct WebAsset { const char* path; const char* mime; const uint8_t* data; uint32_t len; bool gzip; };", ""]
    for i, (url, _, blob, _, _) in enumerate(packed):
        out.append("static const uint8_t kWeb%d[] = {  // %s" % (i, url))
        for k in range(0, len(blob), 24):
            out.append("  " + "".join("%d," % b for b in blob[k:k + 24]))
        out.append("};")
    out.append("")
    out.append("static const WebAsset kWebAssets[] = {")
    for i, (url, mime, blob, use, _) in enumerate(packed):
        out.append('  {"%s", "%s", kWeb%d, %d, %s},' % (url, mime, i, len(blob), "true" if use else "false"))
    out.append("};")
    out.append('static const char kWebTag[] = "\\"%s\\"";' % digest.hexdigest()[:12])
    text = "\n".join(out) + "\n"
    old = None
    if os.path.exists(OUT):
        with open(OUT, "r", encoding="utf-8") as f:
            old = f.read()
    if old != text:
        os.makedirs(os.path.dirname(OUT), exist_ok=True)
        with open(OUT, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    print("pack.py: %d tệp web, %d byte -> %d byte trong flash" %
          (len(packed), sum(p[4] for p in packed), sum(len(p[2]) for p in packed)))


build()
