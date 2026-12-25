#!/usr/bin/env python3
#
# Draws the Raye wallpapers into wallpaper/<Package>/contents/images:
#
#   python3 art/wallpapers.py            every wallpaper, 3840x2160 + 1920x1080
#   python3 art/wallpapers.py strata     one of them
#   python3 art/wallpapers.py --small    quick look at 960x540 in /tmp
#
# and the frames of the two animated ones (art/wallpapers_motion.py turns
# them into the .webm files). Needs Pillow and numpy; the output is
# committed. Every picture is seeded, so a second run gives the same bytes.

import json
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOKENS = os.path.join(ROOT, "tokens", "raye-tokens.json")
OUT = os.path.join(ROOT, "wallpaper")

with open(TOKENS, encoding="utf-8") as fh:
    _T = json.load(fh)
VIOLET = _T["color"]["accent"]["night"]


def rgb(h):
    h = h.lstrip("#")
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def lerp(a, b, t):
    return tuple(round(x + (y - x) * t) for x, y in zip(a, b))


def finish(img, grain=1.6, seed=1):
    """Fine grain over the whole picture: it hides banding in the soft
    parts and keeps large flat areas from looking printed."""
    a = np.asarray(img, dtype=np.float32)
    rng = np.random.default_rng(seed)
    n = rng.normal(0.0, grain, a.shape[:2])[..., None]
    return Image.fromarray(np.clip(a + n, 0, 255).astype(np.uint8))


def vertical(w, h, stops):
    """A plain top-to-bottom ramp through (position, colour) stops."""
    y = np.linspace(0, 1, h)[:, None]
    out = np.zeros((h, 1, 3), np.float32)
    pos = [p for p, _ in stops]
    for c in range(3):
        out[:, 0, c] = np.interp(y[:, 0], pos, [col[c] for _, col in stops])
    return Image.fromarray(np.repeat(out, w, axis=1).astype(np.uint8))


def vignette(img, strength=0.35, colour=(0, 0, 0)):
    w, h = img.size
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    d = np.sqrt(((x - w / 2) / (w / 2)) ** 2 + ((y - h / 2) / (h / 2)) ** 2) / math.sqrt(2)
    m = np.clip(d ** 2 * strength, 0, 1)[..., None]
    a = np.asarray(img, np.float32)
    a = a * (1 - m) + np.array(colour, np.float32) * m
    return Image.fromarray(a.astype(np.uint8))


# --- the height field the contour wallpapers share --------------------

def field(w, h, t=0.0, seed=7):
    """A few broad hills and hollows; t in [0, 1) moves them on a closed
    path, so frame 0 and frame N meet again."""
    rng = np.random.default_rng(seed)
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    x /= w
    y /= w
    f = np.zeros((h, w), np.float32)
    for i in range(9):
        cx, cy = rng.uniform(-0.1, 1.1), rng.uniform(-0.1, 0.65)
        r = rng.uniform(0.12, 0.32)
        a = rng.uniform(-1, 1)
        ph = rng.uniform(0, 2 * math.pi)
        cx += 0.035 * math.cos(2 * math.pi * t + ph)
        cy += 0.025 * math.sin(2 * math.pi * t + ph)
        f += a * np.exp(-((x - cx) ** 2 + (y - cy) ** 2) / (2 * r * r))
    # a slow tilt, so the lines run mostly across the screen
    f += 0.8 * y + 0.15 * x
    return f


def contour_mask(f, step, width_px):
    """Pixels near a multiple of step, antialiased by distance."""
    gy, gx = np.gradient(f)
    g = np.sqrt(gx * gx + gy * gy) + 1e-6
    d = np.abs(((f / step) + 0.5) % 1.0 - 0.5) * step / g
    return np.clip(1.0 - (d - width_px / 2), 0, 1), np.floor(f / step)


def strata(w, h, t=0.0, grain=1.6):
    """Night contour lines, one of them in the accent."""
    base = vertical(w, h, [(0, rgb("#16151B")), (1, rgb("#0F0E12"))])
    f = field(w, h, t)
    step = 0.055
    m, band = contour_mask(f, step, 1.1 * w / 1920)
    a = np.asarray(base, np.float32)
    line = np.array(rgb("#34323C"), np.float32)
    a = a * (1 - m[..., None] * 0.9) + line * (m[..., None] * 0.9)
    # one line, about two fifths down, carries the violet
    target = np.floor(np.median(f[int(h * 0.42), :]) / step)
    hi = (band == target).astype(np.float32)
    hi = np.maximum(hi, np.roll(hi, 1, 0))  # the line sits on a band edge
    vio = np.array(rgb(VIOLET), np.float32)
    k = (m * hi)[..., None]
    a = a * (1 - k) + vio * k
    img = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
    return finish(vignette(img, 0.25), grain, seed=11)


# --- layered shapes ----------------------------------------------------

def wave(w, h, base_y, amp, waves, phase, t=0.0, wobble=0.0, n=400):
    pts = []
    for i in range(n + 1):
        x = w * i / n
        u = i / n
        y = base_y + amp * math.sin(2 * math.pi * (waves * u + t) + phase)
        y += wobble * amp * math.sin(2 * math.pi * (2.3 * u - t) + phase * 1.7)
        pts.append((x, y))
    return pts


def layered(w, h, layers, sky, t=0.0, shadow=0.0, ss=2, grain=1.4, seed=5):
    """Bands filled from a curve to the bottom, back to front. shadow > 0
    drops a soft shadow on the band behind, as cut paper does."""
    W, H = w * ss, h * ss
    img = sky.resize((W, H), Image.BICUBIC).convert("RGB")
    for colour, base, amp, waves, phase, wob in layers:
        pts = wave(W, H, base * H, amp * H, waves, phase, t, wob)
        poly = pts + [(W, H), (0, H)]
        if shadow:
            sh = Image.new("L", (W, H), 0)
            ImageDraw.Draw(sh).polygon([(x, y - 4 * ss) for x, y in poly], fill=int(255 * shadow))
            sh = sh.filter(ImageFilter.GaussianBlur(14 * ss * w / 1920))
            img = Image.composite(Image.new("RGB", (W, H), (0, 0, 0)), img, sh)
        ImageDraw.Draw(img).polygon(poly, fill=colour)
    img = img.resize((w, h), Image.LANCZOS)
    return finish(img, grain, seed)


def paper(w, h, t=0.0, grain=1.2, ss=2):
    """Light: cut paper in cool greys, the front sheet a pale lilac."""
    sky = vertical(w, h, [(0, rgb("#FAFAFB")), (1, rgb("#ECEBEF"))])
    layers = [
        (rgb("#E4E3E8"), 0.30, 0.050, 1.0, 0.3, 0.30),
        (rgb("#D9D8DF"), 0.44, 0.060, 1.2, 2.1, 0.25),
        (rgb("#CDCBD4"), 0.58, 0.055, 0.8, 4.0, 0.35),
        (rgb("#E8E1F7"), 0.72, 0.050, 1.1, 1.0, 0.20),
        (rgb("#F7F6F9"), 0.86, 0.040, 0.9, 5.2, 0.30),
    ]
    return layered(w, h, layers, sky, t, shadow=0.22, ss=ss, grain=grain, seed=21)


def dune(w, h, grain=1.6):
    """Light: warm sand at noon, a pale sun, one thin violet line of the
    horizon far away."""
    sky = vertical(w, h, [(0, rgb("#F4F2EE")), (0.55, rgb("#ECE8E2")), (1, rgb("#E2DCD3"))])
    d = ImageDraw.Draw(sky)
    r = 0.11 * h
    cx, cy = 0.70 * w, 0.30 * h
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=rgb("#FBFAF8"))
    d.line((0, 0.505 * h, w, 0.505 * h), fill=lerp(rgb("#ECE8E2"), rgb(VIOLET), 0.35),
           width=max(1, round(h / 900)))
    layers = [
        (rgb("#E3DDD4"), 0.52, 0.012, 0.6, 0.4, 0.4),
        (rgb("#D9D1C6"), 0.60, 0.035, 0.9, 2.2, 0.5),
        (rgb("#CFC6B9"), 0.71, 0.045, 0.7, 3.9, 0.6),
        (rgb("#C4BAAC"), 0.84, 0.050, 0.55, 5.0, 0.4),
    ]
    return layered(w, h, layers, sky, shadow=0.10, grain=grain, seed=31)


def ridge(w, h, grain=1.8):
    """Night: mountain ridges in blue-grey, a moon, a few stars."""
    sky = vertical(w, h, [(0, rgb("#0D0E14")), (0.6, rgb("#171821")), (1, rgb("#1B1C25"))])
    d = ImageDraw.Draw(sky)
    rng = np.random.default_rng(41)
    for _ in range(int(160 * w / 3840)):
        x, y = rng.uniform(0, w), rng.uniform(0, 0.5 * h) ** 1.0
        s = rng.uniform(0.6, 1.8) * w / 3840
        v = int(rng.uniform(120, 220))
        d.ellipse((x - s, y - s, x + s, y + s), fill=(v, v, min(255, v + 12)))
    r = 0.035 * h
    cx, cy = 0.26 * w, 0.22 * h
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=rgb("#E7E6EC"))
    d.ellipse((cx - r + 0.35 * r, cy - r - 0.15 * r, cx + r + 0.35 * r, cy + r - 0.15 * r), fill=rgb("#10111A"))
    rng2 = np.random.default_rng(43)

    def jagged(base, amp, n, seed):
        rr = np.random.default_rng(seed)
        ys = np.cumsum(rr.normal(0, 1, n))
        ys = (ys - ys.min()) / (np.ptp(ys) + 1e-6)
        k = np.ones(5) / 5
        ys = np.convolve(ys, k, mode="same")
        return [(w * i / (n - 1), (base - amp * ys[i]) * h) for i in range(n)]

    img = sky
    for colour, base, amp, seed in [("#22232E", 0.62, 0.22, 1), ("#1C1D27", 0.70, 0.18, 2),
                                    ("#16171F", 0.80, 0.16, 3), ("#101117", 0.92, 0.12, 4)]:
        pts = jagged(base, amp, 90, seed + int(rng2.integers(0, 3)))
        ImageDraw.Draw(img).polygon(pts + [(w, h), (0, h)], fill=rgb(colour))
    return finish(img, grain, seed=45)


def lumen(w, h, grain=1.4):
    """Light: soft paper with one big ring, slightly off-centre, and a
    single short accent arc on it."""
    img = vertical(w, h, [(0, rgb("#F7F7F9")), (1, rgb("#EDECF0"))])
    ss = 2
    big = img.resize((w * ss, h * ss), Image.BICUBIC)
    d = ImageDraw.Draw(big)
    cx, cy, r = 0.62 * w * ss, 0.48 * h * ss, 0.30 * h * ss
    lw = max(2, round(0.006 * h * ss))
    d.ellipse((cx - r, cy - r, cx + r, cy + r), outline=rgb("#D7D5DD"), width=lw)
    r2 = r * 0.72
    d.ellipse((cx - r2, cy - r2, cx + r2, cy + r2), outline=rgb("#E3E1E8"), width=max(1, lw // 2))
    d.arc((cx - r, cy - r, cx + r, cy + r), start=200, end=242, fill=rgb(VIOLET), width=lw)
    img = big.resize((w, h), Image.LANCZOS)
    return finish(img, grain, seed=51)


def logo_outline(height, line, base_colour, colour):
    """The cut-triangle logo drawn as a thin line, height px tall: the edge
    of each of its four pieces, the base piece in base_colour. Returns an
    RGBA picture the size of the logo and its line."""
    src = Image.open(os.path.join(ROOT, "art", "logo", "raye-logo-source.png")).convert("RGBA")
    alpha = src.getchannel("A")
    src = src.crop(alpha.point(lambda a: 255 if a > 8 else 0).getbbox())
    k = height / src.height
    size = (max(1, round(src.width * k)), max(1, round(height)))
    mask = src.getchannel("A").resize(size, Image.LANCZOS).point(lambda a: 255 if a > 127 else 0)
    # room around it for the line outside the outer edges
    pad = max(1, line) + 2
    framed = Image.new("L", (size[0] + 2 * pad, size[1] + 2 * pad), 0)
    framed.paste(mask, (pad, pad))
    mask = framed
    # the line sits just outside each piece: the mask grown by `line`, less the mask
    grown = mask
    for _ in range(max(1, line)):
        grown = grown.filter(ImageFilter.MaxFilter(3))
    edge = np.asarray(grown, np.int16) - np.asarray(mask, np.int16) > 0
    # the base piece: the one under the middle of the bottom edge
    base = mask.copy()
    ImageDraw.floodfill(base, (pad + size[0] // 2, pad + int(size[1] * 0.93)), 128)
    base = np.asarray(base.filter(ImageFilter.MaxFilter(3)), np.uint8)
    for _ in range(line):
        base = np.asarray(Image.fromarray(base).filter(ImageFilter.MaxFilter(3)), np.uint8)
    on_base = (base == 128) & edge
    out = np.zeros((mask.height, mask.width, 4), np.uint8)
    out[edge] = colour + (255,)
    out[on_base] = base_colour + (255,)
    return Image.fromarray(out, "RGBA")


def night(w, h, grain=1.8):
    """The default: graphite, the Raye logo (the cut triangle) drawn large
    and thin on the right, the edge of its base piece in violet."""
    img = vertical(w, h, [(0, rgb("#17161C")), (1, rgb("#0F0E12"))])
    ss = 2
    big = img.resize((w * ss, h * ss), Image.BICUBIC).convert("RGBA")
    W, H = w * ss, h * ss
    lw = max(2, round(0.0026 * H))
    cx, cy = 0.64 * W, 0.50 * H
    mark = logo_outline(0.58 * H, lw, rgb(VIOLET), rgb("#3A3941"))
    big.alpha_composite(mark, (round(cx - mark.width / 2), round(cy - mark.height / 2)))
    img = big.convert("RGB").resize((w, h), Image.LANCZOS)
    return finish(vignette(img, 0.30), grain, seed=61)


def ribbon(w, h, start, bend, end, width, t=None):
    """Brightness of one soft band of light along a curve from `start` to
    `end` through `bend` (fractions of the picture): 1 on the curve, falling
    off as a bell `width` (a fraction of the height) wide."""
    n = 160
    s = np.linspace(0, 1, n, dtype=np.float32)[:, None]
    p = ((1 - s) ** 2 * np.array(start, np.float32) + 2 * (1 - s) * s * np.array(bend, np.float32)
         + s ** 2 * np.array(end, np.float32)) * np.array((w, h), np.float32)
    # distance to the curve (its segments), on a grid fine enough for the band
    sigma = width * h
    k = int(max(1, min(8, sigma // 3)))
    gh, gw = -(-h // k), -(-w // k)
    y, x = np.mgrid[0:gh, 0:gw].astype(np.float32)
    x = x * k + k / 2
    y = y * k + k / 2
    d2 = np.full((gh, gw), np.inf, np.float32)
    for (ax, ay), (bx, by) in zip(p[:-1], p[1:]):
        vx, vy = bx - ax, by - ay
        u = np.clip(((x - ax) * vx + (y - ay) * vy) / (vx * vx + vy * vy + 1e-6), 0, 1)
        d2 = np.minimum(d2, (x - ax - u * vx) ** 2 + (y - ay - u * vy) ** 2)
    band = np.exp(-d2 / (2 * sigma ** 2))
    return np.asarray(Image.fromarray((band * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC), np.float32) / 255


def aurora(w, h, grain=1.5):
    """For the glass look: a deep blue sky, three soft bands of light that
    rise from the lower right like rays, an indigo glow low on the left, and
    the Raye logo large and faint on the right."""
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    x /= w
    y /= h
    a = np.zeros((h, w, 3), np.float32)
    # the sky: darker at the corners, lighter along the diagonal
    diag = np.clip(1 - np.abs((x * 0.55 + y * 0.45) - 0.52) * 1.9, 0, 1)
    for c, (lo, hi) in enumerate(zip(rgb("#0B2A5C"), rgb("#1A6FC0"))):
        a[..., c] = lo + (hi - lo) * diag

    def glow(cx, cy, rx, ry, colour, amount):
        m = np.exp(-(((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2))[..., None] * amount
        return a * (1 - m) + np.array(colour, np.float32) * m

    a = glow(0.72, 0.58, 0.42, 0.44, rgb("#58C7F2"), 0.55)
    # indigo, not the accent: violet stays a detail on every Raye wallpaper
    a = glow(0.16, 0.90, 0.34, 0.40, rgb("#4656E8"), 0.50)
    a = glow(0.88, 0.06, 0.36, 0.34, rgb("#2A9D8F"), 0.45)

    for start, bend, end, width, colour, amount in (
            ((1.10, 1.06), (0.62, 0.70), (0.14, -0.10), 0.050, rgb("#9FE8FF"), 0.42),
            ((1.10, 0.94), (0.70, 0.56), (0.46, -0.10), 0.034, rgb("#B9C4FF"), 0.36),
            ((1.10, 1.16), (0.50, 0.88), (-0.06, 0.38), 0.040, rgb("#7FF0D6"), 0.34)):
        band = ribbon(w, h, start, bend, end, width)[..., None]
        core = ribbon(w, h, start, bend, end, width / 9)[..., None]
        a = a * (1 - band * amount) + np.array(colour, np.float32) * band * amount
        a = a * (1 - core * 0.30) + 255.0 * core * 0.30

    img = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).convert("RGBA")
    # the logo, solid and faint
    src = Image.open(os.path.join(ROOT, "art", "logo", "raye-logo-source.png")).convert("RGBA")
    alpha = src.getchannel("A")
    alpha = alpha.crop(alpha.point(lambda v: 255 if v > 8 else 0).getbbox())
    mh = round(0.40 * h)
    alpha = alpha.resize((max(1, round(alpha.width * mh / alpha.height)), mh), Image.LANCZOS)
    mark = Image.new("RGBA", alpha.size, (255, 255, 255, 0))
    mark.putalpha(alpha.point(lambda v: round(v * 0.13)))
    img.alpha_composite(mark, (round(0.80 * w - mark.width / 2), round(0.36 * h - mark.height / 2)))
    return finish(vignette(img.convert("RGB"), 0.28, rgb("#06183A")), grain, seed=71)


def bay(w, h, dark=False, grain=1.4):
    """For the retro look: a quiet bay at sunrise, headlands in layers of blue
    mist, the light on the water and one small sail. By night the same bay
    under a moon."""
    def pick(day, night):
        return rgb(night if dark else day)

    ss = 2
    W, H = w * ss, h * ss
    sea = 0.60
    sky = vertical(w, h, [(0, pick("#2F6FB8", "#0A1226")), (0.34, pick("#7FB2DC", "#142443")),
                          (0.50, pick("#F4DDBE", "#24375A")), (sea, pick("#FBE9CC", "#30466B")), (1, pick("#FBE9CC", "#30466B"))])
    a = np.asarray(sky, np.float32)
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    sx, sy = 0.64, 0.43
    d2 = ((x / w - sx) * w / h) ** 2 + (y / h - sy) ** 2
    halo = np.exp(-d2 / (2 * 0.17 ** 2))[..., None] * (0.30 if dark else 0.60)
    a = a * (1 - halo) + np.array(pick("#FFF3D6", "#7D93BC"), np.float32) * halo
    img = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).resize((W, H), Image.BICUBIC)
    d = ImageDraw.Draw(img)
    if dark:
        rng = np.random.default_rng(83)
        for _ in range(150):
            px, py = rng.uniform(0, W), rng.uniform(0, 0.36 * H)
            r = rng.uniform(0.6, 1.7) * W / 3840
            v = int(rng.uniform(110, 210))
            d.ellipse((px - r, py - r, px + r, py + r), fill=(v, v, min(255, v + 14)))
    r = (0.030 if dark else 0.040) * H
    d.ellipse((sx * W - r, sy * H - r, sx * W + r, sy * H + r), fill=pick("#FFFBEE", "#E3E9F4"))

    # headlands from far to near: each falls to the water on its inner side
    def land(side, reach, top, colour, seed):
        rr = np.random.default_rng(seed)
        ph = rr.uniform(0, 6.28, 4)
        pts = []
        for i in range(401):
            u = i / 400
            hill = (1 - u ** 2.2) * (0.72 + 0.16 * math.sin(5.1 * u + ph[0]) + 0.08 * math.sin(11.7 * u + ph[1])
                                      + 0.035 * math.sin(27 * u + ph[2]) + 0.012 * math.sin(71 * u + ph[3]))
            px = u * reach
            pts.append(((px if side == "left" else 1 - px) * W, (sea - top * max(0.0, hill)) * H))
        edge = 0 if side == "left" else W
        d.polygon(pts + [(pts[-1][0], sea * H + 2), (edge, sea * H + 2)], fill=colour)

    land("left", 0.78, 0.115, pick("#A9C3DA", "#2A3D60"), 1)
    land("right", 0.52, 0.150, pick("#8CAFCF", "#23355A"), 2)
    land("left", 0.50, 0.215, pick("#5F8DB8", "#1B2B4C"), 3)
    land("right", 0.26, 0.260, pick("#3F729F", "#152341"), 4)

    # the water: its own ramp, and the light in short strokes that widen
    ramp = np.asarray(vertical(W, H - round(sea * H), [(0, pick("#C9D8DF", "#2B4066")), (0.25, pick("#7CAACB", "#1C2E50")),
                                                        (1, pick("#1F5C93", "#0B1730"))]))
    img.paste(Image.fromarray(ramp), (0, round(sea * H)))
    d = ImageDraw.Draw(img)
    rng = np.random.default_rng(89)
    light = Image.new("L", (W, H), 0)
    ld = ImageDraw.Draw(light)
    for _ in range(620):
        u = rng.uniform(0, 1) ** 1.5
        py = (sea + 0.004 + u * (0.985 - sea)) * H
        spread = (0.012 + 0.13 * u) * W
        px = sx * W + rng.normal(0, 1) * spread * 0.55
        half = rng.uniform(0.006, 0.020) * (0.5 + 2.0 * u) * W
        thick = max(1.0, (0.0008 + 0.0030 * u) * H)
        ld.ellipse((px - half, py - thick, px + half, py + thick), fill=int(rng.uniform(60, 190) * (1 - 0.45 * u)))
    light = light.filter(ImageFilter.GaussianBlur(0.0006 * W))
    img = Image.composite(Image.new("RGB", (W, H), pick("#FFF1D2", "#B9C8E4")), img, light)

    # the sail
    d = ImageDraw.Draw(img)
    bx, by, k = 0.405 * W, 0.668 * H, 0.070 * H
    d.polygon([(bx, by - k), (bx + 0.03 * k, by - 0.10 * k), (bx + 0.50 * k, by - 0.10 * k)], fill=pick("#FFFDF6", "#C7D2E8"))
    d.polygon([(bx - 0.05 * k, by - 0.86 * k), (bx - 0.05 * k, by - 0.10 * k), (bx - 0.36 * k, by - 0.10 * k)], fill=pick("#F0D9C0", "#93A4C4"))
    d.polygon([(bx - 0.44 * k, by - 0.05 * k), (bx + 0.58 * k, by - 0.05 * k), (bx + 0.40 * k, by + 0.10 * k), (bx - 0.30 * k, by + 0.10 * k)],
              fill=pick("#23486D", "#0A1226"))
    return finish(img.resize((w, h), Image.LANCZOS), grain, seed=97)


def folds(w, h, dark=False, grain=1.3):
    """For the flat look: large sheets of blue paper folded across the
    picture, each a little lighter towards its fold, over an even ground."""
    ss = 2
    W, H = w * ss, h * ss
    top, bottom = ("#0B1A30", "#0F2A4A") if dark else ("#DCEAF7", "#B9D5EE")
    img = vertical(W, H, [(0, rgb(top)), (1, rgb(bottom))])
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    # corners as fractions of the picture, the fold's side first, back to front
    sheets = (
        ((0.36, -0.05), (1.05, 0.40), (1.05, 1.05), (0.60, 1.05), "#8DBDE8", "#5E9FDB", "#17406F", "#0F2F57"),
        ((0.62, 1.05), (0.30, 0.34), (-0.05, 0.62), (-0.05, 1.05), "#A9CDEE", "#76AEE2", "#1B4A80", "#123661"),
        ((0.86, 1.05), (1.05, 0.22), (0.58, 0.52), (0.44, 1.05), "#4F94D6", "#2F78C0", "#2560A0", "#184679"),
        ((0.44, 1.05), (0.58, 0.52), (0.18, 0.80), (0.10, 1.05), "#6FA9E0", "#4488CC", "#2C6CB0", "#1C5088"),
    )
    for a, b, c, d, day1, day2, night1, night2 in sheets:
        poly = [(px * W, py * H) for px, py in (a, b, c, d)]
        mask = Image.new("L", (W, H), 0)
        ImageDraw.Draw(mask).polygon(poly, fill=255)
        shade = mask.resize((w, h), Image.BILINEAR).filter(ImageFilter.GaussianBlur(0.016 * w))
        shade = shade.resize((W, H), Image.BICUBIC).point(lambda v: round(v * (0.34 if dark else 0.20)))
        img = Image.composite(Image.new("RGB", (W, H), rgb("#040A16" if dark else "#1C3E63")), img, shade)
        # from the fold (the line a-b) to the far side
        nx, ny = (b[1] - a[1]) * h, -(b[0] - a[0]) * w
        length = math.hypot(nx, ny)
        far = max(abs((q[0] - a[0]) * w * nx + (q[1] - a[1]) * h * ny) / length for q in (c, d))
        t = np.clip(np.abs((x - a[0] * w) * nx + (y - a[1] * h) * ny) / length / far, 0, 1)[..., None]
        near, away = (np.array(rgb(v), np.float32) for v in ((night1, night2) if dark else (day1, day2)))
        sheet = Image.fromarray((near + (away - near) * t).astype(np.uint8)).resize((W, H), Image.BICUBIC)
        img = Image.composite(sheet, img, mask)
    return finish(img.resize((w, h), Image.LANCZOS), grain, seed=103)


def blocks(w, h, dark=False, grain=0):
    """For the look with large tiles: plain rectangles cut out of one
    another, calm at the left and in more colours towards the lower right."""
    ground = "#123A40" if dark else "#CFE3E5"
    calm = ("#14404A", "#154650", "#11363C") if dark else ("#C6DEE1", "#D7E8EA", "#BFD9DC")
    strong = ("#0F7681", "#1C8E99", "#8A3A78", "#B0432D", "#2A63A8", "#C98A1B") if not dark else (
        "#0F7681", "#0C5C65", "#6A2C5C", "#8A3423", "#214E85", "#8F5B00")
    unit = w / 32
    img = Image.new("RGB", (w, h), rgb(ground))
    d = ImageDraw.Draw(img)
    rng = np.random.default_rng(58)

    def cut(x, y, cols, rows):
        # near the corner the pieces are smaller and more often coloured
        near = max(0.0, 1 - math.hypot((32 - x - cols / 2) / 21, (18 - y - rows / 2) / 17))
        largest = 2 if near > 0.55 else 4 if near > 0.15 else 8
        if cols > largest or rows > largest or (min(cols, rows) > 1 and rng.uniform() < 0.25 + 0.5 * near and cols * rows > 2):
            if cols >= rows:
                a = max(1, cols // 2 if cols % 2 == 0 else (cols + (1 if rng.uniform() < 0.5 else -1)) // 2)
                cut(x, y, a, rows)
                cut(x + a, y, cols - a, rows)
            else:
                a = max(1, rows // 2)
                cut(x, y, cols, a)
                cut(x, y + a, cols, rows - a)
            return
        if rng.uniform() < 1.7 * near - 0.12:
            colour = strong[int(rng.choice(len(strong), p=(0.34, 0.26, 0.12, 0.10, 0.10, 0.08)))]
        else:
            colour = (ground, *calm)[int(rng.integers(0, 4))]
        # the sign-in screen shows the dark one: calm behind the name and the password
        if dark and x < 21 and x + cols > 11 and y < 15 and y + rows > 4 and colour in strong:
            colour = calm[(x + y) % 3]
        d.rectangle((round(x * unit), round(y * unit), round((x + cols) * unit) - 1, round((y + rows) * unit) - 1), fill=rgb(colour))

    cut(0, 0, 32, 18)
    return finish(img, grain, seed=107) if grain else img


# --- the packages ------------------------------------------------------

# folder: (Name, Name[fr], draw)
WALLPAPERS = {
    "Raye": ("Raye Night", "Raye Nuit", night),
    "Raye-Strata": ("Strata", "Strates", strata),
    "Raye-Ridge": ("Ridge", "Crêtes", ridge),
    "Raye-Paper": ("Paper", "Papier", paper),
    "Raye-Dune": ("Dune", "Dune", dune),
    "Raye-Lumen": ("Lumen", "Lumen", lumen),
    "Raye-Aurora": ("Aurora", "Aurore", aurora),
    "Raye-Bay": ("Bay", "Baie", bay),
    "Raye-Folds": ("Folds", "Plis", folds),
    "Raye-Blocks": ("Blocks", "Blocs", blocks),
}
# the ones with a second picture for the dark appearance
DARK = {"Raye-Bay": lambda w, h: bay(w, h, dark=True), "Raye-Folds": lambda w, h: folds(w, h, dark=True),
        "Raye-Blocks": lambda w, h: blocks(w, h, dark=True)}
# Machine translation (2026-12), please review.
# the names in the other languages
MORE_NAMES = {
    "Raye Night": {
        "de": "Raye Nacht", "es": "Raye Noche", "hu": "Raye Éjszaka", "it": "Raye Notte",
        "pt_BR": "Raye Noite", "ru": "Raye Ночь", "uk": "Raye Ніч"},
    "Strata": {
        "de": "Schichten", "es": "Estratos", "hu": "Rétegek", "it": "Strati",
        "pt_BR": "Estratos", "ru": "Пласты", "uk": "Пласти"},
    "Ridge": {
        "de": "Grat", "es": "Cresta", "hu": "Gerinc", "it": "Crinale",
        "pt_BR": "Crista", "ru": "Гряда", "uk": "Хребет"},
    "Paper": {
        "de": "Papier", "es": "Papel", "hu": "Papír", "it": "Carta",
        "pt_BR": "Papel", "ru": "Бумага", "uk": "Папір"},
    "Dune": {
        "de": "Düne", "es": "Duna", "hu": "Dűne", "it": "Duna",
        "pt_BR": "Duna", "ru": "Дюна", "uk": "Дюна"},
    "Lumen": {
        "de": "Lumen", "es": "Lumen", "hu": "Lumen", "it": "Lumen",
        "pt_BR": "Lumen", "ru": "Lumen", "uk": "Lumen"},
    "Aurora": {
        "de": "Aurora", "es": "Aurora", "hu": "Aurora", "it": "Aurora",
        "pt_BR": "Aurora", "ru": "Аврора", "uk": "Аврора"},
    "Bay": {
        "de": "Bucht", "es": "Bahía", "hu": "Öböl", "it": "Baia",
        "pt_BR": "Baía", "ru": "Залив", "uk": "Затока"},
    "Folds": {
        "de": "Falten", "es": "Pliegues", "hu": "Hajtások", "it": "Pieghe",
        "pt_BR": "Dobras", "ru": "Складки", "uk": "Складки"},
    "Blocks": {
        "de": "Blöcke", "es": "Bloques", "hu": "Tömbök", "it": "Blocchi",
        "pt_BR": "Blocos", "ru": "Блоки", "uk": "Блоки"},
}
SIZES = ((3840, 2160), (1920, 1080))


def metadata(folder, name, name_fr):
    return json.dumps({"KPlugin": {
        "Authors": [{"Name": "techoraye"}],
        "Id": folder,
        "License": "CC-BY-SA-4.0",
        "Name": name,
        "Name[fr]": name_fr,
        **{f"Name[{lang}]": word for lang, word in MORE_NAMES[name].items()},
    }}, indent=4, ensure_ascii=False) + "\n"


def write(folder):
    name, name_fr, draw = WALLPAPERS[folder]
    d = os.path.join(OUT, folder, "contents", "images")
    os.makedirs(d, exist_ok=True)
    if folder == "Raye":
        # the sign-in and lock screens name these two files; drawn without
        # grain the PNG stays small
        big = draw(*SIZES[0], grain=0)
        big.save(os.path.join(d, "3840x2160.png"), optimize=True)
        big.resize(SIZES[1], Image.LANCZOS).save(os.path.join(d, "1920x1080.png"), optimize=True)
    else:
        for sub, paint in (("images", draw), ("images_dark", DARK.get(folder))):
            if not paint:
                continue
            d = os.path.join(OUT, folder, "contents", sub)
            os.makedirs(d, exist_ok=True)
            big = paint(*SIZES[0])
            # JPEG keeps the grain at a sane size; 4:4:4 keeps thin lines sharp
            big.save(os.path.join(d, "3840x2160.jpg"), quality=90, subsampling=0, optimize=True)
            big.resize(SIZES[1], Image.LANCZOS).save(os.path.join(d, "1920x1080.jpg"),
                                                      quality=90, subsampling=0, optimize=True)
    with open(os.path.join(OUT, folder, "metadata.json"), "w", encoding="utf-8") as fh:
        fh.write(metadata(folder, name, name_fr))
    print("wrote", folder)


def main(argv):
    names = [a for a in argv if not a.startswith("-")]
    if "--small" in argv:
        for folder, (_, _, draw) in WALLPAPERS.items():
            if names and not any(n.lower() in folder.lower() for n in names):
                continue
            draw(960, 540).save("/tmp/wp-%s.png" % folder)
            print("/tmp/wp-%s.png" % folder)
        return 0
    for folder in WALLPAPERS:
        if names and not any(n.lower() in folder.lower() for n in names):
            continue
        write(folder)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
