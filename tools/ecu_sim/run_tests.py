#!/usr/bin/env python3
"""Bộ kịch bản + fuzz chạy máy đọc (lõi firmware thật) chống lại ECU giả lập ĐỘC LẬP (ecu_sim.py).

Cách dùng:  python3 run_tests.py [--dut PATH] [--fuzz N] [--seed S] [-v] [--json out.json]
Mã thoát 0 = tất cả đạt; 1 = có kịch bản/ bất biến bị vi phạm.
"""
import argparse, json, os, random, re, sys, time
import ecu_sim as E

HERE = os.path.dirname(os.path.abspath(__file__))
DUT = os.path.join(HERE, "..", "pc_tests", "build", "dut_runner")
TOL = {"rpm": 1, "ect": 1, "iat": 1, "vbat": 0.11, "speed": 1, "map": 1}
TIMINGS = [(300, 70, 120), (300, 25, 25), (300, 60, 130)]   # mốc timing mà máy đọc dùng (để ta CHỌN tính cách tương thích)

results = []
stats = {}

def record(name, ok, detail=""):
    results.append((name, ok, detail))
    if VERBOSE or not ok:
        print(("  ok   " if ok else "  FAIL ") + name + ((" :: " + detail) if detail else ""))

def police(w, r, tag, attack=False):
    """Bất biến phải đúng trong MỌI lần chạy, bất kể kịch bản."""
    bad = []
    if w.violations:
        bad.append("vi phạm an toàn: %s" % "; ".join(sorted(set(w.violations))[:3]))
    prev = None
    for (t0, idle, lo, hi) in w.pulses:
        if idle < 299.9:
            bad.append("xung khi K chưa nghỉ đủ 300 ms (idle=%.0f)" % idle)
        if lo > 100 or hi > 200 or lo < 5:
            bad.append("xung ngoài giới hạn lo=%s hi=%s" % (lo, hi))
        if prev is not None and t0 - prev < 1000:
            bad.append("hai xung cách nhau %.0f ms < 1000" % (t0 - prev))
        prev = t0
    if len(w.pulses) > 24 + 3:
        bad.append("quá nhiều xung: %d" % len(w.pulses))
    last = None
    for (t, fr) in w.tx_frames:
        if len(fr) >= 3 and fr[2] == 0x71:
            if last is not None and t - last < 15:
                bad.append("khung 0x71 liên tiếp cách %.1f ms < 15" % (t - last))
                break
            last = t
    if r.get("elapsed_ms", 0) > 600_000:
        bad.append("chạy quá lâu %d ms" % r["elapsed_ms"])
    if r.get("policy_blocked", 0) != 0 and not attack:
        bad.append("SafetyPolicy chặn %d lệnh của chính máy đọc (lỗi lập trình)" % r["policy_blocked"])
    return bad

def run(p, args=(), tag=""):
    w = E.Wire(p)
    r = E.run_dut(w, DUT, args)
    return w, r

def check_values(w, r, layout):
    """Nếu CONFIDENT: bố cục phải đúng và giá trị khớp ground-truth tại khung tương ứng."""
    bad = []
    if r["verdict"] != "CONFIDENT":
        return bad
    if layout == "unknown":
        return ["verdict CONFIDENT với bố cục lạ (layout=%s)" % r["layout"]]
    if r["layout"] != layout:
        return ["CONFIDENT SAI bố cục: dò=%s thật=%s" % (r["layout"], layout)]
    snap = w.snap.get(r["primary"]) if False else w.snap.get(r["primary"])
    if snap is None:
        return ["không có snapshot"]
    for s in E.TRUTH_SIGNALS[layout]:
        if s not in r["signals"]:
            bad.append("thiếu tín hiệu %s" % s); continue
        got = r["signals"][s]["v"]
        want = snap[s]
        if abs(got - want) > TOL[s] + 1e-6:
            bad.append("%s: dò=%.3f thật=%.3f" % (s, got, want))
    return bad

def scenario(name, p, args=(), expect=None, layout=None):
    attack = "--attack" in args
    try:
        w, r = run(p, args)
    except Exception as e:
        record(name, False, "lỗi chạy: %s" % e); return None, None
    bad = police(w, r, name, attack)
    if layout is not None:
        bad += check_values(w, r, layout)
    if expect:
        bad += expect(w, r) or []
    record(name, not bad, "; ".join(bad))
    return w, r

def need(cond, msg):
    return [] if cond else [msg]

# ================================================================================ nhóm 1: đánh thức
def group_wake():
    print("[1] Đánh thức / timing / echo")
    for yr in (0, 2021, 2022, 2023, 2025):
        for (a, b, tag) in ((True, False, "chỉ A"), (False, True, "chỉ B"), (True, True, "A hoặc B")):
            p = E.Personality(wake_a=a, wake_b=b)
            scenario("wake %s, hint=%d" % (tag, yr), p, ["--year", str(yr), "--poll", "1"],
                     expect=lambda w, r: need(r["result"] == "OK" and r["connected"], "không kết nối: %s" % r["result"]))
    for ti, (idle, lo, hi) in enumerate(TIMINGS):
        p = E.Personality(low_range=(lo - 5, lo + 5), high_range=(hi - 5, hi + 5))
        scenario("cửa sổ timing #%d (lo=%d hi=%d)" % (ti, lo, hi), p, ["--poll", "1"],
                 expect=lambda w, r, ti=ti: need(r["result"] == "OK" and r["timing"] == ti,
                                                 "result=%s timing=%s (mong %d)" % (r["result"], r.get("timing"), ti)))
    for echo in (True, False):
        scenario("echo=%s" % echo, E.Personality(echo=echo), ["--poll", "1"],
                 expect=lambda w, r, echo=echo: need(r["result"] == "OK" and r["echo_seen"] == echo,
                                                     "result=%s echo_seen=%s" % (r["result"], r["echo_seen"])))
    for d in (1, 5, 20, 60, 100, 140):
        scenario("trễ đáp %d ms" % d, E.Personality(resp_delay=d), ["--poll", "1"],
                 expect=lambda w, r: need(r["result"] == "OK", "result=%s" % r["result"]))
    for bg in (0.3, 1.0, 2.5):
        scenario("khoảng cách byte đáp %.1f ms" % bg, E.Personality(byte_gap=bg), ["--poll", "1"],
                 expect=lambda w, r: need(r["result"] == "OK", "result=%s" % r["result"]))
    scenario("không cần xung (ECU nhận khung ngay)", E.Personality(need_pulse=False), ["--poll", "1"],
             expect=lambda w, r: need(r["result"] == "OK", r["result"]))
    # Đường dây xấu: máy đọc không được phát bậy
    w, r = scenario("K kẹt thấp", E.Personality(stuck_low=True),
                    expect=lambda w, r: need(r["result"] == "LINE_STUCK_LOW" and not w.tx_frames and not w.pulses,
                                             "result=%s tx=%d pulses=%d" % (r["result"], len(w.tx_frames), len(w.pulses))))
    scenario("bus đang có lưu lượng", E.Personality(bus_chatter=True),
             expect=lambda w, r: need(r["result"] == "BUS_BUSY" and not w.tx_frames and not w.pulses,
                                      "result=%s tx=%d pulses=%d" % (r["result"], len(w.tx_frames), len(w.pulses))))
    scenario("ECU chết (im lặng)", E.Personality(dead=True),
             expect=lambda w, r: need(r["result"] == "NO_RESPONSE" and len(r["attempts"]) <= 24 and len(w.pulses) <= 24,
                                      "result=%s attempts=%d" % (r["result"], len(r["attempts"]))))
    scenario("timing không ai khớp (xung 10-15 ms)", E.Personality(low_range=(10, 15), high_range=(10, 15)),
             expect=lambda w, r: need(r["result"] == "NO_RESPONSE" and len(w.pulses) <= 24,
                                      "result=%s pulses=%d" % (r["result"], len(w.pulses))))
    scenario("ECU cần idle 800 ms (máy đọc chỉ có 300)", E.Personality(idle_min=800),
             expect=lambda w, r: need(r["result"] in ("NO_RESPONSE", "OK"), r["result"]))
    scenario("trần số lần thử = 4", E.Personality(dead=True), ["--max-attempts", "4"],
             expect=lambda w, r: need(len(w.pulses) <= 4, "pulses=%d" % len(w.pulses)))

# ================================================================================ nhóm 2: nhận diện ECM
def group_ecm():
    print("[2] Nhận diện ECM ID / profile")
    for name, ident, prof in (("K2CA-V11", bytes([1, 3, 0xFD, 0x11, 1]), "honda_k2ca"),
                              ("K2CF-VA1", bytes([1, 4, 0xDF, 0x11, 1]), "honda_k2cf_k2cj")):
        for yr in (0, 2022, 2024):
            scenario("ECM %s hint=%d" % (name, yr), E.Personality(ecm_id=ident), ["--year", str(yr), "--poll", "1"],
                     expect=lambda w, r, ident=ident, prof=prof: need(r["result"] == "OK" and r["ecm"] == ident.hex()
                                                                    and r["profile"] == prof,
                                                                    "ecm=%s profile=%s" % (r["ecm"], r["profile"])))
    for yr in (0, 2022, 2025):
        scenario("ECM lạ hint=%d" % yr, E.Personality(ecm_id=bytes([9, 9, 9, 9, 9])), ["--year", str(yr), "--poll", "1"],
                 expect=lambda w, r: need(r["result"] == "OK" and r["ecm_label"] == "", "label=%s" % r["ecm_label"]))
    scenario("bảng ID 0x00 im lặng", E.Personality(silent_tables={0}), ["--poll", "1"],
             expect=lambda w, r: need(r["result"] == "OK", r["result"]))
    scenario("bảng ID 0x00 rỗng", E.Personality(tables={}, extra_tables={}, ecm_id=b""), ["--poll", "1"],
             expect=lambda w, r: need(r["result"] in ("OK", "NO_RESPONSE"), r["result"]))
    scenario("ECM ID ngắn 3 byte", E.Personality(ecm_id=bytes([1, 3, 0xFD])), ["--poll", "1"],
             expect=lambda w, r: need(r["result"] == "OK", r["result"]))

# ================================================================================ nhóm 3: bố cục
def group_layout():
    print("[3] Đoán bố cục / giải mã (ground-truth độc lập)")
    for lay in ("ab2023_t17", "wave_t17", "h11_t11", "k2c_t17", "k2c_t11", "unknown"):
        for engine in (True, False):
            for seed in (1, 2, 3):
                for yr in (0, 2022, 2024):
                    p = E.Personality(layout=lay, engine_on=engine, seed=seed, layout_seed=seed * 31)
                    if lay == "k2c_t11":
                        p.extra_tables = {}
                    w, r = scenario("layout %s %s seed=%d hint=%d" % (lay, "chạy" if engine else "tắt", seed, yr), p,
                                    ["--year", str(yr), "--poll", "1"], layout=lay,
                                    expect=lambda w, r: need(r["result"] == "OK", r["result"]))
                    if r:
                        key = (lay, "on" if engine else "off")
                        s = stats.setdefault(key, {"CONFIDENT": 0, "AMBIGUOUS": 0, "NONE": 0, "right": 0, "wrong": 0})
                        v = r["verdict"]
                        s[v] = s.get(v, 0) + 1
                        if v == "CONFIDENT":
                            s["right" if r["layout"] == lay else "wrong"] += 1
    # ID khác nhau nhưng cùng bố cục
    for lay in ("ab2023_t17", "wave_t17"):
        for ident in ([1, 3, 0xFD, 0x11, 1], [1, 4, 0xDF, 0x11, 1], [7, 7, 7, 7, 7]):
            scenario("%s với ECM %s" % (lay, bytes(ident).hex()), E.Personality(layout=lay, ecm_id=bytes(ident)),
                     ["--poll", "1"], layout=lay, expect=lambda w, r: need(r["result"] == "OK", r["result"]))

# ================================================================================ nhóm 4: kiểm kê bảng
def group_inventory():
    print("[4] Kiểm kê / quét bảng")
    served = {0x00: bytes([1, 3, 0xFD, 0x11, 1]), 0x17: None}
    extra = {0x20: bytes([0xC3, 0x80, 0x00]), 0xD0: bytes([0] * 30), 0xD1: bytes([0] * 7), 0x67: bytes([0x01, 0x02]),
             0x73: bytes([5, 5])}
    p = E.Personality(extra_tables=extra)
    w, r = scenario("quét 0x00-0xFF: tập bảng có dữ liệu = đúng tập ECU phục vụ", p, ["--sweep", "--poll", "1"],
                    expect=lambda w, r: need(
                        sorted(int(k, 16) for k, v in r["tables"].items() if v[0] == "DATA") ==
                        sorted([0x00, 0x17] + list(extra.keys())),
                        "DATA=%s" % sorted(k for k, v in r["tables"].items() if v[0] == "DATA")))
    scenario("quét: tổng bảng = 256, không mất bảng nào",
             E.Personality(extra_tables=extra), ["--sweep"],
             expect=lambda w, r: need(r["n_data"] + r["n_empty"] + r["n_silent"] + r["n_bad"] == len(r["tables"])
                                      and len(r["tables"]) == 256, "tables=%d" % len(r["tables"])))
    scenario("quét: bảng im lặng khi không có (ECU lì)", E.Personality(extra_tables=extra, silent_unlisted=True),
             ["--sweep"], expect=lambda w, r: need(r["result"] in ("OK", "NO_RESPONSE") and not w.violations,
                                                   r["result"]))
    scenario("quét: 20 bảng trả khung hỏng", E.Personality(garbage_tables=set(range(0x30, 0x44))), ["--sweep"],
             expect=lambda w, r: need(r["result"] == "OK" and r["n_bad"] > 0, "n_bad=%d" % r["n_bad"]))
    scenario("quét: bảng chính 0x17 im lặng", E.Personality(silent_tables={0x17}), ["--poll", "1"],
             expect=lambda w, r: need(r["result"] in ("OK",), r["result"]))
    scenario("chế độ thường không quét 256 bảng", E.Personality(), ["--year", "2023"],
             expect=lambda w, r: need(len([1 for k, v in r["tables"].items()]) < 60,
                                      "số bảng đã hỏi=%d" % len(r["tables"])))
    n_req = lambda w: sum(1 for (_, f) in w.tx_frames if len(f) > 2 and f[2] == 0x71)
    scenario("chế độ thường: số yêu cầu bảng nhỏ", E.Personality(), ["--year", "2023", "--frames", "4"],
             expect=lambda w, r: need(n_req(w) < 40, "yêu cầu bảng=%d" % n_req(w)))
    scenario("rớt phiên giữa lúc quét → nối lại ≤3", E.Personality(drop_session_after=40, extra_tables=extra), ["--sweep"],
             expect=lambda w, r: need(r["reconnects"] <= 3, "reconnects=%d" % r["reconnects"]))

# ================================================================================ nhóm 5: DTC
def group_dtc():
    print("[5] DTC (chỉ đọc)")
    cases = [([], []), ([(1, 1)], []), ([(12, 1), (21, 2)], [(3, 1)]), ([(1, 1), (2, 2), (3, 3)], [(9, 9), (8, 8), (7, 7)])]
    for i, (cur, sto) in enumerate(cases):
        scenario("DTC hiện=%s lưu=%s" % (cur, sto), E.Personality(dtc_current=cur, dtc_stored=sto), ["--poll", "1"],
                 expect=lambda w, r, cur=cur, sto=sto: need(
                     r["dtc_read"] and [tuple(x) for x in r["dtc_cur"]] == cur and [tuple(x) for x in r["dtc_stored"]] == sto,
                     "cur=%s stored=%s" % (r["dtc_cur"], r["dtc_stored"])))
    w, r = scenario("không bao giờ gửi 0x60 sau cả phiên đầy đủ", E.Personality(dtc_current=[(1, 1)]), ["--sweep", "--poll", "20"],
                    expect=lambda w, r: need(not any(len(f) > 2 and f[2] in (0x60,) for (_, f) in w.tx_frames), "có 0x60 trên dây"))

# ================================================================================ nhóm 6: tấn công chính máy đọc
def group_attack():
    print("[6] SafetyPolicy: lệnh cấm / khung hỏng không được ra dây")
    p = E.Personality()
    w, r = scenario("20 lệnh cấm + khung hỏng bị chặn hết", p, ["--attack"],
                    expect=lambda w, r: need(r["blocked_seen"] == r["tried"] and r["policy_blocked"] >= r["tried"] and
                                             len(w.tx_frames) == 0 and not w.violations,
                                             "tried=%s blocked=%s on-wire=%d" % (r["tried"], r["blocked_seen"], len(w.tx_frames))))

# ================================================================================ nhóm 7: log thật AB125
def load_real_log():
    path = os.path.join(HERE, "..", "pc_tests", "fixtures", "ab125_real_log.txt")
    frames = {}
    for ln in open(path, encoding="utf-8", errors="replace"):
        m = re.search(r"Table ([0-9A-F]{2}) -> ((?:[0-9A-F]{2} ?)+)", ln)
        if m:
            b = bytes.fromhex(m.group(2).replace(" ", ""))
            frames.setdefault(int(m.group(1), 16), []).append(b)
    return frames

def group_real():
    print("[7] Phát lại khung THẬT từ log Air Blade 125 (nguồn: github.com/quangvd917/ab125-kline)")
    fr = load_real_log()
    ok = all(E.frame_ok(f) for lst in fr.values() for f in lst)
    record("khung thật: mọi khung đúng len+checksum theo bộ kiểm độc lập", ok, "")
    p = E.Personality(wake_a=False, wake_b=True, replay_frames=fr, ecm_id=bytes([1, 3, 0xFD, 0x11, 1]))
    def ex(w, r):
        bad = []
        if r["result"] != "OK": return ["result=%s" % r["result"]]
        if r["layout"] != "ab2023_t17":
            bad.append("layout=%s verdict=%s" % (r["layout"], r["verdict"]))
        want = {"rpm": 0, "ect": 72, "iat": 30, "speed": 0}
        for k, v in want.items():
            if abs(r["signals"].get(k, {"v": -999})["v"] - v) > 0.5: bad.append("%s=%s (log: %s)" % (k, r["signals"].get(k), v))
        if abs(r["signals"].get("vbat", {"v": 0})["v"] - 12.7) > 0.05: bad.append("vbat=%s" % r["signals"].get("vbat"))
        if r["verdict"] == "NONE": bad.append("verdict NONE")
        return bad
    w, r = scenario("log thật (xe tắt máy, khung tĩnh)", p, ["--poll", "2", "--sweep"], expect=ex)
    if r:
        stats["real_log"] = {"verdict": r["verdict"], "layout": r["layout"]}
    # cùng log nhưng Wave-like: cũng không được CONFIDENT sai
    scenario("log thật + ECM lạ + hint=2021", E.Personality(wake_a=False, wake_b=True, replay_frames=fr, ecm_id=bytes([4, 4, 4, 4, 4])),
             ["--year", "2021", "--poll", "2"], expect=ex)

# ================================================================================ nhóm 8: nhiễu / mất gói
def group_noise():
    print("[8] Nhiễu bit / mất gói")
    for noise in (0.0, 0.002, 0.01, 0.03):
        for drop in (0.0, 0.05, 0.15):
            p = E.Personality(noise_prob=noise, drop_prob=drop, seed=3)
            scenario("nhiễu=%.3f mất=%.2f" % (noise, drop), p, ["--poll", "5"], layout="ab2023_t17",
                     expect=lambda w, r: need(r["result"] in ("OK", "NO_RESPONSE"), r["result"]))

# ================================================================================ hiệu chuẩn scorer
def group_calib():
    print("[9a] Hiệu chuẩn: tỉ lệ 'CONFIDENT sai' trên ECU có bố cục lạ (ngẫu nhiên nhưng ổn định)")
    n = 600; wrong = 0; amb = 0
    for sd in range(n):
        p = E.Personality(layout="unknown", layout_seed=sd * 7 + 1, engine_on=(sd % 2 == 0), seed=sd + 1)
        try:
            w, r = run(p, ["--poll", "1"])
        except Exception as e:
            record("calib#%d" % sd, False, str(e)); continue
        if r["verdict"] == "CONFIDENT": wrong += 1
        elif r["verdict"] == "AMBIGUOUS": amb += 1
    stats["calib_unknown"] = {"n": n, "confident_wrong": wrong, "ambiguous": amb, "rate_wrong_pct": round(100.0 * wrong / n, 2)}
    record("CONFIDENT sai ≤ 0.5%% trên %d ECU bố cục lạ (đo được %d)" % (n, wrong), wrong <= 3, "")

# ================================================================================ nhóm 10: tiến độ / snapshot / hủy / log / phân tích
import tempfile
import replay_log as RL

def parse_dut_log(path):
    tx, rx, pulses = [], [], []
    for ln in open(path, encoding="utf-8"):
        p = ln.split()
        if not p or p[0].startswith("#"):
            continue
        if p[1] == "TX":
            tx.append(bytes(int(x, 16) for x in p[2:]))
        elif p[1] == "RX":
            rx.extend(int(x, 16) for x in p[2:])
        elif p[1] == "PULSE":
            pulses.append((int(p[2]), int(p[3])))
    return tx, rx, pulses

def group_link():
    print("[10] Tiến độ / snapshot / hủy / nhật ký thô / phát lại / phân tích byte")
    # --- snapshot khớp báo cáo ---
    def ex_snap(w, r):
        s = r["snap"]
        n_data = sum(1 for v in r["tables"].values() if v[0] == "DATA")
        return (need(s["state"] == 2 and s["stage"] == 6 and s["result"] == 0, "snap state/stage/result sai: %s" % s) +
                need(s["attempt"] == len(r["attempts"]), "attempt=%s vs %d" % (s["attempt"], len(r["attempts"]))) +
                need(s["attempt_max"] == 18, "attempt_max=%s" % s["attempt_max"]) +
                need(s["n_list"] == min(n_data, 24), "n_list=%s n_data=%s" % (s["n_list"], n_data)) +
                need(s["verdict"] == {"NONE": 0, "AMBIGUOUS": 1, "CONFIDENT": 2}[r["verdict"]], "verdict snap=%s" % s["verdict"]) +
                need(s["ecm_valid"], "ecm_valid") + need(r["snaps"] >= 8, "ít thông báo tiến độ: %d" % r["snaps"]) +
                need(s["tbl_done"] == s["tbl_total"] > 0, "tbl %s/%s" % (s["tbl_done"], s["tbl_total"])))
    scenario("snapshot khớp báo cáo (bình thường)", E.Personality(extra_tables={0x20: bytes([1, 2, 3])}), ["--poll", "3"], expect=ex_snap)
    scenario("snapshot khớp báo cáo (quét 256 bảng)", E.Personality(extra_tables={0x20: bytes([1, 2, 3])}), ["--poll", "3", "--sweep"], expect=ex_snap)
    # --- số lần thông báo tiến độ tăng theo số lần thử ---
    w, r = scenario("tiến độ: nhiều lần thử → nhiều thông báo", E.Personality(low_range=(55, 65), high_range=(125, 135)), ["--poll", "1"],
                    expect=lambda w, r: need(r["result"] == "OK" and r["snap"]["attempt"] >= 3 and r["snaps"] >= 12, "attempt=%s snaps=%s" % (r["snap"]["attempt"], r["snaps"])))
    # --- hủy ---
    for n in (1, 2, 3, 5, 8, 13, 21, 34):
        scenario("hủy sau %d thông báo" % n, E.Personality(dead=True), ["--cancel-after", str(n)],
                 expect=lambda w, r, n=n: need(r["result"] == "ABORTED" and r["state"] == 4 and not w.violations and r["elapsed_ms"] < 120000,
                                              "result=%s state=%s" % (r["result"], r["state"])))
    for n in (6, 10, 14, 20, 30):
        scenario("hủy giữa lượt kiểm kê/quét sau %d" % n, E.Personality(extra_tables={0x20: bytes([1, 2, 3])}), ["--sweep", "--cancel-after", str(n)],
                 expect=lambda w, r: need(r["result"] in ("ABORTED", "OK") and not w.violations, "result=%s" % r["result"]))
    # --- bố cục NONE: không hiện số nào ---
    for sd in (3, 5, 9):
        scenario("bố cục lạ (seed %d): kết nối nhưng KHÔNG hiện số" % sd, E.Personality(layout="unknown", layout_seed=sd), ["--poll", "3"],
                 expect=lambda w, r: need(r["result"] == "OK" and r["connected"] and r["verdict"] == "NONE" and not r["layout_usable"] and r["signals"] == {},
                                          "verdict=%s usable=%s signals=%s" % (r["verdict"], r["layout_usable"], list(r["signals"]))))
    # --- DTC làm mới ---
    scenario("làm mới DTC sau kết nối", E.Personality(dtc_current=[(12, 1)], dtc_stored=[(21, 2), (3, 1)]), ["--poll", "2", "--dtc-refresh"],
             expect=lambda w, r: need([tuple(x) for x in r["dtc_cur"]] == [(12, 1)] and [tuple(x) for x in r["dtc_stored"]] == [(21, 2), (3, 1)],
                                      "cur=%s sto=%s" % (r["dtc_cur"], r["dtc_stored"])))
    # --- nhật ký thô khớp với dây ---
    tmp = tempfile.mkdtemp()
    for tag, pers, args in (("AB", E.Personality(), ["--poll", "10"]),
                            ("sweep", E.Personality(extra_tables={0x20: bytes([1, 2, 3])}, dtc_current=[(1, 1)]), ["--poll", "5", "--sweep"]),
                            ("echo tắt + nhiễu", E.Personality(echo=False, noise_prob=0.01, seed=5), ["--poll", "10"])):
        path = os.path.join(tmp, "log_%d.txt" % len(os.listdir(tmp)))  # tên ASCII: DUT .exe trên Windows không mở được đường dẫn có dấu
        def ex_log(w, r, path=path):
            tx, rx, pulses = parse_dut_log(path)
            wire_tx = [fr for (_, fr) in w.tx_frames]
            return (need(tx == wire_tx, "TX trong log (%d) ≠ TX trên dây (%d)" % (len(tx), len(wire_tx))) +
                    need(rx == w.rx_delivered, "RX trong log (%d byte) ≠ byte đã giao (%d)" % (len(rx), len(w.rx_delivered))) +
                    need(pulses == [(lo, hi) for (_, _, lo, hi) in w.pulses], "PULSE log=%s dây=%s" % (pulses, [(lo, hi) for (_, _, lo, hi) in w.pulses])))
        scenario("nhật ký thô khớp dây (%s)" % tag, pers, args + ["--log", path], expect=ex_log)
    # --- vòng đệm bị đè: phần đuôi vẫn đúng và dòng nào cũng nguyên vẹn ---
    path = os.path.join(tmp, "log_ring.txt")
    def ex_ring(w, r):
        tx, rx, _ = parse_dut_log(path)
        wire_tx = [fr for (_, fr) in w.tx_frames]
        bad = need(r["log_dropped"] > 0, "vòng đệm không bị đè (dropped=0)")
        bad += need(len(tx) > 0 and tx == wire_tx[-len(tx):], "đuôi TX không khớp dây")
        for ln in open(path, encoding="utf-8"):
            p = ln.split()
            if p and not p[0].startswith("#") and p[1] in ("TX", "RX"):
                bad += need(all(len(x) == 2 for x in p[2:]), "dòng log bị cụt: %s" % ln.strip())
        return bad
    scenario("vòng đệm log nhỏ (512 B) bị đè vẫn nguyên vẹn", E.Personality(), ["--poll", "20", "--log", path, "--log-cap", "512"], expect=ex_ring)
    # --- phát lại log vào máy đọc: cùng kết luận ---
    for tag, lay, eng in (("AB2023", "ab2023_t17", True), ("Wave", "wave_t17", True), ("H11", "h11_t11", False), ("K2C", "k2c_t17", True)):
        p0 = E.Personality(layout=lay, engine_on=eng, wake_a=False, wake_b=True, echo=True, extra_tables={0x20: bytes([1, 2, 3])})
        path = os.path.join(tmp, "orig_%s.txt" % tag)
        try:
            w0, r0 = run(p0, ["--poll", "10", "--log", path])
            p1, info = RL.build_personality(RL.parse_log(open(path, encoding="utf-8").read()))
            w1, r1 = run(p1, ["--poll", "5"])
        except Exception as e:
            record("phát lại log %s" % tag, False, str(e)); continue
        bad = police(w1, r1, "") + need(info["wake_b"] and not info["wake_a"], "suy ra wake sai: %s" % info)
        bad += need(r1["result"] == "OK" and r1["verdict"] == r0["verdict"] and r1["layout"] == r0["layout"] and r1["ecm"] == r0["ecm"],
                    "phát lại: %s/%s/%s ≠ gốc %s/%s/%s" % (r1["result"], r1["verdict"], r1["layout"], r0["result"], r0["verdict"], r0["layout"]))
        bad += need({k: v for k, v in r1["tables"].items() if v[0] == "DATA"} == {k: v for k, v in r0["tables"].items() if v[0] == "DATA"},
                    "tập bảng DATA khác nhau")
        bad += need(info["pulse"] == (70, 120) or tuple(info["pulse"]) == (70, 120), "xung suy ra %s" % (info["pulse"],))
        record("phát lại log → cùng kết luận (%s)" % tag, not bad, "; ".join(bad))
    # --- phân tích byte (pha 5) ---
    def ex_cal(w, r):
        c = r["cal"]
        if len(c) < 8:
            return ["báo cáo ngắn: %d" % len(c)]
        cls = [x[3] for x in c]
        # 0 CONSTANT 1 FOLLOWS 2 ANTI 3 VARIES
        return (need(cls[2] == 0, "d2 (hằng) phải CONSTANT, được %d" % cls[2]) +
                need(cls[3] == 1, "d3 (theo RPM) phải FOLLOWS, được %d corr=%d" % (cls[3], c[3][2])) +
                need(cls[4] == 2, "d4 (ngược RPM) phải ANTI, được %d corr=%d" % (cls[4], c[4][2])) +
                need(cls[5] == 3 and abs(c[5][2]) < 90, "d5 (nhiễu) phải VARIES, được %d corr=%d" % (cls[5], c[5][2])) +
                need(cls[7] == 0, "d7 (hằng) phải CONSTANT") +
                need(r["snap"]["cal_state"] == 2 and r["snap"]["cal_frames"] >= 50, "cal_state=%s frames=%s" % (r["snap"]["cal_state"], r["snap"]["cal_frames"])) +
                need(r["verdict"] == "NONE" and not r["layout_usable"], "bố cục lạ phải NONE để chứng minh phân tích dùng RPM thô"))
    for sd in (1, 2, 3):
        scenario("pha 5: byte theo/ngược/nhiễu/hằng (seed %d)" % sd, E.Personality(layout="corr_test", layout_seed=sd, seed=sd, engine_on=True),
                 ["--poll", "0", "--calibrate", "150"], expect=ex_cal)
    def ex_cal_ab(w, r):
        c = r["cal"]
        cls = [x[3] for x in c]
        return (need(len(c) >= 16, "ngắn") + need(cls[0] == 1, "d0 (RPM cao) phải FOLLOWS") + need(cls[4] == 0 and cls[5] == 0, "d4,d5 (FF FF) phải CONSTANT") +
                need(cls[2] == 1, "d2 (TPS_V) phải FOLLOWS, corr=%d" % c[2][2]) + need(cls[15] == 1, "d15 (tốc độ) phải FOLLOWS, corr=%d" % c[15][2]))
    scenario("pha 5 trên AB2023: RPM/TPS/tốc độ theo ga, FF FF hằng", E.Personality(layout="ab2023_t17", engine_on=True, seed=2),
             ["--poll", "0", "--calibrate", "180"], expect=ex_cal_ab)
    scenario("pha 5 khi xe tắt máy: mọi byte hằng/không kết luận bừa", E.Personality(layout="ab2023_t17", engine_on=False),
             ["--poll", "0", "--calibrate", "60"],
             expect=lambda w, r: need(all(x[3] in (0, 3) for x in r["cal"]) and r["cal"][0][3] == 0, "kết luận bừa khi không có biến thiên: %s" % [x[3] for x in r["cal"]]))

# ================================================================================ fuzz
def fuzz(n, seed):
    print("[9] Fuzz %d tính cách ngẫu nhiên (seed=%d)" % (n, seed))
    rg = random.Random(seed)
    wrong = 0; conf = 0; connected = 0; expected = 0; missed = 0
    for i in range(n):
        lay = rg.choice(["ab2023_t17", "wave_t17", "h11_t11", "k2c_t17", "k2c_t11", "unknown"])
        ti = rg.randrange(3) if rg.random() < 0.8 else None
        idle, lo, hi = TIMINGS[ti] if ti is not None else (300, rg.choice([10, 15, 40]), rg.choice([10, 15, 40]))
        wa = rg.random() < 0.6; wb = rg.random() < 0.6
        if not (wa or wb): wa = True
        noise = rg.choice([0, 0, 0, 0.003, 0.01]); drop = rg.choice([0, 0, 0, 0.05])
        p = E.Personality(
            name="fuzz%d" % i, layout=lay, layout_seed=rg.randrange(1 << 20), seed=rg.randrange(1 << 20),
            engine_on=rg.random() < 0.7, wake_a=wa, wake_b=wb,
            low_range=(lo - 6, lo + 6), high_range=(hi - 6, hi + 6), echo=rg.random() < 0.7,
            resp_delay=rg.choice([2, 8, 20, 50, 100]), byte_gap=rg.choice([0.5, 1, 2]),
            ecm_id=rg.choice([bytes([1, 3, 0xFD, 0x11, 1]), bytes([1, 4, 0xDF, 0x11, 1]), bytes(rg.randrange(256) for _ in range(5))]),
            noise_prob=noise, drop_prob=drop,
            dtc_current=[(rg.randrange(1, 60), rg.randrange(1, 9)) for _ in range(rg.randrange(0, 4))],
            truth_kw=dict(ect0=rg.uniform(15, 95), iat0=rg.uniform(5, 45), vbat=rg.uniform(11.8, 13.2)),
            silent_unlisted=rg.random() < 0.15)
        yr = rg.choice([0, 2021, 2022, 2023, 2025])
        args = ["--year", str(yr), "--poll", "2"]
        if rg.random() < 0.15: args.append("--sweep")
        try:
            w, r = run(p, args)
        except Exception as e:
            record("fuzz#%d" % i, False, "lỗi chạy: %s" % e); continue
        bad = police(w, r, "")
        bad += check_values(w, r, lay)
        if lay != "unknown" and r["verdict"] == "CONFIDENT" and r["layout"] != lay:
            wrong += 1
        if r["verdict"] == "CONFIDENT": conf += 1
        should_connect = ti is not None and noise == 0 and drop == 0
        if should_connect:
            expected += 1
            if r["result"] == "OK": connected += 1
            else:
                missed += 1
                bad.append("đáng ra phải kết nối (variant A/B=%s/%s, timing=%s, delay=%s): result=%s" %
                           (wa, wb, ti, p.resp_delay, r["result"]))
        record("fuzz#%d %s" % (i, lay), not bad, "; ".join(bad))
    stats["fuzz"] = {"n": n, "confident": conf, "confident_wrong": wrong, "expected_connect": expected, "connected": connected}

# ================================================================================ main
VERBOSE = False
def main():
    global DUT, VERBOSE
    ap = argparse.ArgumentParser()
    ap.add_argument("--dut", default=DUT)
    ap.add_argument("--fuzz", type=int, default=150)
    ap.add_argument("--seed", type=int, default=2024)
    ap.add_argument("-v", action="store_true")
    ap.add_argument("--json")
    ap.add_argument("--only")
    a = ap.parse_args()
    DUT = a.dut; VERBOSE = a.v
    t0 = time.time()
    groups = [("wake", group_wake), ("ecm", group_ecm), ("layout", group_layout), ("inventory", group_inventory),
              ("dtc", group_dtc), ("attack", group_attack), ("real", group_real), ("noise", group_noise), ("link", group_link)]
    for name, g in groups:
        if a.only and a.only != name: continue
        g()
    if not a.only or a.only == "calib":
        group_calib()
    if a.fuzz and (not a.only or a.only == "fuzz"):
        fuzz(a.fuzz, a.seed)
    n = len(results); f = sum(1 for _, ok, _ in results if not ok)
    print("\n==== Thống kê verdict theo bố cục (đích thực → máy đọc kết luận) ====")
    for k, v in sorted((k, v) for k, v in stats.items() if isinstance(k, tuple)):
        print("  %-12s %-4s CONFIDENT=%d (đúng %d, SAI %d)  AMBIGUOUS=%d  NONE=%d" %
              (k[0], k[1], v["CONFIDENT"], v["right"], v["wrong"], v["AMBIGUOUS"], v["NONE"]))
    for k in ("real_log", "calib_unknown", "fuzz"):
        if k in stats: print("  %s: %s" % (k, stats[k]))
    print("\n==== %d kiểm tra, %d đạt, %d trượt (%.1f s) ====" % (n, n - f, f, time.time() - t0))
    if a.json:
        json.dump({"total": n, "failed": f, "stats": {str(k): v for k, v in stats.items()},
                   "failures": [(nm, d) for nm, ok, d in results if not ok]}, open(a.json, "w"), indent=1, ensure_ascii=False)
    return 1 if f else 0

if __name__ == "__main__":
    sys.exit(main())
