#!/usr/bin/env python3
"""Phát lại nhật ký thô (mang về từ xe thật, hoặc xuất từ máy đọc) vào máy đọc trên PC.

Định dạng log (xem firmware/MotoECU/src/transport/frame_log.h):
    <t_ms> TX <hex...> | <t_ms> RX <hex...> | <t_ms> PULSE <lo> <hi> | <t_ms> MARK | dòng bắt đầu '#' là chú thích

Cách làm: dựng một "ECU phát lại" – với mỗi khung hỏi đã thấy trong log, trả đúng các khung đáp đã ghi (xoay vòng).
Khung hỏi chưa từng thấy → im lặng. Echo, cờ đánh thức A/B, cửa sổ timing xung suy ra từ chính log.
Dùng:  python3 replay_log.py <log.txt> [--dut PATH] [--year N] [--poll N] [--sweep]
"""
import argparse, json, os, sys
import ecu_sim as E

HERE = os.path.dirname(os.path.abspath(__file__))
DUT = os.path.join(HERE, "..", "pc_tests", "build", "dut_runner")

def parse_log(text):
    ev = []
    for ln in text.splitlines():
        ln = ln.strip()
        if not ln or ln.startswith("#"):
            continue
        p = ln.split()
        try:
            t = int(p[0]); kind = p[1]
        except (ValueError, IndexError):
            continue
        if kind in ("TX", "RX"):
            ev.append((t, kind, bytes(int(x, 16) for x in p[2:])))
        elif kind == "PULSE":
            ev.append((t, kind, (int(p[2]), int(p[3]))))
        elif kind == "MARK":
            ev.append((t, kind, None))
    return ev

def split_frames(bs):
    """Tách chuỗi byte đáp thành các khung theo byte độ dài (hdr 0x02 hoặc 0x0E)."""
    out, i = [], 0
    while i + 2 <= len(bs):
        if bs[i] not in (0x02, 0x0E):
            i += 1; continue
        n = bs[i + 1]
        if n < 4 or i + n > len(bs):
            break
        fr = bs[i:i + n]
        if (sum(fr) & 0xFF) == 0:
            out.append(bytes(fr)); i += n
        else:
            i += 1
    return out

def build_personality(events):
    """Suy ra tính cách ECU từ log. Trả (Personality, thông tin)."""
    exchanges = []          # [(request, [response frames], echo_seen)]
    last_pulse = None
    pulse_before_init = None
    i = 0
    while i < len(events):
        t, kind, val = events[i]
        if kind == "PULSE":
            last_pulse = val
        if kind == "TX":
            req = val
            rx = b""
            j = i + 1
            while j < len(events) and events[j][1] == "RX":
                rx += events[j][2]; j += 1
            echo = rx.startswith(req)
            if echo:
                rx = rx[len(req):]
            resp = split_frames(rx)
            exchanges.append((req, resp, echo, last_pulse))
            i = j
            continue
        i += 1
    rm = {}
    echo_votes = []
    wake_a = wake_b = False
    pulse = None
    for req, resp, echo, lp in exchanges:
        echo_votes.append(echo)
        if req == bytes([0xFE, 4, 0x72, 0x8C]):
            if any(r == bytes([0x0E, 4, 0x72, 0x7C]) for r in resp):
                wake_a = True
            continue
        if req == bytes([0xFE, 4, 0xFF, 0xFF]):
            continue
        rm.setdefault(req, []).extend(resp[:1] if resp else [])
        if req == bytes([0x72, 5, 0x00, 0xF0, 0x99]) and resp:
            pulse = lp
    # wake B: có TX FE 04 FF FF theo sau là init thành công
    for k, (req, resp, echo, lp) in enumerate(exchanges):
        if req == bytes([0xFE, 4, 0xFF, 0xFF]):
            for req2, resp2, _, _ in exchanges[k + 1:k + 3]:
                if req2 == bytes([0x72, 5, 0x00, 0xF0, 0x99]) and resp2:
                    wake_b = True
    if not wake_a and not wake_b:
        wake_a = wake_b = True      # log không đủ thông tin: chấp nhận cả hai
    lo, hi = pulse if pulse else (70, 120)
    p = E.Personality(wake_a=wake_a, wake_b=wake_b, echo=(sum(echo_votes) * 2 >= len(echo_votes)) if echo_votes else True,
                      low_range=(max(5, lo - 4), lo + 4), high_range=(max(5, hi - 4), hi + 4), replay_map=rm)
    info = dict(exchanges=len(exchanges), distinct_requests=len(rm), wake_a=wake_a, wake_b=wake_b, pulse=pulse, echo=p.echo)
    return p, info

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("log")
    ap.add_argument("--dut", default=DUT)
    ap.add_argument("--year", default="0")
    ap.add_argument("--poll", default="20")
    ap.add_argument("--sweep", action="store_true")
    a = ap.parse_args()
    p, info = build_personality(parse_log(open(a.log, encoding="utf-8", errors="replace").read()))
    print("log:", json.dumps(info))
    w = E.Wire(p)
    args = ["--year", a.year, "--poll", a.poll] + (["--sweep"] if a.sweep else [])
    r = E.run_dut(w, a.dut, args)
    print("result=%s verdict=%s layout=%s ecm=%s profile=%s" % (r["result"], r["verdict"], r["layout"], r["ecm"], r["profile"]))
    print("ranking:", r["ranking"])
    print("signals:", {k: round(v["v"], 2) for k, v in r["signals"].items()})
    if w.violations:
        print("VI PHẠM:", w.violations); return 1
    return 0

if __name__ == "__main__":
    sys.exit(main())
