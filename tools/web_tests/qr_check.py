#!/usr/bin/env python3
"""Đối chiếu web/js/core/qr.js với bộ giải mã độc lập (zxing-cpp). Công cụ tùy chọn: pip install zxing-cpp numpy

    node tools/web_tests/qr_dump.mjs | python3 tools/web_tests/qr_check.py
"""
import json
import sys

import numpy as np
import zxingcpp

bad = 0
cases = json.load(sys.stdin)
for c in cases:
    n = c["size"]
    grid = np.full((n + 8, n + 8), 255, np.uint8)
    for y, row in enumerate(c["rows"]):
        for x, ch in enumerate(row):
            if ch == "1":
                grid[y + 4, x + 4] = 0
    img = np.kron(grid, np.ones((6, 6), np.uint8))
    got = zxingcpp.read_barcode(img)
    if got is None or got.text != c["text"]:
        bad += 1
        print("TRƯỢT v%d %r -> %r" % (c["version"], c["text"][:40], got.text if got else None))
print("qr_check: %d mã, %d lỗi, phiên bản %s" % (len(cases), bad, sorted({c["version"] for c in cases})))
sys.exit(1 if bad else 0)
