"""Minh hoạ xe tay ga kiểu Honda Vision (nhìn ngang, đầu xe hướng phải) vẽ bằng SVG rồi render bằng cairosvg.

Đây là hình tự vẽ theo tỉ lệ thật (chiều dài ~1.92 m, trục cơ sở ~1.27 m, bánh trước 16", bánh sau 14"),
KHÔNG phải ảnh chụp và không sao chép ảnh của Honda. Muốn dùng ảnh/hình của riêng bạn:
    python3 gen_ui_assets.py --vision-png xe.png
"""
import io
import math

import cairosvg
from PIL import Image

W, H = 640, 400
GROUND = 372
RW = (112, 285, 87)    # bánh sau: tâm x, tâm y, bán kính lốp
FW = (536, 280, 92)    # bánh trước


def _wheel(cx, cy, r, front):
    s = []
    s.append(f'<circle cx="{cx}" cy="{cy}" r="{r}" fill="#17191c" stroke="#555b63" stroke-width="2.5"/>')
    s.append(f'<path d="M{cx-r+6},{cy-18} A{r-6},{r-6} 0 0 1 {cx-18},{cy-r+6}" fill="none" stroke="#7a818a" '
             f'stroke-width="3" stroke-linecap="round" opacity="0.8"/>')
    s.append(f'<circle cx="{cx}" cy="{cy}" r="{r-4}" fill="none" stroke="#2b2f34" stroke-width="2.5"/>')
    s.append(f'<circle cx="{cx}" cy="{cy}" r="{r-13}" fill="none" stroke="#1d2024" stroke-width="2"/>')
    rim = r - 24
    s.append(f'<circle cx="{cx}" cy="{cy}" r="{rim}" fill="url(#rim)"/>')
    s.append(f'<circle cx="{cx}" cy="{cy}" r="{rim-7}" fill="#17191c"/>')
    # 5 chấu
    for i in range(5):
        a = math.radians(-90 + i * 72 + (14 if front else 30))
        x1, y1 = cx + 11 * math.cos(a), cy + 11 * math.sin(a)
        x2, y2 = cx + (rim - 4) * math.cos(a), cy + (rim - 4) * math.sin(a)
        s.append(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="#565c64" '
                 f'stroke-width="11" stroke-linecap="round"/>')
        s.append(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="#7b828a" '
                 f'stroke-width="3" stroke-linecap="round"/>')
    if front:
        s.append(f'<circle cx="{cx}" cy="{cy}" r="38" fill="#9ea5ad" stroke="#5c636b" stroke-width="2"/>')
        s.append(f'<circle cx="{cx}" cy="{cy}" r="24" fill="#2a2d31"/>')
        for i in range(12):
            a = math.radians(i * 30)
            s.append(f'<circle cx="{cx + 31*math.cos(a):.1f}" cy="{cy + 31*math.sin(a):.1f}" r="2.6" fill="#33373c"/>')
        # càng phanh
        s.append(f'<path d="M{cx+22},{cy-34} q18,-4 30,10 l-6,22 q-14,-12 -30,-4 z" fill="#111315" stroke="#3a3e44"/>')
    s.append(f'<circle cx="{cx}" cy="{cy}" r="12" fill="url(#hub)"/>')
    return "\n".join(s)


def build_svg(body="#f1f3f5", body_dark="#c9cdd2", accent="#d4202e"):
    rcx, rcy, rr = RW
    fcx, fcy, fr = FW
    defs = f"""
<defs>
  <linearGradient id="white" x1="0" y1="0" x2="0" y2="1">
    <stop offset="0" stop-color="#ffffff"/><stop offset="0.55" stop-color="{body}"/>
    <stop offset="1" stop-color="{body_dark}"/>
  </linearGradient>
  <linearGradient id="whiteShade" x1="0" y1="0" x2="1" y2="0">
    <stop offset="0" stop-color="{body_dark}"/><stop offset="0.5" stop-color="{body}"/>
    <stop offset="1" stop-color="#ffffff"/>
  </linearGradient>
  <linearGradient id="seat" x1="0" y1="0" x2="0" y2="1">
    <stop offset="0" stop-color="#4a4e55"/><stop offset="0.25" stop-color="#25282c"/>
    <stop offset="1" stop-color="#101214"/>
  </linearGradient>
  <linearGradient id="dark" x1="0" y1="0" x2="0" y2="1">
    <stop offset="0" stop-color="#3a3e44"/><stop offset="1" stop-color="#16181b"/>
  </linearGradient>
  <linearGradient id="metal" x1="0" y1="0" x2="0" y2="1">
    <stop offset="0" stop-color="#e2e6ea"/><stop offset="0.5" stop-color="#9aa1a9"/>
    <stop offset="1" stop-color="#5a6068"/>
  </linearGradient>
  <linearGradient id="engine" x1="0" y1="0" x2="1" y2="1">
    <stop offset="0" stop-color="#b6bcc3"/><stop offset="1" stop-color="#4f555c"/>
  </linearGradient>
  <linearGradient id="lens" x1="0" y1="0" x2="1" y2="1">
    <stop offset="0" stop-color="#f6fbff"/><stop offset="0.5" stop-color="#b9d3e6"/>
    <stop offset="1" stop-color="#5d7b92"/>
  </linearGradient>
  <linearGradient id="rim" x1="0" y1="0" x2="1" y2="1">
    <stop offset="0" stop-color="#6d747c"/><stop offset="1" stop-color="#2b2f34"/>
  </linearGradient>
  <radialGradient id="hub"><stop offset="0" stop-color="#d9dde1"/><stop offset="1" stop-color="#6b7279"/></radialGradient>
  <radialGradient id="shadow"><stop offset="0" stop-color="#000" stop-opacity="0.55"/>
    <stop offset="1" stop-color="#000" stop-opacity="0"/></radialGradient>
</defs>"""
    p = []
    # bóng đổ dưới đất
    p.append('<ellipse cx="325" cy="376" rx="300" ry="13" fill="url(#shadow)"/>')

    # chân chống
    p.append('<path d="M262,330 L276,372 L306,372 L306,366 L286,366 L280,330 Z" fill="#1b1d20"/>')

    # lốp + vành
    p.append(_wheel(rcx, rcy, rr, False))
    p.append(_wheel(fcx, fcy, fr, True))

    # giảm xóc sau (lò xo đen, nhìn thấy dưới tấm hông)
    p.append('<path d="M152,196 L172,300" stroke="#101113" stroke-width="12" stroke-linecap="round"/>')
    p.append('<path d="M153,206 L171,292" stroke="#454a51" stroke-width="3.2" stroke-linecap="round" '
             'stroke-dasharray="3 5"/>')

    # gầm xe (đen) + lốc máy + nắp CVT
    p.append('<path d="M118,206 L336,296 L346,336 L190,344 Q150,340 140,300 Z" fill="url(#dark)"/>')
    p.append('<path d="M176,270 Q182,252 222,254 L318,268 Q340,274 336,302 L324,334 Q300,348 252,346 '
             'L202,342 Q166,336 166,304 Z" fill="url(#engine)" stroke="#2d3136" stroke-width="2"/>')
    p.append('<ellipse cx="238" cy="304" rx="40" ry="30" fill="none" stroke="#5d646c" stroke-width="3"/>')
    p.append('<ellipse cx="238" cy="304" rx="26" ry="19" fill="#7e858d" opacity="0.5"/>')
    p.append('<path d="M190,268 L318,272" stroke="#e8ecef" stroke-width="2.4" opacity="0.7"/>')

    # ống xả (đen, ốp chắn nhiệt bạc)
    p.append('<path d="M92,324 Q100,304 146,300 L314,310 Q336,314 334,330 Q330,346 298,346 L140,344 '
             'Q100,344 92,324 Z" fill="url(#dark)" stroke="#0a0b0c" stroke-width="2"/>')
    p.append('<path d="M150,309 L304,316" stroke="#8a929a" stroke-width="3.4" stroke-linecap="round"/>')
    p.append('<path d="M104,330 q-20,4 -32,20" stroke="#17191c" stroke-width="10" fill="none" stroke-linecap="round"/>')

    # phuộc trước
    p.append('<line x1="468" y1="106" x2="508" y2="198" stroke="#1d2024" stroke-width="14" stroke-linecap="round"/>')
    p.append(f'<line x1="508" y1="198" x2="{fcx}" y2="{fcy}" stroke="url(#metal)" stroke-width="12" stroke-linecap="round"/>')
    p.append(f'<line x1="522" y1="240" x2="{fcx-2}" y2="{fcy-4}" stroke="#15171a" stroke-width="4" opacity="0.5"/>')

    # chắn bùn sau (trắng, ôm cung bánh)
    p.append('<path d="M40,196 Q44,150 90,146 Q150,146 176,196 L164,200 Q140,168 96,170 Q64,172 58,198 Z" '
             'fill="url(#white)" stroke="#9aa0a6" stroke-width="1.4"/>')

    # tấm hông trắng – hình nêm dưới yên, rộng dần về phía sàn
    p.append('<path d="M60,172 L336,186 L352,302 Q300,284 250,256 Q180,214 106,208 Q74,206 60,194 Z" '
             'fill="url(#white)" stroke="#9aa0a6" stroke-width="1.6"/>')
    p.append('<path d="M110,196 Q210,200 296,216" fill="none" stroke="#b4b9bf" stroke-width="2"/>')
    p.append(f'<path d="M126,214 Q200,222 262,244" fill="none" stroke="{accent}" stroke-width="3.4" '
             f'stroke-linecap="round"/>')
    p.append('<path d="M336,186 L352,302" stroke="#8e949b" stroke-width="2.2" opacity="0.8"/>')

    # tay dắt sau (bạc) + đuôi + đèn hậu
    p.append('<path d="M30,126 L150,122" stroke="#c9cfd5" stroke-width="7" stroke-linecap="round"/>')
    p.append('<path d="M30,126 L150,122" stroke="#6b727a" stroke-width="2" stroke-linecap="round"/>')
    p.append('<path d="M30,150 Q26,128 52,122 L70,160 L52,176 Q36,170 30,150 Z" fill="url(#white)" stroke="#9aa0a6" stroke-width="1.4"/>')
    p.append(f'<path d="M20,134 Q12,142 16,160 L34,156 Q32,144 38,136 Z" fill="{accent}" stroke="#8c1a24" stroke-width="1.5"/>')
    p.append('<path d="M23,139 L33,137" stroke="#ffb0b0" stroke-width="2.4" stroke-linecap="round"/>')

    # yên xe (mỏng, đuôi cong lên)
    p.append('<path d="M338,184 Q342,166 322,160 Q250,146 190,146 Q130,142 92,126 Q64,120 56,134 '
             'Q54,152 72,164 Q96,176 140,178 L320,194 Q336,194 338,184 Z" fill="url(#seat)" '
             'stroke="#0a0b0c" stroke-width="1.5"/>')
    p.append('<path d="M96,134 Q150,150 214,152 L312,166" fill="none" stroke="#6a6f77" stroke-width="2.4" opacity="0.85"/>')

    # sàn để chân + viền sườn
    p.append('<path d="M350,300 L432,292 Q440,300 436,312 L356,320 Z" fill="url(#dark)" stroke="#0a0b0c"/>')
    for k in range(6):
        x = 362 + k * 12
        p.append(f'<line x1="{x}" y1="316" x2="{x+7}" y2="298" stroke="#555a61" stroke-width="2"/>')
    p.append('<path d="M344,316 L444,304 Q456,312 450,328 L348,340 Q340,328 344,316 Z" fill="url(#white)" '
             'stroke="#9aa0a6" stroke-width="1.6"/>')

    # chắn bùn trước
    p.append(f'<path d="M{fcx-88},{fcy-46} A{fr+8},{fr+8} 0 0 1 {fcx+84},{fcy-58} L{fcx+78},{fcy-42} '
             f'A{fr-2},{fr-2} 0 0 0 {fcx-76},{fcy-38} Z" fill="url(#white)" stroke="#9aa0a6" stroke-width="1.6"/>')

    # yếm trước: dải trắng mảnh, cong
    p.append('<path d="M452,98 L522,92 Q550,100 553,132 Q553,168 541,200 Q522,232 492,254 '
             'Q472,282 450,310 L424,308 Q432,252 438,200 Q444,150 452,98 Z" fill="url(#white)" '
             'stroke="#9aa0a6" stroke-width="1.6"/>')
    p.append('<path d="M446,130 Q440,200 432,262" fill="none" stroke="#8e949b" stroke-width="3" opacity="0.7"/>')
    p.append('<path d="M458,120 Q454,190 446,250" fill="none" stroke="#ffffff" stroke-width="2.2" opacity="0.8"/>')
    p.append(f'<path d="M534,180 Q518,216 490,240" fill="none" stroke="{accent}" stroke-width="3.4" stroke-linecap="round"/>')

    # đèn pha
    p.append('<path d="M518,108 Q550,114 556,138 Q557,154 548,160 L522,144 Z" fill="#1a1c1f" stroke="#0a0b0c" stroke-width="1.5"/>')
    p.append('<path d="M524,116 Q547,121 551,138 Q552,149 546,153 L528,142 Z" fill="url(#lens)"/>')
    p.append('<path d="M531,124 Q542,128 546,136" fill="none" stroke="#ffffff" stroke-width="2.6" stroke-linecap="round"/>')

    # đầu xe: cụm đồng hồ + ghi đông + gương
    p.append('<path d="M446,96 Q446,58 482,52 Q520,50 528,86 L526,100 Z" fill="url(#dark)" stroke="#0a0b0c" stroke-width="1.5"/>')
    p.append('<path d="M458,82 Q472,64 502,62" fill="none" stroke="#7a8088" stroke-width="2.6" stroke-linecap="round"/>')
    p.append('<circle cx="524" cy="92" r="11" fill="#141618" stroke="#4b5057" stroke-width="2"/>')
    p.append('<circle cx="524" cy="92" r="5" fill="#2c3036"/>')
    p.append('<line x1="478" y1="56" x2="470" y2="18" stroke="#1d2024" stroke-width="5" stroke-linecap="round"/>')
    p.append('<ellipse cx="466" cy="10" rx="13" ry="10" transform="rotate(-16 466 10)" fill="#1c1e21" '
             'stroke="#5b6168" stroke-width="2.4"/>')
    p.append('<ellipse cx="463" cy="9" rx="8" ry="5.5" transform="rotate(-16 463 9)" fill="#6e7882" opacity="0.7"/>')

    svg = (f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">'
           f'{defs}<g>{"".join(p)}</g></svg>')
    return svg


def render(width, height=None, scale=1, **kw):
    """Trả về ảnh RGBA đã cắt sát và thu về đúng width (giữ tỉ lệ)."""
    svg = build_svg(**kw)
    png = cairosvg.svg2png(bytestring=svg.encode(), output_width=W * 3, output_height=H * 3)
    im = Image.open(io.BytesIO(png)).convert("RGBA")
    bbox = im.getchannel("A").point(lambda a: 255 if a > 8 else 0).getbbox()
    im = im.crop(bbox)
    h = int(round(width * im.height / im.width)) if height is None else height
    return im.resize((width, h), Image.LANCZOS)


if __name__ == "__main__":
    import sys
    out = sys.argv[1] if len(sys.argv) > 1 else "vision_big.png"
    big = render(640)
    bg = Image.new("RGBA", big.size, (12, 13, 15, 255))
    bg.alpha_composite(big)
    bg.convert("RGB").save(out)
    small = render(124)
    bg2 = Image.new("RGBA", small.size, (12, 13, 15, 255))
    bg2.alpha_composite(small)
    bg2.convert("RGB").resize((small.width * 4, small.height * 4), Image.NEAREST).save(out.replace(".png", "_x4.png"))
    print(big.size, small.size)
