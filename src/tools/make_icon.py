#!/usr/bin/env python3
"""Draw the NRO icon (256x256 JPEG, the size the Switch's homebrew menu shows): an original picture, a neon
track in perspective with a hover machine seen from behind, the port's name and the region of the disc the
NRO runs. Nothing is taken from the game's artwork. Usage: make_icon.py USA|PAL|JPN OUT.jpg [FONT.ttf]"""
import math
import os
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

S = 4                      # supersampling factor
W = 256 * S
HORIZON = int(W * 0.50)
CX = W // 2

FONTS = (
    "/usr/share/fonts/truetype/lato/Lato-BlackItalic.ttf",
    "/usr/share/fonts/truetype/freefont/FreeSansBoldOblique.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans-BoldOblique.ttf",
)
# The band at the bottom: (band, letters) per region.
REGIONS = {
    "USA": ((204, 26, 48), (255, 255, 255)),
    "PAL": ((18, 72, 204), (255, 214, 0)),
    "JPN": ((244, 244, 244), (204, 0, 36)),
}
BAND_TOP = int(W * 0.865)


def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def gradient_sky():
    img = Image.new("RGB", (W, W))
    px = img.load()
    top, mid, low = (6, 4, 38), (74, 20, 120), (255, 96, 120)
    for y in range(HORIZON + 1):
        t = y / HORIZON
        c = lerp(top, mid, t / 0.7) if t < 0.7 else lerp(mid, low, (t - 0.7) / 0.3)
        for x in range(W):
            px[x, y] = c
    ground = (8, 4, 28)
    for y in range(HORIZON + 1, W):
        t = (y - HORIZON) / (W - HORIZON)
        c = lerp((40, 8, 70), ground, min(1.0, t * 1.6))
        for x in range(W):
            px[x, y] = c
    return img


def glow(layer, radius, strength=1.0):
    blur = layer.filter(ImageFilter.GaussianBlur(radius))
    if strength != 1.0:
        blur = blur.point(lambda v: min(255, int(v * strength)))
    return blur


def main():
    if len(sys.argv) < 3 or sys.argv[1] not in REGIONS:
        sys.exit(__doc__)
    region, out = sys.argv[1], sys.argv[2]
    font_path = sys.argv[3] if len(sys.argv) > 3 else next((f for f in FONTS if os.path.exists(f)), None)
    img = gradient_sky().convert("RGBA")

    # sun on the horizon
    sun = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    d = ImageDraw.Draw(sun)
    r = int(W * 0.17)
    for i in range(r, 0, -2):
        c = lerp((255, 70, 140), (255, 220, 120), 1 - i / r)
        d.ellipse((CX - i, HORIZON - i * 1.0, CX + i, HORIZON + i * 1.0), fill=c + (255,))
    # the ground covers the lower half of the sun
    d.rectangle((0, HORIZON, W, W), fill=(0, 0, 0, 0))
    for k in range(5):  # scan-line bars across the sun
        y = HORIZON - int(r * (0.15 + 0.17 * k))
        d.rectangle((CX - r, y, CX + r, y + int(S * (1.2 + k * 0.5))), fill=(0, 0, 0, 0))
    img = Image.alpha_composite(img, glow(sun, 6 * S, 1.2))
    img = Image.alpha_composite(img, sun)

    # distant skyline of towers
    sky = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    d = ImageDraw.Draw(sky)
    towers = [(-0.46, 0.05, 0.10), (-0.38, 0.06, 0.17), (-0.30, 0.05, 0.08), (-0.22, 0.04, 0.13),
              (0.20, 0.04, 0.12), (0.27, 0.06, 0.18), (0.36, 0.05, 0.09), (0.43, 0.06, 0.15)]
    for ox, w, h in towers:
        x0 = CX + int(ox * W)
        d.rectangle((x0, HORIZON - int(h * W), x0 + int(w * W), HORIZON), fill=(22, 6, 52, 255))
    img = Image.alpha_composite(img, sky)

    # road: a trapezoid from the horizon to the bottom edge
    half_top, half_bot = int(W * 0.018), int(W * 0.60)
    road = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    d = ImageDraw.Draw(road)
    poly = [(CX - half_top, HORIZON), (CX + half_top, HORIZON), (CX + half_bot, W), (CX - half_bot, W)]
    d.polygon(poly, fill=(16, 10, 44, 255))
    img = Image.alpha_composite(img, road)

    # perspective grid on the ground, outside the road
    grid = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    d = ImageDraw.Draw(grid)
    for i in range(-14, 15):
        x_bot = CX + int(i * W * 0.14)
        d.line((CX + int(i * W * 0.004), HORIZON, x_bot, W), fill=(200, 60, 255, 120), width=S)
    y, step = HORIZON, 1.0
    while y < W:
        d.line((0, int(y), W, int(y)), fill=(200, 60, 255, 110), width=S)
        step *= 1.32
        y += step * S * 1.6
    # hide the grid on the road itself
    mask = Image.new("L", (W, W), 255)
    ImageDraw.Draw(mask).polygon(poly, fill=0)
    grid.putalpha(ImageChops.multiply(grid.getchannel("A"), mask))
    img = Image.alpha_composite(img, grid)

    # neon edges and dashed centre line
    neon = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    d = ImageDraw.Draw(neon)
    d.line((CX - half_top, HORIZON, CX - half_bot, W), fill=(0, 238, 255, 255), width=int(2.4 * S))
    d.line((CX + half_top, HORIZON, CX + half_bot, W), fill=(255, 60, 200, 255), width=int(2.4 * S))
    t = 0.02
    while t < 1.0:
        t2 = min(1.0, t + 0.045 + 0.09 * t)
        ya, yb = HORIZON + t * (W - HORIZON), HORIZON + t2 * (W - HORIZON)
        wa, wb = max(1, int(W * 0.006 * (0.2 + t * 2.0))), max(1, int(W * 0.006 * (0.2 + t2 * 2.0)))
        d.polygon([(CX - wa, ya), (CX + wa, ya), (CX + wb, yb), (CX - wb, yb)], fill=(255, 240, 160, 255))
        t = t2 + 0.06 + 0.12 * t
    img = Image.alpha_composite(img, glow(neon, 3 * S, 1.6))
    img = Image.alpha_composite(img, neon)

    # speed streaks from the vanishing point
    streaks = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    d = ImageDraw.Draw(streaks)
    for ang, ln in ((-62, 0.40), (-48, 0.30), (-35, 0.36), (35, 0.36), (48, 0.30), (62, 0.40)):
        a = math.radians(ang)
        x0, y0 = CX + math.sin(a) * W * 0.20, HORIZON + 6 * S + (1 - math.cos(a)) * W * 0.02
        x1, y1 = CX + math.sin(a) * W * (0.20 + ln), y0 + math.cos(a) * W * ln * 0.55
        d.line((x0, y0, x1, y1), fill=(255, 255, 255, 120), width=S)
    img = Image.alpha_composite(img, streaks.filter(ImageFilter.GaussianBlur(S * 0.6)))

    # hover machine seen from behind
    mx, my = CX, int(W * 0.745)
    u = W / 256.0
    m = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    d = ImageDraw.Draw(m)

    def P(pts):
        return [(mx + x * u, my + y * u) for x, y in pts]

    # engine glow first (under the body)
    eng = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    ed = ImageDraw.Draw(eng)
    for sx in (-1, 1):
        cx_, cy_ = mx + sx * 34 * u, my + 8 * u
        ed.ellipse((cx_ - 15 * u, cy_ - 15 * u, cx_ + 15 * u, cy_ + 15 * u), fill=(0, 220, 255, 255))
    img = Image.alpha_composite(img, glow(eng, 9 * S, 1.8))
    # body: low wedge, wide at the back
    d.polygon(P([(-62, 14), (-40, -12), (-14, -26), (14, -26), (40, -12), (62, 14), (46, 24), (-46, 24)]),
              fill=(54, 58, 108, 255))
    d.polygon(P([(-40, -12), (-14, -26), (14, -26), (40, -12), (30, 2), (-30, 2)]), fill=(100, 112, 196, 255))
    d.polygon(P([(-14, -26), (14, -26), (8, -9), (-8, -9)]), fill=(150, 210, 255, 255))      # canopy
    d.polygon(P([(-62, 14), (-46, 24), (-34, 24), (-52, 8)]), fill=(255, 60, 200, 255))      # side stripe L
    d.polygon(P([(62, 14), (46, 24), (34, 24), (52, 8)]), fill=(0, 238, 255, 255))           # side stripe R
    d.polygon(P([(-6, -26), (6, -26), (4, -38), (-4, -38)]), fill=(255, 220, 80, 255))       # tail fin
    d.polygon(P([(-46, 24), (46, 24), (40, 30), (-40, 30)]), fill=(14, 14, 34, 255))         # underside
    for sx in (-1, 1):
        cx_, cy_ = mx + sx * 34 * u, my + 8 * u
        d.ellipse((cx_ - 11 * u, cy_ - 11 * u, cx_ + 11 * u, cy_ + 11 * u), fill=(20, 24, 56, 255))
        d.ellipse((cx_ - 8 * u, cy_ - 8 * u, cx_ + 8 * u, cy_ + 8 * u), fill=(120, 245, 255, 255))
        d.ellipse((cx_ - 4 * u, cy_ - 4 * u, cx_ + 4 * u, cy_ + 4 * u), fill=(255, 255, 255, 255))
    # soft shadow under the machine
    sh = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    ImageDraw.Draw(sh).ellipse((mx - 70 * u, my + 24 * u, mx + 70 * u, my + 40 * u), fill=(0, 0, 0, 200))
    img = Image.alpha_composite(img, sh.filter(ImageFilter.GaussianBlur(4 * S)))
    img = Image.alpha_composite(img, m)

    # title
    title = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    td = ImageDraw.Draw(title)
    f_big = ImageFont.truetype(font_path, int(W * 0.185)) if font_path else ImageFont.load_default()
    f_small = ImageFont.truetype(font_path, int(W * 0.082)) if font_path else ImageFont.load_default()
    text = "F-ZERO"
    tw = td.textlength(text, font=f_big)
    tx, ty = (W - tw) / 2, int(W * 0.045)
    for dx, dy, col in ((6 * S // 2, 6 * S // 2, (255, 60, 200, 255)), (3 * S // 2, 3 * S // 2, (0, 238, 255, 255))):
        td.text((tx + dx, ty + dy), text, font=f_big, fill=col)
    td.text((tx, ty), text, font=f_big, fill=(255, 255, 255, 255), stroke_width=S, stroke_fill=(30, 10, 70, 255))
    sub = "GX  ·  NX"
    sw = td.textlength(sub, font=f_small)
    td.text(((W - sw) / 2 + 2 * S, int(W * 0.245) + 2 * S), sub, font=f_small, fill=(0, 0, 0, 200))
    td.text(((W - sw) / 2, int(W * 0.245)), sub, font=f_small, fill=(255, 224, 120, 255))
    img = Image.alpha_composite(img, glow(title, 4 * S, 0.9))
    img = Image.alpha_composite(img, title)

    # region band, large enough to read on the menu's small tiles
    band_col, text_col = REGIONS[region]
    bd = ImageDraw.Draw(img)
    bd.rectangle((0, BAND_TOP, W, W), fill=band_col + (255,))
    bd.line((0, BAND_TOP, W, BAND_TOP), fill=(255, 255, 255, 255), width=S)
    f_band = ImageFont.truetype(font_path, int(W * 0.125)) if font_path else ImageFont.load_default()
    bd.text((CX, (BAND_TOP + W) // 2), " ".join(region), font=f_band, fill=text_col + (255,), anchor="mm")

    out_img = img.convert("RGB").resize((256, 256), Image.LANCZOS)
    out_img.save(out, "JPEG", quality=92, optimize=True)
    print(out, os.path.getsize(out), "bytes")


if __name__ == "__main__":
    main()
