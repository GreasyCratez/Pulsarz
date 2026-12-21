"""Pulsarz artwork that is not part of the rendered panel, drawn from code (Pillow + NumPy).

What shows in the scope window: the picture of the burst (one per wave x envelope, thirty in all), the burst mask as
a row of sixteen pulses (one picture per Burst On / Off pair), the formants' meters, the window's inside; the small
pictures of the choices in the read-outs; and the Sounds mode tile's background. The panel itself is
tools/panel_paint.py + tools/render_plates.py.
"""
import math
from functools import lru_cache
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

import panel
import panel_geom as G

HERE = Path(__file__).resolve().parent
BONE = (238, 228, 204)
NEON = (126, 255, 170)            # the phosphor: live values and traces
DIM = (44, 96, 66)                # the same, unlit
CAPTION = (104, 190, 138)
METER_FRAMES = 16
SEGMENTS = 14


@lru_cache(None)
def font(size, kind="semi"):
    name = {"semi": "BarlowSemiCondensed-SemiBold.ttf", "medium": "BarlowSemiCondensed-Medium.ttf",
            "black": "TitilliumWeb-Black.ttf", "bold": "TitilliumWeb-Bold.ttf"}[kind]
    return ImageFont.truetype(str(HERE / "fonts" / name), size)


def text(im, xy, s, size=24, col=BONE, anchor="lm", kind="semi", track=0.0):
    d = ImageDraw.Draw(im)
    f = font(size, kind)
    if not track:
        d.text(xy, s, font=f, fill=col, anchor=anchor)
        return
    widths = [d.textlength(ch, font=f) for ch in s]
    total = sum(widths) + track * (len(s) - 1)
    x, y = xy
    x -= total / 2 if anchor[0] == "m" else total if anchor[0] == "r" else 0
    for ch, w in zip(s, widths):
        d.text((x, y), ch, font=f, fill=col, anchor="l" + anchor[1])
        x += w + track


def strip(frames):
    w, h = frames[0].size
    im = Image.new("RGBA", (w, h * len(frames)))
    for i, f in enumerate(frames):
        im.paste(f, (0, i * h))
    return im


# ---- the waves and envelopes, as the engine makes them (src/pz_engine.h, Tables) --------------------------------
def wave(kind, x):
    a = 2 * math.pi * x
    if kind == 0: return math.sin(a / 2) ** 2
    if kind == 1: return math.sin(a)
    if kind == 2: return 4 * x if x < 0.25 else 2 - 4 * x if x < 0.75 else 4 * x - 4
    if kind == 3: return (math.sin(a) + 0.5 * math.sin(2 * a)) / 1.3
    return (math.sin(a) + math.sin(2 * a) / 2 + math.sin(3 * a) / 3 + math.sin(4 * a) / 4) / 1.52


def window(kind, u):
    if kind == 0: return 1.0
    if kind == 1: return math.exp(-0.5 * ((u - 0.5) / 0.19) ** 2)
    if kind == 2: return math.exp(-5.5 * u)
    if kind == 3: return math.exp(-5.5 * (1 - u))
    if kind == 4: return 1 - u
    return math.sin(math.pi * u) ** 2


def trace(pts, size, width=2.0, colour=NEON, glow=True):
    """A phosphor trace through pts (in final pixels) on a clear picture of `size`."""
    s = 4
    w, h = size
    im = Image.new("RGBA", (w * s, h * s))
    line = Image.new("RGBA", im.size)
    ImageDraw.Draw(line).line([(x * s, y * s) for x, y in pts], fill=colour + (255,), width=int(width * s), joint="curve")
    if glow:
        halo = line.filter(ImageFilter.GaussianBlur(3.5 * s))
        halo.putalpha(halo.getchannel("A").point(lambda a: int(a * 0.75)))
        im.alpha_composite(halo)
    im.alpha_composite(line)
    return im.resize((w, h), Image.LANCZOS)


def scope_strip():
    """Thirty pictures of one period: five cycles of the wave under the envelope, then the silence. Frame = wave x 6 + envelope."""
    _, _, w, h = G.SCOPE
    frames = []
    cycles, burst = 5, 0.64                      # the burst takes this much of the period
    for wv in range(len(panel.WAVES)):
        for en in range(len(panel.WINDOWS)):
            uni = wv == 0
            base = h - 12 if uni else h / 2.0
            amp = (h - 24) if uni else (h / 2.0 - 8)
            pts = []
            n = 420
            for i in range(n + 1):
                t = i / n
                y = wave(wv, (t / burst * cycles) % 1.0) * window(en, t / burst) if t < burst else 0.0
                pts.append((6 + t * (w - 12), base - y * amp))
            frames.append(trace(pts, (w, h)))
    return strip(frames)


def mask_strip():
    """Sixteen periods in a row: a pulse where the burst sounds, a dot where the mask drops it. Frame = (on - 1) x 9 + off."""
    _, _, w, h = G.MASK
    frames = []
    step = w / 16.0
    for on in range(1, 9):
        for off in range(0, 9):
            im = Image.new("RGBA", (w, h))
            for i in range(16):
                x0 = i * step
                if i % (on + off) < on:
                    pts = [(x0 + 2 + k * (step - 4) / 16.0, h - 4 - (h - 8) * math.sin(math.pi * min(1.0, k / 9.0)) ** 2) for k in range(17)]
                    im.alpha_composite(trace(pts, (w, h), 2.0))
                else:
                    ImageDraw.Draw(im).line([x0 + 3, h - 4, x0 + step - 3, h - 4], fill=DIM + (255,), width=2)
            frames.append(im)
    return strip(frames)


def meter_strip():
    """A formant's meter: fourteen segments, sixteen frames."""
    w, h = G.METER_W, G.METER_H
    seg = w / float(SEGMENTS)
    frames = []
    for f in range(METER_FRAMES):
        lit = int(round(f / (METER_FRAMES - 1.0) * SEGMENTS))
        s = 4
        im = Image.new("RGBA", (w * s, h * s))
        glow = Image.new("RGBA", im.size)
        d, dg = ImageDraw.Draw(im), ImageDraw.Draw(glow)
        for k in range(SEGMENTS):
            box = [(k * seg + 1.5) * s, 3 * s, ((k + 1) * seg - 1.5) * s, (h - 3) * s]
            if k < lit:
                dg.rounded_rectangle(box, radius=2 * s, fill=NEON + (200,))
        im.alpha_composite(glow.filter(ImageFilter.GaussianBlur(3 * s)))
        for k in range(SEGMENTS):
            box = [(k * seg + 1.5) * s, 3 * s, ((k + 1) * seg - 1.5) * s, (h - 3) * s]
            d.rounded_rectangle(box, radius=2 * s, fill=(NEON if k < lit else (24, 52, 38)) + (255,))
        frames.append(im.resize((w, h), Image.LANCZOS))
    return strip(frames)


def field():
    """The inside of the scope window: a dark screen, a faint graticule behind the burst, the captions."""
    x0, y0, x1, y1 = G.LAMP_GLASS
    w, h = x1 - x0, y1 - y0
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    u, v = xx / w - 0.5, yy / h - 0.5
    shade = 1.0 - 1.1 * (u * u + v * v)
    rgb = np.stack([5 * shade + 2, 13 * shade + 3, 9 * shade + 2], -1)
    im = Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8), "RGB").convert("RGBA")
    d = ImageDraw.Draw(im)
    sx, sy, sw, sh = G.SCOPE
    sx -= x0; sy -= y0
    grid = (30, 70, 48, 255)
    for i in range(9):                                   # the graticule: eight divisions across, four up
        x = sx + 6 + i * (sw - 12) / 8.0
        d.line([x, sy, x, sy + sh], fill=grid)
    for j in range(5):
        y = sy + j * sh / 4.0
        d.line([sx + 6, y, sx + sw - 6, y], fill=grid)
    for cx, cy, s in G.CAPTIONS:
        if s:
            text(im, (cx - x0, cy - y0), s, 20, CAPTION, "lm", track=2.0)
    for q, cy in enumerate(G.METER_Y):
        text(im, (74 - x0, cy - y0), "F%d" % (q + 1), 22, CAPTION, "lm", track=1.0)
    d.line([74 - x0, 436 - y0, x1 - x0 - 12, 436 - y0], fill=grid)
    text(im, (74 - x0, G.VOWEL_Y - y0), "VOWEL", 20, CAPTION, "lm", track=2.0)
    im.putalpha(Image.new("L", im.size, 236))                 # a little of the rendered glass shows through
    return im


# ---- small pictures of the choices ------------------------------------------------------------------------------
def _rand(i):
    x = (i * 2654435761 + 12345) & 0xffffffff
    x ^= x >> 16; x = (x * 0x7feb352d) & 0xffffffff; x ^= x >> 15
    return (x & 0xffff) / 32767.5 - 1


def curve_icon(ys, size, colour, steps=False):
    s = 4
    im = Image.new("RGBA", (size * s, size * s))
    d = ImageDraw.Draw(im)
    n = len(ys)
    lo, hi = min(min(ys), 0), max(max(ys), 1e-6)
    pad = 8 * s
    pts = [(pad + i * (size * s - 2 * pad) / (n - 1), size * s - pad - (y - lo) / (hi - lo) * (size * s - 2 * pad)) for i, y in enumerate(ys)]
    if steps:
        pts = [q for a, b in zip(pts, pts[1:]) for q in (a, (b[0], a[1]))] + [pts[-1]]
    d.line(pts, fill=colour + (255,), width=int(2.2 * s), joint="curve")
    return im.resize((size, size), Image.Resampling.LANCZOS)


def icons(kind, size, colour):
    """A film strip of pictures, one per choice of the parameter `kind`."""
    f = []
    m = 64
    if kind == "lshape":
        tri = lambda p: 4 * p if p < 0.25 else 2 - 4 * p if p < 0.75 else 4 * p - 4
        f = [curve_icon([math.sin(2 * math.pi * i / m) for i in range(m + 1)], size, colour),
             curve_icon([tri(i / m) for i in range(m + 1)], size, colour),
             curve_icon([1 - 2 * ((2 * i / m) % 1) for i in range(m + 1)], size, colour),
             curve_icon([1.0 if (2 * i / m) % 1 < 0.5 else -1.0 for i in range(m + 1)], size, colour),
             curve_icon([_rand(k + 3) for k in range(7)], size, colour, steps=True),
             curve_icon([sum(math.sin(2 * math.pi * (a * i / m + b)) * c for a, b, c in ((1, .1, .6), (2.3, .4, .3), (3.7, .7, .2))) for i in range(m + 1)], size, colour)]
    elif kind == "wave":
        f = [curve_icon([wave(k, i / m) for i in range(m + 1)], size, colour) for k in range(len(panel.WAVES))]
    elif kind == "window":
        f = [curve_icon([0.0] + [window(k, i / m) for i in range(m + 1)] + [0.0], size, colour) for k in range(len(panel.WINDOWS))]
    return strip(f)


# ---- the Sounds mode tile ------------------------------------------------------------------------------------------
def tile_art(w=810, h=330):
    """Background for the Sounds mode tile: a pulsar train on a scope screen, deep green running into black."""
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    u, v = xx / w, yy / h
    a, b, c = (np.array(k, np.float32) for k in ((10, 86, 58), (4, 30, 30), (120, 255, 170)))
    rgb = a[None, None, :] * (1 - u)[:, :, None] + b[None, None, :] * u[:, :, None]
    rgb = rgb * (1 - 0.45 * v)[:, :, None] + c[None, None, :] * (0.16 * (1 - u) * (1 - v))[:, :, None]
    im = Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8), "RGB").convert("RGBA")
    d = ImageDraw.Draw(im)
    for i in range(1, 12):
        d.line([i * w / 12.0, 0, i * w / 12.0, h], fill=(60, 150, 104, 70))
    for j in range(1, 5):
        d.line([0, j * h / 5.0, w, j * h / 5.0], fill=(60, 150, 104, 70))
    pts = []
    periods, n = 4, 1200
    for i in range(n + 1):
        t = i / n * periods
        ph = t % 1.0
        y = wave(0, (ph / 0.55 * 4) % 1.0) * 0.72 ** int(ph / 0.55 * 4) if ph < 0.55 else 0.0
        pts.append((10 + i / n * (w - 20), h - 44 - y * (h - 90)))
    im.alpha_composite(trace(pts, (w, h), 5.0))
    return im.convert("RGB")
