#!/usr/bin/env python3
"""trace_tables.py - đọc vết DevLink (NDJSON) và thống kê MỌI khung ECU đã gửi, theo bảng và theo byte.

Dùng để tìm ý nghĩa byte chưa giải mã (docs/17): byte nào đổi, đổi khi nào, có tương quan với RPM không.
Chỉ đọc vết (mặc định ~/.motoecu-traces/, ngoài repo); không nói chuyện với xe hay board.

  py tools/dev/trace_tables.py                      # vết mới nhất
  py tools/dev/trace_tables.py trace-A.jsonl trace-B.jsonl   # gộp nhiều vết
  py tools/dev/trace_tables.py --table 0x20         # chỉ một bảng
  py tools/dev/trace_tables.py --csv 0x17 > t17.csv # chuỗi thời gian một bảng (t_ms, byte0, byte1, ...)
  py tools/dev/trace_tables.py --all                # gộp tất cả vết trong thư mục

Khung phản hồi: 02 LEN SVC TABLE dữ liệu... CS (tổng mọi byte ≡ 0 mod 256). Trên dây K một dây, khung RX thường bắt
đầu bằng bản echo của khung vừa gửi; công cụ tự tách phần phản hồi.
"""
import argparse, glob, json, os, statistics, sys
from collections import Counter, defaultdict

TRACE_DIR = os.path.join(os.path.expanduser('~'), '.motoecu-traces')


def split_reply(b):
    """Trả về (svc, table, data) nếu khung có phản hồi hợp lệ ở cuối, ngược lại None."""
    n = len(b)
    for pos in range(n - 4):
        if b[pos] == 0x02 and pos + b[pos + 1] == n and b[pos + 1] >= 5 and sum(b[pos:]) % 256 == 0:
            return b[pos + 2], b[pos + 3], bytes(b[pos + 4:n - 1])
    return None


def load(files):
    rows = []   # (file, t_ms, svc, table, data)
    for f in files:
        with open(f, encoding='utf8') as fh:
            for line in fh:
                try:
                    j = json.loads(line)
                except ValueError:
                    continue
                if j.get('k') != 'rx':
                    continue
                try:
                    b = bytes(int(x, 16) for x in j['h'].split())
                except (KeyError, ValueError):
                    continue
                r = split_reply(b)
                if r:
                    rows.append((os.path.basename(f), j.get('t', 0), r[0], r[1], r[2]))
    return rows


def corr(x, y):
    if len(set(x)) < 2 or len(set(y)) < 2:
        return 0.0
    mx, my = statistics.mean(x), statistics.mean(y)
    sx, sy = statistics.pstdev(x), statistics.pstdev(y)
    return sum((a - mx) * (b - my) for a, b in zip(x, y)) / len(x) / sx / sy


def report(rows, only_table):
    by = defaultdict(list)
    for f, t, svc, tb, d in rows:
        by[(svc, tb)].append((f, t, d))
    names = {0x71: 'đọc bảng', 0x73: 'mã lỗi đã lưu', 0x74: 'mã lỗi hiện hành', 0x00: 'khởi tạo'}
    # RPM (hai byte đầu của bảng 0x17) để tính tương quan
    rpm_by_file_t = {}
    for f, t, d in by.get((0x71, 0x17), []):
        if len(d) >= 2:
            rpm_by_file_t[(f, t)] = d[0] * 256 + d[1]
    for (svc, tb) in sorted(by):
        if only_table is not None and tb != only_table:
            continue
        items = by[(svc, tb)]
        lens = Counter(len(d) for _, _, d in items)
        n = max(lens, key=lens.get)
        ds = [d for _, _, d in items if len(d) == n]
        print('=== dịch vụ 0x%02X (%s) bảng/trang 0x%02X: %d mẫu, độ dài dữ liệu %s' % (
            svc, names.get(svc, '?'), tb, len(items), dict(lens)))
        if n == 0:
            print('    (rỗng: ECU không có dữ liệu ở bảng này)')
            continue
        rp = [rpm_by_file_t.get((f, t)) for f, t, d in items if len(d) == n]
        usable = all(r is not None for r in rp) and len(rp) > 5
        for i in range(n):
            v = [d[i] for d in ds]
            c = Counter(v)
            top = ', '.join('%02X×%d' % (x, k) for x, k in c.most_common(3))
            extra = ''
            if usable and len(set(v)) > 1:
                extra = '  r(RPM)=%+.2f' % corr(v, rp)
            print('    d%-2d min=%02X max=%02X khác=%-3d đầu=%02X cuối=%02X  top: %s%s' % (
                i, min(v), max(v), len(c), v[0], v[-1], top, extra))


def csv_series(rows, table):
    ds = [(t, d) for f, t, svc, tb, d in rows if svc == 0x71 and tb == table]
    if not ds:
        sys.exit('không có khung nào của bảng 0x%02X' % table)
    n = max(len(d) for _, d in ds)
    print('t_ms,' + ','.join('d%d' % i for i in range(n)))
    for t, d in ds:
        print('%d,%s' % (t, ','.join(str(d[i]) if i < len(d) else '' for i in range(n))))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('files', nargs='*')
    ap.add_argument('--table', help='chỉ một bảng, ví dụ 0x20 hoặc 32')
    ap.add_argument('--csv', help='in chuỗi thời gian của bảng này dạng CSV')
    ap.add_argument('--all', action='store_true', help='gộp mọi vết trong thư mục vết')
    a = ap.parse_args()
    files = a.files
    if not files:
        allf = sorted(glob.glob(os.path.join(TRACE_DIR, 'trace-*.jsonl')))
        if not allf:
            sys.exit('không có vết trong ' + TRACE_DIR)
        files = allf if a.all else [allf[-1]]
    rows = load(files)
    if not rows:
        sys.exit('không có khung phản hồi nào trong ' + ', '.join(files))
    if a.csv:
        csv_series(rows, int(a.csv, 0))
        return
    print('# %d khung phản hồi từ %d vết' % (len(rows), len(files)))
    report(rows, int(a.table, 0) if a.table else None)


if __name__ == '__main__':
    main()
