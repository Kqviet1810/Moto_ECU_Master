#!/usr/bin/env python3
"""Gửi lệnh cho hwtest qua serial và in trả lời (mỗi lệnh kết thúc bằng [XONG]).

    python serial_cmd.py all
    python serial_cmd.py info i2c "chg off"
    python serial_cmd.py --watch 30        # chỉ đọc log 30 s (ví dụ firmware headless)

Reset board bằng RTS trước khi bắt đầu để phiên serial luôn sạch. Cần pyserial.
Lệnh cần thao tác tay hoặc xác nhận (kline, pinscan, poweroff) hỏi "y": gửi bằng  --yes.
"""
import argparse
import sys
import time

import serial


def read_until(s, mark, limit):
    buf, t0 = b"", time.time()
    while time.time() - t0 < limit:
        buf += s.read(4096)
        if mark and mark in buf:
            break
    return buf.decode("utf-8", "replace")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("commands", nargs="*")
    ap.add_argument("--port", default="/dev/ttyACM0")
    ap.add_argument("--watch", type=float, default=0, help="chỉ đọc log trong N giây")
    ap.add_argument("--yes", action="store_true", help="tự trả lời y cho lệnh cần xác nhận")
    ap.add_argument("--timeout", type=float, default=60, help="chờ tối đa mỗi lệnh (s)")
    a = ap.parse_args()

    s = serial.Serial()
    s.port, s.baudrate, s.timeout = a.port, 115200, 0.2
    s.dtr, s.rts = False, False
    s.open()
    s.rts = True
    time.sleep(0.1)
    s.rts = False  # reset board
    print(read_until(s, None, a.watch if a.watch else 4.0), end="")
    for c in a.commands:
        s.write((c + "\n").encode())
        if a.yes:
            time.sleep(1.0)
            s.write(b"y\n")
        print(read_until(s, b"[XONG]", a.timeout), end="")


if __name__ == "__main__":
    sys.exit(main())
