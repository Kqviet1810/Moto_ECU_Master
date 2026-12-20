#!/usr/bin/env python3
"""probe_diag.py - đọc vết DevLink và liệt kê TỪNG lần đánh thức cùng số đo chẩn đoán, để tìm vì sao dò lúc được lúc không.

  py -X utf8 tools/dev/probe_diag.py [vet.jsonl ...]     # mặc định: vết mới nhất

Mỗi dòng = một xung đánh thức. Cột:
  t(s)   giờ từ lúc board khởi động (đồng hồ truyền thông)        att  lần thử (từ bản ghi link)
  lo/hi  độ dài thật của hai nửa xung, ms (mong muốn 70/120 hay 25/25 ...)  lệch so với danh định
  idle   đoạn nghỉ cao thật (ms) và số mẫu K THẤP trong đó (phải là 0)
  lv     mức K: trước xung / ngay sau nhả thấp / cuối nửa cao (phải là 1/1/1; "1" = cao)
  nz     byte RX đã chờ trước / sau xung
  heap   heap trống (KB)
  kết quả  W = có phản hồi wake (0E 04 72 7C), I = init OK (02 04 00 FA), e = chỉ thấy echo, - = im lặng hoàn toàn
Cuối cùng: thống kê khi thành công và khi thất bại (độ lệch xung, heap, nhiễu), để so sánh hai nhóm.
Chỉ đọc vết (~/.motoecu-traces/, ngoài repo); không nói chuyện với xe.
"""
import glob, json, os, statistics, sys

TRACE_DIR = os.path.join(os.path.expanduser('~'), '.motoecu-traces')


def load(path):
    rows = []
    with open(path, encoding='utf8') as fh:
        for line in fh:
            try:
                rows.append(json.loads(line))
            except ValueError:
                pass
    return rows


def main():
    files = sys.argv[1:]
    if not files:
        allf = sorted(glob.glob(os.path.join(TRACE_DIR, 'trace-*.jsonl')))
        if not allf:
            sys.exit('không có vết')
        files = [allf[-1]]
    for f in files:
        rows = load(f)
        print('== %s: %d bản ghi' % (os.path.basename(f), len(rows)))
        if not any(r.get('k') == 'dg' for r in rows):
            print('   (vết không có bản ghi "dg": firmware cũ hoặc chưa phát xung nào)')
            continue
        att = '?'
        pulses = []
        cur = None
        for r in rows:
            k = r.get('k')
            if k == 'link':
                att = r.get('att', att)
            elif k == 'pulse':
                cur = {'t': r['t'], 'lo': r.get('lo'), 'hi': r.get('hi'), 'att': att, 'wk': r.get('wake'), 'res': '-', 'dg': None}
                pulses.append(cur)
            elif k == 'dg' and cur is not None and cur['dg'] is None:
                cur['dg'] = r
            elif k == 'rx' and cur is not None:
                h = r.get('h', '')
                if '0E 04 72 7C' in h:
                    cur['res'] = cur['res'].replace('-', '').replace('e', '') + 'W'
                if '02 04 00 FA' in h:
                    cur['res'] = cur['res'].replace('-', '').replace('e', '') + 'I'
                if cur['res'] in ('-',) and h:
                    cur['res'] = 'e'
        print(' %8s %3s %7s %7s %6s %10s %7s %5s %5s %s' % ('t(s)', 'att', 'lo ms', 'hi ms', 'idle', 'idle_thấp', 'lv', 'nz', 'heapK', 'kết quả'))
        ok_stats, bad_stats = [], []
        for p in pulses:
            d = p['dg']
            if not d:
                print(' %8.1f %3s %7s %7s  (không có số đo)  %s' % (p['t'] / 1000, p['att'], p['lo'], p['hi'], p['res']))
                continue
            lo, hi = d['lo_us'] / 1000.0, d['hi_us'] / 1000.0
            dlo, dhi = lo - (p['lo'] or 0), hi - (p['hi'] or 0)
            print(' %8.1f %3s %7.2f %7.2f %6.0f %4d/%-4d %d/%d/%d %3d/%-3d %5.0f %s%s' % (
                p['t'] / 1000, p['att'], lo, hi, d['idle_us'] / 1000.0, d['idle_low'], d['idle_n'],
                d['lv'][0], d['lv'][1], d['lv'][2], d['nz'][0], d['nz'][1], d['heap'] / 1024.0, p['res'],
                '   <- lệch xung %+.1f/%+.1f ms' % (dlo, dhi) if abs(dlo) > 2 or abs(dhi) > 2 else ''))
            rec = (dlo, dhi, d['idle_low'], d['nz'][0], d['nz'][1], d['heap'] / 1024.0)
            (ok_stats if 'I' in p['res'] or 'W' in p['res'] else bad_stats).append(rec)

        def summ(name, st):
            if not st:
                print('   %-10s: (không có)' % name)
                return
            print('   %-10s n=%-3d lệch lo trung vị %+.2f ms, lệch hi %+.2f ms, K thấp khi nghỉ tối đa %d, nhiễu trước/sau tối đa %d/%d, heap trung vị %.0f KB' % (
                name, len(st), statistics.median(s[0] for s in st), statistics.median(s[1] for s in st), max(s[2] for s in st),
                max(s[3] for s in st), max(s[4] for s in st), statistics.median(s[5] for s in st)))
        print()
        summ('thành công', ok_stats)
        summ('thất bại', bad_stats)


if __name__ == '__main__':
    main()
