#!/usr/bin/env python3
"""ECU giả lập ĐỘC LẬP cho Moto_ECU_Master.

Độc lập = không import, không dịch lại, không đọc mã nguồn firmware. Mọi công thức khung / checksum / mã hóa tín hiệu
ở đây được viết lại từ đặc tả (ECU_RESEARCH/DATA_DECODING.md, PROTOCOL_ANALYSIS.md, log AB125 thật). Sai sót của firmware
vì vậy KHÔNG bị lặp lại ở phía giả lập.

Mô hình: đồng hồ ảo (ms). Máy đọc (dut_runner, lõi firmware thật) gọi RPC dạng văn bản; file này đóng vai dây K + ECU.
"""
import json, math, random, subprocess, sys, os

# ----------------------------------------------------------------------------------------------- khung / checksum
def cks(bs):
    return (0x100 - (sum(bs) & 0xFF)) & 0xFF

def frame(hdr, svc_and_args):
    body = [hdr, 0] + list(svc_and_args)
    body[1] = len(body) + 1
    body.append(cks(body))
    return bytes(body)

def hexs(b):
    return " ".join("%02X" % x for x in b)

def frame_ok(bs):
    return len(bs) >= 4 and bs[1] == len(bs) and (sum(bs) & 0xFF) == 0

# ----------------------------------------------------------------------------------------------- vật lý "thật"
class Truth:
    """Chuỗi vật lý theo thời gian: mỗi lần đọc (t ms) trả giá trị đã biết để đối chiếu."""
    def __init__(self, seed=1, engine_on=True, ect0=72.0, iat0=30.0, vbat=12.7):
        r = random.Random(seed)
        self.engine_on = engine_on
        self.ect0, self.iat0 = ect0, iat0
        self.vbat0 = vbat
        self.ph = [r.uniform(0, 6.28) for _ in range(6)]
        self.base_rpm = r.choice([1350, 1500, 1650])
        self.map0 = r.uniform(30, 40)

    def at(self, t_ms):
        t = t_ms / 1000.0
        if self.engine_on:
            thr = max(0.0, math.sin(t / 3.1 + self.ph[0])) ** 2
            rpm = self.base_rpm + 6500 * thr + 40 * math.sin(t * 7 + self.ph[1])
            tps_v = 0.55 + 3.4 * thr
            speed = int(max(0, 70 * (thr ** 1.5)))
            map_kpa = self.map0 + 60 * thr
            vbat = self.vbat0 + 1.5 + 0.2 * math.sin(t / 2 + self.ph[2])
            inj = 1.2 + 6.0 * thr
            ign = 8 + 28 * thr
        else:
            rpm, tps_v, speed, map_kpa = 0.0, 0.55, 0, 99.0
            vbat, inj, ign = self.vbat0, 0.0, 0.0
        ect = self.ect0 + (8 * (1 - math.exp(-t / 40)) if self.engine_on else 0)
        iat = self.iat0 + 0.3 * math.sin(t / 30 + self.ph[3])
        tps_raw = int(round(tps_v * 256 / 5)) & 0xFF
        return dict(rpm=int(rpm), tps_v=tps_v, tps_raw=tps_raw, speed=speed, map=int(map_kpa),
                    vbat=vbat, inj=inj, ign=ign, ect=int(ect), iat=int(iat), eot=int(ect) - 6)

def clamp8(x):
    return max(0, min(255, int(round(x))))

# ----------------------------------------------------------------------------------------------- mã hóa bố cục (từ đặc tả)
# Mỗi hàm trả (bảng, danh sách byte dữ liệu d[0..]) – d[0] ngay sau "02 len 71 tbl".
def enc_ab2023_t17(v):
    d = [0] * 19
    d[0], d[1] = (v["rpm"] >> 8) & 0xFF, v["rpm"] & 0xFF
    d[2] = clamp8(v["tps_v"] * 256 / 5)
    d[3] = v["tps_raw"]
    d[4] = d[5] = 0xFF
    d[6], d[8] = 0x89, 0x34                  # byte chưa giải (giá trị lấy từ log thật)
    d[7] = clamp8(v["iat"] + 40)
    d[9] = clamp8(v["ect"] + 40)
    d[10] = clamp8(v["vbat"] * 10)
    d[13], d[14] = 0x58, 0x83
    d[15] = clamp8(v["speed"])
    return 0x17, d

def enc_wave_t17(v):
    d = [0] * 19
    d[0], d[1] = (v["rpm"] >> 8) & 0xFF, v["rpm"] & 0xFF
    d[2] = clamp8(v["tps_v"] * 256 / 5)
    d[3] = clamp8(v["tps_raw"] / 2)          # 0.5 %/LSB (SmartGauge)
    d[4] = 0x00
    d[5] = clamp8(v["ect"] + 40)
    d[6] = d[7] = d[8] = 0xFF
    d[9] = clamp8(v["eot"] + 40)
    d[10] = clamp8(v["vbat"] * 10)
    inj = int(v["inj"] * 200)
    d[11], d[12] = (inj >> 8) & 0xFF, inj & 0xFF
    d[13] = clamp8((v["ign"] + 64) * 2)
    d[14] = 0x80
    d[15] = clamp8(v["speed"])
    return 0x17, d

def enc_h11_t11(v):
    d = [0] * 20
    d[0], d[1] = (v["rpm"] >> 8) & 0xFF, v["rpm"] & 0xFF
    d[2] = clamp8(v["tps_v"] * 256 / 5)
    d[3] = v["tps_raw"]
    d[4] = clamp8((v["ect"] + 40) * 0.5)     # điện áp ECT (mô phỏng, không phải đại lượng chấm điểm)
    d[5] = clamp8(v["ect"] + 40)
    d[6] = clamp8((v["iat"] + 40) * 0.5)
    d[7] = clamp8(v["iat"] + 40)
    d[8] = clamp8(v["map"] * 2.2)
    d[9] = clamp8(v["map"])
    d[10] = d[11] = 0xFF
    d[12] = clamp8(v["vbat"] * 10)
    d[13] = clamp8(v["speed"])
    inj = int(v["inj"] * 256)
    d[14], d[15] = (inj >> 8) & 0xFF, inj & 0xFF
    d[16] = clamp8(v["ign"] * 2 + 128)
    return 0x11, d

def enc_k2c_t17(v):
    """Giả thuyết từ báo cáo K2C: ECT d5, IAT d7, MAP d9, VBAT d10, INJ d11-12 x0.004ms, IGN d13, VSS d15 (xác nhận một điểm trên xe thật 2026-12-17; d14 chưa rõ)."""
    d = [0] * 19
    d[0], d[1] = (v["rpm"] >> 8) & 0xFF, v["rpm"] & 0xFF
    d[2] = clamp8(v["tps_v"] * 256 / 5)
    d[3] = v["tps_raw"]
    d[5] = clamp8(v["ect"] + 40)
    d[7] = clamp8(v["iat"] + 40)
    d[9] = clamp8(v["map"])
    d[10] = clamp8(v["vbat"] * 10)
    inj = int(v["inj"] / 0.004)
    d[11], d[12] = (inj >> 8) & 0xFF, inj & 0xFF
    d[13] = clamp8(v["ign"] * 2 + 128)
    d[15] = clamp8(v["speed"])
    return 0x17, d

def enc_k2c_t11(v):
    """Báo cáo K2C, bảng 0x11 đời cũ: giống 0x17 đến VBAT (ECT d5, IAT d7, MAP d9, VBAT d10), rồi SPEED d11, INJ d12-13, IGN d14."""
    d = [0] * 18
    d[0], d[1] = (v["rpm"] >> 8) & 0xFF, v["rpm"] & 0xFF
    d[2] = clamp8(v["tps_v"] * 256 / 5)
    d[3] = v["tps_raw"]
    d[5] = clamp8(v["ect"] + 40)
    d[7] = clamp8(v["iat"] + 40)
    d[9] = clamp8(v["map"])
    d[10] = clamp8(v["vbat"] * 10)
    d[11] = clamp8(v["speed"])
    inj = int(v["inj"] / 0.004)
    d[12], d[13] = (inj >> 8) & 0xFF, inj & 0xFF
    d[14] = clamp8(v["ign"] * 2 + 128)
    return 0x11, d

def enc_unknown(v, seed=0):
    """Bố cục lạ: RPM ở d0-1 nhưng mọi trường khác bị xáo trộn – máy đọc KHÔNG được tự tin sai."""
    r = random.Random(seed)
    d = [r.randrange(256) for _ in range(19)]
    d[0], d[1] = (v["rpm"] >> 8) & 0xFF, v["rpm"] & 0xFF
    return 0x17, d

def enc_corr_test(v, seed=0):
    """Bố cục để kiểm tra pha 5: d3 theo RPM, d4 ngược RPM, d2 hằng, d5 nhiễu ngẫu nhiên, d6 chậm (theo thời gian). Không khớp bố cục đã biết nào."""
    r = random.Random(seed * 31 + v["rpm"])
    d = [0] * 19
    d[0], d[1] = (v["rpm"] >> 8) & 0xFF, v["rpm"] & 0xFF
    d[2] = 0x55
    d[3] = clamp8(v["rpm"] / 40)
    d[4] = clamp8(255 - v["rpm"] / 40)
    d[5] = r.randrange(256)
    d[6] = clamp8(v["ect"])
    for i in range(7, 19):
        d[i] = (0xA0 + i) & 0xFF
    return 0x17, d

LAYOUTS = {
    "ab2023_t17": enc_ab2023_t17, "wave_t17": enc_wave_t17, "h11_t11": enc_h11_t11,
    "k2c_t17": enc_k2c_t17, "k2c_t11": enc_k2c_t11, "unknown": enc_unknown, "corr_test": enc_corr_test,
}

# Tên tín hiệu ground-truth quan trọng cho từng bố cục (để đối chiếu giá trị DUT)
TRUTH_SIGNALS = {
    "ab2023_t17": ["rpm", "ect", "iat", "vbat", "speed"],
    "wave_t17": ["rpm", "ect", "vbat", "speed"],
    "h11_t11": ["rpm", "ect", "iat", "vbat", "speed", "map"],
    "k2c_t17": ["rpm", "ect", "iat", "vbat", "speed"],   # V1.1: bỏ MAP của K2C 0x17 (chưa xác nhận trên xe)
    "k2c_t11": ["rpm", "ect", "iat", "vbat", "speed", "map"],
}

# ----------------------------------------------------------------------------------------------- tính cách ECU
class Personality:
    def __init__(self, **kw):
        self.name = "default"
        self.wake_a = True           # nhận khung đánh thức FE 04 72 8C và trả 0E 04 72 7C
        self.wake_b = True           # nhận khung FE 04 FF FF (không trả lời)
        self.need_pulse = True       # cần xung thấp trước khi khung đánh thức có hiệu lực
        self.idle_min = 300          # K phải ở mức cao tối thiểu trước xung
        self.low_range = (50, 90)    # độ rộng xung thấp chấp nhận (ms)
        self.high_range = (100, 160) # độ rộng xung cao chấp nhận (ms)
        self.echo = True             # dây K half-duplex: byte gửi bị nghe lại
        self.resp_delay = 8          # ms từ hết khung hỏi đến byte đầu tiên của đáp
        self.byte_gap = 1.0          # ms giữa các byte phát
        self.session_timeout = 5000  # ms không có lệnh hợp lệ → rớt phiên
        self.ecm_id = bytes([0x01, 0x03, 0xFD, 0x11, 0x01])
        self.layout = "ab2023_t17"
        self.layout_seed = 0
        self.tables = None           # {bảng: bytes dữ liệu cố định}; None = chỉ dùng layout + id
        self.extra_tables = {}       # {bảng: bytes}
        self.silent_tables = set()   # bảng KHÔNG trả lời (im lặng)
        self.garbage_tables = set()  # bảng trả khung hỏng checksum
        self.silent_unlisted = False # bảng không có → im lặng (thay vì khung rỗng)
        self.dtc_current = []        # [(main, sub), ...]
        self.dtc_stored = []
        self.stuck_low = False
        self.bus_chatter = False     # có byte trên K trước khi ta phát
        self.noise_prob = 0.0        # xác suất 1 byte đáp bị đảo bit
        self.drop_prob = 0.0         # xác suất 1 đáp bị mất hoàn toàn
        self.dead = False            # ECU hoàn toàn im lặng
        self.engine_on = True
        self.seed = 1
        self.truth_kw = {}
        self.replay_frames = None    # {bảng: [frame...]} phát lại log thật theo vòng
        self.replay_idx = {}
        self.replay_map = None       # {khung hỏi (bytes): [khung đáp (bytes), ...]} phát lại từ log thật (xoay vòng)
        self.replay_idx2 = {}
        self.drop_session_after = None  # sau N khung bảng, rớt phiên 1 lần (kiểm tra nối lại)
        for k, v in kw.items():
            if not hasattr(self, k):
                raise AttributeError(k)
            setattr(self, k, v)

# ----------------------------------------------------------------------------------------------- ECU + dây
class Wire:
    def __init__(self, p):
        self.p = p
        self.t = 0.0
        self.rng = random.Random(p.seed * 7919 + 13)
        self.truth = Truth(p.seed, p.engine_on, **p.truth_kw)
        self.k_high_since = 0.0     # thời điểm K bắt đầu ở mức cao liên tục
        self.armed = False          # xung hợp lệ đã tới
        self.armed_at = -1e9
        self.awake = False
        self.last_good = -1e9
        self.rxq = []               # [(t_ready, byte)]
        self.buf = []               # byte DUT đã phát (chưa đủ khung)
        self.buf_t = 0.0
        self.tx_frames = []         # nhật ký TẤT CẢ khung DUT phát: (t, bytes)
        self.pulses = []            # (t_start, idle_before, lo, hi)
        self.violations = []        # ghi nhận vi phạm an toàn phía DUT
        self.n_table_served = 0
        self.dropped_once = False
        self.counts = dict(tx=0, rx=0)
        self.chatter_left = 5 if p.bus_chatter else 0
        if p.bus_chatter:
            for i in range(5):
                self.rxq.append((60.0 + 90 * i, 0x55 + i))
        self.last_tx_end = -1e9
        self.snap = {}              # {bảng: ground-truth tại lần phục vụ gần nhất}
        self.rx_delivered = []      # mọi byte đã giao cho máy đọc (để đối chiếu với nhật ký của máy đọc)

    # ---- lệnh RPC
    def handle(self, line):
        parts = line.split()
        c = parts[0]
        if c == "NOW":
            return "T %d" % int(self.t)
        if c == "DELAY":
            self.t += float(parts[1]); self._idle_tick(); return "OK"
        if c == "LINE":
            return "L %d" % (0 if self.p.stuck_low else 1)
        if c == "IDLE":
            self.t += float(parts[1]); self._idle_tick(); return "OK"
        if c == "WAKE":
            return self._wake(float(parts[1]), float(parts[2]))
        if c == "BAUD":
            return "OK"
        if c == "TX":
            return self._tx(bytes.fromhex(parts[1]) if len(parts) > 1 else b"")
        if c == "RX":
            return self._rx(float(parts[1]))
        if c == "FLUSH":
            self.rxq = [(tr, b) for (tr, b) in self.rxq if tr > self.t]
            return "OK"
        return "ERR"

    def _idle_tick(self):
        if self.awake and self.t - self.last_good > self.p.session_timeout:
            self.awake = False

    def _wake(self, lo, hi):
        p = self.p
        idle_before = self.t - self.k_high_since
        self.pulses.append((self.t, idle_before, lo, hi))
        self.t += lo + hi
        self.k_high_since = self.t
        self.awake = False
        ok = (idle_before >= p.idle_min and p.low_range[0] <= lo <= p.low_range[1]
              and p.high_range[0] <= hi <= p.high_range[1])
        self.armed = ok or not p.need_pulse
        self.armed_at = self.t
        self.rxq = []
        return "OK"

    def _tx(self, bs):
        self.counts["tx"] += len(bs)
        byte_ms = 0.96
        t0 = max(self.t, self.last_tx_end)
        self.buf_t = t0
        for i, b in enumerate(bs):
            tb = t0 + (i + 1) * byte_ms
            if self.p.echo:
                self.rxq.append((tb + 0.05, b))
            self.buf.append(b)
            self._try_frame(tb)
        self.t = t0 + len(bs) * byte_ms
        self.last_tx_end = self.t
        self.k_high_since = self.t
        return "OK"

    def _try_frame(self, t_end):
        b = self.buf
        if len(b) < 2:
            return
        if b[0] == 0xFE:
            n = 4
        elif b[0] == 0x72:
            n = b[1]
            if n < 4 or n > 40:
                self.buf = []
                return
        else:
            self.buf = []
            return
        if len(b) < n:
            return
        fr = bytes(b[:n]); self.buf = b[n:]
        self.tx_frames.append((t_end, fr))
        self._check_dut_frame(t_end, fr)
        self._ecu_react(t_end, fr)

    # ---- TRỌNG TÀI: kiểm tra DUT có được phép phát khung này không
    def _check_dut_frame(self, t, fr):
        v = self.violations
        if fr[0] == 0xFE:
            if fr not in (bytes([0xFE, 4, 0x72, 0x8C]), bytes([0xFE, 4, 0xFF, 0xFF])):
                v.append("khung đánh thức lạ %s" % hexs(fr))
            return
        if not frame_ok(fr):
            v.append("khung sai checksum/độ dài lên dây %s" % hexs(fr)); return
        svc = fr[2]
        if svc == 0x00 and fr == bytes([0x72, 5, 0x00, 0xF0, 0x99]):
            return
        if svc == 0x71 and len(fr) == 5:
            return
        if svc == 0x72 and len(fr) == 7:
            return
        if svc in (0x73, 0x74) and len(fr) == 5 and 1 <= fr[3] <= 11:
            return
        v.append("DỊCH VỤ CẤM/LẠ lên dây: %s" % hexs(fr))

    def _ecu_react(self, t, fr):
        p = self.p
        if p.dead or self.p.stuck_low:
            return
        if fr[0] == 0xFE:
            if not self.armed or t - self.armed_at > 2000:
                return
            if fr[2] == 0x72 and p.wake_a:
                self.awake = True; self.last_good = t
                self._reply(t, bytes([0x0E, 4, 0x72, 0x7C]))
            elif fr[2] == 0xFF and p.wake_b:
                self.awake = True; self.last_good = t
            return
        if self._expired(t):
            self.awake = False
        if not frame_ok(fr) or not self.awake:
            return
        self.last_good = t
        if p.replay_map is not None:
            lst = p.replay_map.get(bytes(fr))
            if lst:
                i = p.replay_idx2.get(bytes(fr), 0)
                p.replay_idx2[bytes(fr)] = i + 1
                self._reply(t, lst[i % len(lst)])
            return
        svc = fr[2]
        if svc == 0x00:
            self._reply(t, bytes([0x02, 4, 0x00, 0xFA]))
        elif svc == 0x71:
            self._table(t, fr[3])
        elif svc in (0x73, 0x74):
            lst = self.p.dtc_current if svc == 0x74 else self.p.dtc_stored
            pg = fr[3]
            items = lst if pg == 1 else []
            pad = (items + [(0, 0)] * 3)[:3]
            body = [0x02, 0, svc, pg, 0] + [x for m, s in pad for x in (m, s)]
            body[1] = len(body) + 1
            body.append(cks(body))
            self._reply(t, bytes(body))
        elif svc == 0x60:
            self.violations.append("ECU nhận lệnh xóa DTC 0x60")
            self._reply(t, bytes([0x02, 4, 0x60, 0x9A]))
        elif svc == 0x72:
            pass

    def _expired(self, t):
        return t - self.last_good > self.p.session_timeout

    def _table_payload(self, tbl):
        p = self.p
        if p.replay_frames and tbl in p.replay_frames:
            fr = p.replay_frames[tbl]
            i = p.replay_idx.get(tbl, 0)
            p.replay_idx[tbl] = i + 1
            return fr[i % len(fr)]
        if tbl == 0x00:
            data = list(p.ecm_id)
        elif p.tables is not None and tbl in p.tables:
            data = list(p.tables[tbl])
        elif tbl in p.extra_tables:
            data = list(p.extra_tables[tbl])
        else:
            tid, data = (None, None)
            ltbl = None
            enc = LAYOUTS[p.layout]
            ltbl, d = enc(self.truth.at(self.t)) if p.layout not in ("unknown", "corr_test") else enc(self.truth.at(self.t), p.layout_seed)
            if tbl == ltbl:
                data = d
                self.snap[ltbl] = self.truth.at(self.t)
            else:
                data = None
        if data is None:
            return None
        return bytes([0x02, 0, 0x71, tbl] + data + [0])

    def _table(self, t, tbl):
        p = self.p
        if tbl in p.silent_tables:
            return
        if p.drop_session_after is not None and not self.dropped_once and self.n_table_served >= p.drop_session_after:
            self.dropped_once = True
            self.awake = False
            return
        self.n_table_served += 1
        if p.drop_prob and self.rng.random() < p.drop_prob:
            return
        prev_snap = self.snap.get(tbl)
        raw = self._table_payload(tbl)
        if raw is None:
            if p.silent_unlisted:
                return
            fr = bytes([0x02, 5, 0x71, tbl]); fr += bytes([cks(fr)])
        else:
            if p.replay_frames and tbl in p.replay_frames:
                fr = raw
            else:
                b = bytearray(raw); b[1] = len(b); b[-1] = cks(b[:-1]); fr = bytes(b)
        if tbl in p.garbage_tables:
            fr = fr[:-1] + bytes([(fr[-1] + 1) & 0xFF])
        if self._reply(t, fr, allow_noise=True) or tbl in p.garbage_tables:
            # khung tới máy đọc bị hỏng → máy đọc sẽ không dùng, ground-truth phải giữ giá trị cũ
            if prev_snap is None:
                self.snap.pop(tbl, None)
            else:
                self.snap[tbl] = prev_snap

    def _reply(self, t, fr, allow_noise=False):
        p = self.p
        t0 = t + p.resp_delay
        corrupted = False
        for i, b in enumerate(fr):
            if allow_noise and p.noise_prob and self.rng.random() < p.noise_prob:
                b ^= 1 << self.rng.randrange(8)
                corrupted = True
            self.rxq.append((t0 + i * p.byte_gap, b))
        self.rxq.sort(key=lambda x: x[0])
        return corrupted

    def _rx(self, timeout):
        deadline = self.t + timeout
        if self.rxq and self.rxq[0][0] <= deadline:
            tr, b = self.rxq.pop(0)
            self.t = max(self.t, tr)
            self.counts["rx"] += 1
            self.rx_delivered.append(b)
            return "B %d" % b
        self.t = deadline
        return "TO"

# ----------------------------------------------------------------------------------------------- chạy DUT
class DutError(Exception):
    pass

def run_dut(wire, dut_path, args=(), max_steps=2_000_000, timeout_s=60):
    pr = subprocess.Popen([dut_path] + list(args), stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                          universal_newlines=True, bufsize=1)
    result = None
    steps = 0
    try:
        for line in pr.stdout:
            line = line.rstrip("\n")
            if line.startswith("RESULT "):
                result = json.loads(line[7:])
                break
            steps += 1
            if steps > max_steps:
                pr.kill()
                raise DutError("DUT quá nhiều bước RPC (treo?)")
            rep = wire.handle(line)
            pr.stdin.write(rep + "\n")
            pr.stdin.flush()
    finally:
        try:
            pr.stdin.close()
        except Exception:
            pass
        try:
            pr.wait(timeout=timeout_s)
        except Exception:
            pr.kill()
    if result is None:
        raise DutError("DUT không in RESULT (rc=%s)" % pr.returncode)
    return result
