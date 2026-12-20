#!/usr/bin/env python3
"""trace_cycle.py - phân tích MỘT chu trình đo: khớp từng byte bảng phụ (0xD0, 0xD1, 0x20, 0x67, 0x70, d14...)
với các giá trị đã biết (RPM, TPS, ECT, phun, O2, bình...) rồi in hệ số hồi quy.

Cách dùng (xem thêm tools/dev/cycle_guide.ps1 đọc từng bước qua loa và ghi mốc thời gian):
  py -X utf8 tools/dev/trace_cycle.py                       # vết mới nhất, không có mốc bước
  py -X utf8 tools/dev/trace_cycle.py trace.jsonl marks.txt # có mốc bước (file do cycle_guide.ps1 ghi)
  --shift S   dịch mốc bước S giây nếu lệch (vết khởi động trễ/sớm so với loa)
  --min-r 0.6 chỉ in cặp có |r| từ ngưỡng này

Chỉ đọc vết (~/.motoecu-traces/, ngoài repo); không nói chuyện với xe.
Thời gian vết là đồng hồ truyền thông (ms); đổi sang giờ thật nhờ tên file trace-YYYYMMDD-HHMMSS.
"""
import argparse, bisect, calendar, glob, os, statistics, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trace_tables import load, TRACE_DIR  # noqa: E402


def hold(ts, vs, t):
    i = bisect.bisect_right(ts, t) - 1
    return vs[i] if i >= 0 else None


def fit(x, y):
    n = len(x)
    mx, my = sum(x) / n, sum(y) / n
    sx = sum((a - mx) ** 2 for a in x)
    sy = sum((b - my) ** 2 for b in y)
    if sx == 0 or sy == 0:
        return None
    sxy = sum((a - mx) * (b - my) for a, b in zip(x, y))
    r = sxy / (sx * sy) ** 0.5
    a = sxy / sx
    return r, a, my - a * mx


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('trace', nargs='?')
    ap.add_argument('marks', nargs='?')
    ap.add_argument('--shift', type=float, default=0.0)
    ap.add_argument('--min-r', type=float, default=0.6)
    a = ap.parse_args()
    path = a.trace
    if not path:
        fs = sorted(glob.glob(os.path.join(TRACE_DIR, 'trace-*.jsonl')))
        if not fs:
            sys.exit('không có vết')
        path = fs[-1]
    rows = load([path])
    if not rows:
        sys.exit('vết không có khung phản hồi')
    t0 = min(r[1] for r in rows)
    try:
        base = calendar.timegm(time.strptime(os.path.basename(path)[6:21], '%Y%m%d-%H%M%S'))  # tên file theo giờ UTC
    except ValueError:
        base = None

    # --- chuỗi thời gian theo bảng ---
    tabs = {}
    for f, t, svc, tb, d in rows:
        if svc == 0x71:
            tabs.setdefault(tb, []).append((t, d))
    if 0x17 not in tabs:
        sys.exit('thiếu bảng 0x17')
    ref = {}   # tên -> (ts, vs)

    def addref(name, fn, tb=0x17, need=0):
        s = [(t, fn(d)) for t, d in tabs.get(tb, []) if len(d) > need]
        if s:
            ref[name] = ([x[0] for x in s], [x[1] for x in s])
    addref('RPM', lambda d: d[0] * 256 + d[1], need=1)
    addref('TPS%', lambda d: d[3] * 0.625, need=3)
    addref('TPS_V', lambda d: d[2] * 5 / 255, need=2)
    addref('ECT_C', lambda d: d[5] - 40, need=5)
    addref('IAT_C', lambda d: d[7] - 40, need=7)
    addref('BAT_V', lambda d: d[10] / 10, need=10)
    addref('INJ16', lambda d: d[11] * 256 + d[12], need=12)
    addref('IGN', lambda d: d[13] / 2 - 64, need=13)
    addref('d14', lambda d: d[14], need=14)
    addref('SPEED', lambda d: d[15], need=15)
    addref('O2_V', lambda d: d[0] * 5 / 256, tb=0x20)
    addref('STFT', lambda d: d[1] - 128, tb=0x20, need=1)

    # --- ứng viên: mọi byte và cặp 16 bit của bảng phụ ---
    cands = {}
    for tb, items in tabs.items():
        if tb in (0x17, 0x00):
            continue
        n = max(len(d) for _, d in items)
        full = [(t, d) for t, d in items if len(d) == n]
        for i in range(n):
            s = [(t, d[i]) for t, d in full]
            if len(set(v for _, v in s)) > 1:
                cands['T%02X.d%d' % (tb, i)] = ([x[0] for x in s], [x[1] for x in s])
            if i + 1 < n:
                s2 = [(t, d[i] * 256 + d[i + 1]) for t, d in full]
                if len(set(v for _, v in s2)) > 1 and len(set(d[i] for _, d in full)) > 1:
                    cands['T%02X.d%d:%d(16bit)' % (tb, i, i + 1)] = ([x[0] for x in s2], [x[1] for x in s2])
    # d14 của 0x17 cũng là ứng viên
    if 'd14' in ref:
        cands['T17.d14'] = ref['d14']

    print('# vết %s: %d khung, %.0f s' % (os.path.basename(path), len(rows), (max(r[1] for r in rows) - t0) / 1000))
    print('# ứng viên đổi giá trị: %s' % (', '.join(sorted(cands)) or '(không có)'))
    print()

    # --- hồi quy ---
    print('== Khớp ứng viên với giá trị đã biết (r = tương quan, y = a*x + b, y là byte/16 bit ứng viên) ==')
    for cn in sorted(cands):
        ts, vs = cands[cn]
        res = []
        for rn, (rt, rv) in ref.items():
            if rn == 'd14' and cn == 'T17.d14':
                continue
            xs, ys = [], []
            for t, v in zip(ts, vs):
                x = hold(rt, rv, t)
                if x is not None:
                    xs.append(x)
                    ys.append(v)
            if len(xs) < 8:
                continue
            r = fit(xs, ys)
            if r and abs(r[0]) >= a.min_r:
                res.append((abs(r[0]), rn, r))
        res.sort(reverse=True)
        print('%s  (min=%d max=%d, %d mẫu)' % (cn, min(vs), max(vs), len(vs)))
        if not res:
            print('    chưa khớp với giá trị nào (|r| < %.1f): có thể cờ/giá trị khác' % a.min_r)
        for _, rn, (r, k, b) in res[:4]:
            print('    ~ %-6s r=%+.2f  y = %.4g*x %+.4g' % (rn, r, k, b))

    # --- phân tích ĐỒNG THỜI: mọi đại lượng trên cùng lưới thời gian ---
    allv = dict(ref)
    unknown = [c for c in sorted(cands) if c in ('T17.d14',) or c in ('TD0.d11', 'TD0.d12') or c in ('TD1.d0', 'TD1.d4')
               or c.startswith('T67') or c.startswith('T70')]
    for c in unknown:
        allv[c] = cands[c]
    known = [k for k in ('RPM', 'TPS%', 'ECT_C', 'IAT_C', 'BAT_V', 'INJ16', 'IGN', 'SPEED', 'O2_V', 'STFT') if k in ref]
    ts_all = [t for t, _ in tabs[0x17]]
    grid = list(range(ts_all[0], ts_all[-1], 200))
    cols = {}
    for k, (kt, kv) in allv.items():
        cols[k] = [hold(kt, kv, g) for g in grid]
    ok = [i for i in range(len(grid)) if all(cols[k][i] is not None for k in cols)]
    print()
    print('== PHÂN TÍCH ĐỒNG THỜI (%d điểm lưới 0,2 s, mọi đại lượng cùng lúc) ==' % len(ok))
    names = list(cols)
    data = {k: [cols[k][i] for i in ok] for k in names}

    def corr_(x, y):
        f = fit(x, y)
        return f[0] if f else 0.0
    print('Ma trận tương quan (hàng: ứng viên chưa giải; cột: đại lượng đã biết)')
    print('%-24s' % '' + ''.join('%8s' % k[:7] for k in known))
    for u in unknown:
        print('%-24s' % u[:23] + ''.join('%+8.2f' % corr_(data[k], data[u]) for k in known))

    def lsq(X, y):  # X: danh sách cột; trả hệ số [b0, b1...]
        m = len(X) + 1
        A = [[0.0] * (m + 1) for _ in range(m)]
        rows_ = [[1.0] + [c[i] for c in X] for i in range(len(y))]
        for r_, yy in zip(rows_, y):
            for i in range(m):
                for j in range(m):
                    A[i][j] += r_[i] * r_[j]
                A[i][m] += r_[i] * yy
        for i in range(m):
            piv = max(range(i, m), key=lambda r: abs(A[r][i]))
            if abs(A[piv][i]) < 1e-9:
                return None
            A[i], A[piv] = A[piv], A[i]
            for r in range(m):
                if r != i:
                    f_ = A[r][i] / A[i][i]
                    for c in range(i, m + 1):
                        A[r][c] -= f_ * A[i][c]
        return [A[i][m] / A[i][i] for i in range(m)]

    def r2(X, y, beta):
        my = sum(y) / len(y)
        ss_t = sum((v - my) ** 2 for v in y)
        ss_r = sum((v - (beta[0] + sum(b * c[i] for b, c in zip(beta[1:], X)))) ** 2 for i, v in enumerate(y))
        return 1 - ss_r / ss_t if ss_t else 0.0
    print()
    print('Hồi quy nhiều biến (chọn dần tối đa 3 đại lượng đã biết giải thích nhiều nhất)')
    for u in unknown:
        y = data[u]
        chosen, best = [], 0.0
        for _ in range(3):
            cand_best = None
            for k in known:
                if k in chosen:
                    continue
                X = [data[c] for c in chosen + [k]]
                beta = lsq(X, y)
                if beta:
                    v = r2(X, y, beta)
                    if cand_best is None or v > cand_best[0]:
                        cand_best = (v, k, beta)
            if cand_best is None or cand_best[0] - best < 0.02:
                break
            best, kk, beta = cand_best
            chosen.append(kk)
        if chosen:
            X = [data[c] for c in chosen]
            beta = lsq(X, y)
            expr = '%.4g' % beta[0] + ''.join(' %+.4g*%s' % (b, c) for b, c in zip(beta[1:], chosen))
            print('%s = %s   (R² = %.2f)' % (u, expr, best))
        else:
            print('%s: không đại lượng đã biết nào giải thích được (R² < 0.02)' % u)

    # --- theo bước ---
    if a.marks:
        if base is None:
            sys.exit('không đọc được giờ bắt đầu từ tên file vết; bỏ đối số marks')
        marks = []
        with open(a.marks, encoding='utf-8-sig') as fh:
            for line in fh:
                p = line.rstrip('\n').split('\t')
                if len(p) >= 2 and p[0].isdigit():
                    marks.append((int(p[0]) / 1000.0, p[1], p[2] if len(p) > 2 else ''))
        print()
        print('== Trung vị theo bước (bỏ 2 s đầu/cuối mỗi bước, lệch %+.1f s) ==' % a.shift)
        cols = ['RPM', 'TPS%', 'ECT_C', 'BAT_V', 'INJ16', 'O2_V'] + sorted(cands)
        cols = [c for c in cols if c in ref or c in cands]
        print('%-12s' % 'bước' + ''.join('%14s' % c[:13] for c in cols))
        for k, (ep, name, _) in enumerate(marks):
            end = marks[k + 1][0] if k + 1 < len(marks) else ep + 10
            lo = ep + a.shift + 2
            hi = end + a.shift - 2
            if hi <= lo:
                continue
            out = []
            for c in cols:
                rt, rv = (ref.get(c) or cands.get(c))
                sel = [v for t, v in zip(rt, rv) if lo <= base + (t - t0) / 1000.0 <= hi]
                out.append('%14s' % ('%.4g' % statistics.median(sel) if sel else '-'))
            print('%-12s' % name[:11] + ''.join(out))


if __name__ == '__main__':
    main()
