// chartdraw.js - vẽ các chuỗi theo thời gian lên canvas; dùng chung cho biểu đồ trực tiếp và phiên đã lưu.
export const COLORS = ['#2f6fed', '#e8590c', '#12996a', '#9c36b5', '#d6336c'];
const PAD = { l: 6, r: 6, t: 10, b: 22 };
const css = (n) => getComputedStyle(document.documentElement).getPropertyValue(n).trim();

// Thời điểm ứng với vị trí con trỏ trên canvas.
export function timeAt(canvas, clientX, t0, t1) {
  const r = canvas.getBoundingClientRect();
  const f = (clientX - r.left - PAD.l) / (r.width - PAD.l - PAD.r);
  return t0 + Math.max(0, Math.min(1, f)) * (t1 - t0);
}

// Nhiều điểm hơn số cột màn hình thì mỗi cột giữ điểm thấp nhất và cao nhất, để không mất đỉnh.
export function decimate(pts, columns) {
  if (!pts.length || pts.length <= columns * 2) return pts;
  const t0 = pts[0][0], span = (pts[pts.length - 1][0] - t0) || 1, out = [];
  let col = -1, lo = null, hi = null;
  const push = () => { if (!lo) return; if (lo === hi) out.push(lo); else if (lo[0] < hi[0]) out.push(lo, hi); else out.push(hi, lo); };
  for (const p of pts) {
    const c = Math.min(columns - 1, Math.floor((p[0] - t0) / span * columns));
    if (c !== col) { push(); col = c; lo = hi = p; } else { if (p[1] < lo[1]) lo = p; if (p[1] > hi[1]) hi = p; }
  }
  push();
  return out;
}

export function drawSeries(canvas, { series, t0, t1, cursor = null, labels }) {
  const g = canvas.getContext('2d');
  const dpr = window.devicePixelRatio || 1, W = canvas.clientWidth, H = canvas.clientHeight;
  if (!W || !H) return;
  if (canvas.width !== Math.round(W * dpr) || canvas.height !== Math.round(H * dpr)) { canvas.width = Math.round(W * dpr); canvas.height = Math.round(H * dpr); }
  g.setTransform(dpr, 0, 0, dpr, 0, 0); g.clearRect(0, 0, W, H);
  const pw = W - PAD.l - PAD.r, ph = H - PAD.t - PAD.b, span = (t1 - t0) || 1;
  g.strokeStyle = css('--line'); g.fillStyle = css('--dim'); g.lineWidth = 1; g.font = '600 11px system-ui';
  for (let i = 0; i <= 4; i++) { const y = Math.round(PAD.t + ph * i / 4) + .5; g.beginPath(); g.moveTo(PAD.l, y); g.lineTo(W - PAD.r, y); g.stroke(); }
  labels.forEach((text, i) => {
    g.textAlign = i === 0 ? 'left' : i === labels.length - 1 ? 'right' : 'center';
    g.fillText(text, PAD.l + pw * i / (labels.length - 1), H - 7);
  });
  // Đứt quãng dài hơn 1,5 giây (hoặc vài cột khi đã gộp) thì không nối.
  const gap = Math.max(1.5, span / pw * 3);
  for (const s of series) {
    const vis = s.points.filter((p) => p[0] >= t0 - 1 && p[0] <= t1 + 1);
    if (!vis.length) continue;
    const pts = decimate(vis, Math.round(pw)).map(([t, v]) => [PAD.l + (t - t0) / span * pw, PAD.t + ph * (1 - Math.max(0, Math.min(1, (v - s.min) / (s.max - s.min)))), t]);
    const path = new Path2D();
    pts.forEach(([x, y, t], i) => { if (!i || t - pts[i - 1][2] > gap) path.moveTo(x, y); else path.lineTo(x, y); });
    g.save(); g.beginPath(); g.rect(PAD.l, 0, pw, H); g.clip();
    if (series.length === 1) {
      const area = new Path2D(path); area.lineTo(pts[pts.length - 1][0], PAD.t + ph); area.lineTo(pts[0][0], PAD.t + ph); area.closePath();
      g.globalAlpha = .12; g.fillStyle = s.color; g.fill(area); g.globalAlpha = 1;
    }
    g.strokeStyle = s.color; g.lineWidth = 2.2; g.lineJoin = 'round'; g.lineCap = 'round'; g.stroke(path);
    g.restore();
  }
  if (cursor != null && cursor >= t0 && cursor <= t1) {
    const x = PAD.l + (cursor - t0) / span * pw;
    g.strokeStyle = css('--muted'); g.lineWidth = 1; g.setLineDash([4, 4]); g.beginPath(); g.moveTo(x, PAD.t); g.lineTo(x, PAD.t + ph); g.stroke(); g.setLineDash([]);
  }
}
