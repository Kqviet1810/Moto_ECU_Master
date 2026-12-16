// latency.js - số đo đường truyền: độ trễ dữ liệu, nhịp cập nhật, độ rung, dung lượng.
const pct = (sorted, p) => sorted.length ? sorted[Math.min(sorted.length - 1, Math.floor(p * sorted.length))] : null;

export class LatencyMeter {
  constructor(window = 200) { this.cap = window; this.reset(); }
  reset() { this.rtt = []; this.delay = []; this.gap = []; this.q = []; this.bytes = []; this.offset = null; this._best = Infinity; this._last = null; }
  _push(a, v) { a.push(v); if (a.length > this.cap) a.shift(); }

  // Một lượt ping: t0 gửi, t1 nhận (đồng hồ trang), dts là đồng hồ thiết bị lúc trả lời.
  pong(t0, t1, dts) {
    const r = t1 - t0;
    this._push(this.rtt, r);
    // Lượt nhanh nhất cho ước lượng lệch đồng hồ đáng tin nhất.
    if (typeof dts === 'number' && r <= this._best) { this._best = r; this.offset = dts - (t0 + t1) / 2; }
    this._best += 0.05;   // cho phép ước lượng mới thay thế dần (đồng hồ trôi)
  }
  // Một khung số liệu nhận lúc t (đồng hồ trang).
  frame(t, msg, bytes) {
    if (this._last != null) this._push(this.gap, t - this._last);
    this._last = t;
    this._push(this.q, msg.q || 0);
    if (bytes) this._push(this.bytes, bytes);
    // Từ lúc thiết bị có số mới tới lúc trang nhận được = chờ trong thiết bị + đường truyền.
    if (this.offset != null) this._push(this.delay, Math.max(0, t - (msg.ts - this.offset)) + (msg.q || 0));
  }

  summary() {
    const s = (a) => [...a].sort((x, y) => x - y);
    const rtt = s(this.rtt), delay = s(this.delay), gap = s(this.gap);
    const mean = gap.length ? gap.reduce((a, b) => a + b, 0) / gap.length : null;
    const frame = this.bytes.length ? this.bytes.reduce((a, b) => a + b, 0) / this.bytes.length : null;
    return {
      rtt: pct(rtt, 0.5), rtt95: pct(rtt, 0.95), rttMin: rtt[0] ?? null,
      delay: pct(delay, 0.5), delay95: pct(delay, 0.95),
      hz: mean ? 1000 / mean : null,
      jitter: mean != null ? Math.sqrt(gap.reduce((a, b) => a + (b - mean) ** 2, 0) / gap.length) : null,
      frame, frames: this.gap.length,
    };
  }
}
