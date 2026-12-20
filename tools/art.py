"""Culturez artwork that is not part of the rendered panel, drawn from code (Pillow + NumPy).

The small pictures of the choices (hammer shapes, scan paths, link layouts, mass shapes, LFO shapes, filter curves):
clear film strips in the read-outs' phosphor colour, laid on the glass by make_skin.py. And the Sounds mode tile.
The panel itself is tools/panel_paint.py + tools/render_plates.py; the specimen is tools/specimen.py.
"""
import math
from functools import lru_cache
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
BONE = (238, 236, 228)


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


# ---- small pictures of the choices ------------------------------------------------------------------------------
def _rand(i):
    x = (i * 2654435761 + 12345) & 0xffffffff
    x ^= x >> 16; x = (x * 0x7feb352d) & 0xffffffff; x ^= x >> 15
    return (x & 0xffff) / 32767.5 - 1


def hammer_curve(shape, n=96, pos=0.5, width=0.35):
    """The same shapes as hammerShape() in src/cz_engine.h (the random ones are only alike in kind)."""
    hw = 0.02 + 0.48 * width
    cyc = 1 + int(width * 7.99)
    out = []
    for i in range(n):
        u = (i + 0.5) / n
        t = (u - pos) % 1.0
        d = t - 1 if t > 0.5 else t
        bump = lambda q: 0.5 + 0.5 * math.cos(math.pi * q / hw) if abs(q) < hw else 0.0
        if shape == 0: y = max(0.0, 1 - abs(d) / hw)
        elif shape == 1: y = bump(d)
        elif shape == 2: y = math.exp(-(d / (0.3 * hw)) ** 2)
        elif shape == 3: y = 1 - 2 * ((t * cyc) % 1)
        elif shape == 4: y = 1.0 if (t * cyc) % 1 < 0.5 else -1.0
        elif shape == 5: y = math.sin(2 * math.pi * t * cyc)
        elif shape == 6: y = bump(d) - bump(t - 0.5)
        elif shape == 7:
            c = math.cos(math.pi * t * (cyc + 1)); y = c ** 8 * (-1 if c < 0 else 1)
        elif shape == 8: y = math.sin(2 * math.pi * t * t * (2 + 10 * width))
        elif shape == 9: y = _rand(int(t * 7) + 31)
        elif shape == 10:
            g = t * 14; a = int(g); y = _rand(a + 977) + (g - a) * (_rand(a + 978) - _rand(a + 977))
        else: y = (1 if _rand(i * 3) > 0 else -1) if _rand(i * 7 + 5) > 0.72 else 0.0
        out.append(y)
    return out


def _tile(size):
    """A clear tile: the pictures sit on a read-out's glass, in its phosphor colour."""
    s = 4
    im = Image.new("RGBA", (size * s, size * s))
    return im, ImageDraw.Draw(im), s


def curve_icon(ys, size, colour, steps=False):
    im, d, s = _tile(size)
    n = len(ys)
    lo, hi = min(min(ys), 0), max(max(ys), 1e-6)
    pad = 8 * s
    pts = [(pad + i * (size * s - 2 * pad) / (n - 1), size * s - pad - (y - lo) / (hi - lo) * (size * s - 2 * pad)) for i, y in enumerate(ys)]
    if steps:
        pts = [q for a, b in zip(pts, pts[1:]) for q in (a, (b[0], a[1]))] + [pts[-1]]
    d.line(pts, fill=colour + (255,), width=int(2.2 * s), joint="curve")
    return im.resize((size, size), Image.Resampling.LANCZOS)


def dots_icon(points, size, colour, lines=()):
    """Masses as dots (x, y in 0..1, optional weight) and springs as lines between them."""
    im, d, s = _tile(size)
    pad = 9 * s
    P = lambda p: (pad + p[0] * (size * s - 2 * pad), pad + p[1] * (size * s - 2 * pad))
    dim = tuple(int(c * 0.55) for c in colour) + (255,)
    for a, b in lines:
        d.line((P(points[a]), P(points[b])), fill=dim, width=int(1.4 * s))
    for p in points:
        r = (2.2 if len(p) < 3 else 1.5 + 2.2 * p[2]) * s
        x, y = P(p)
        d.ellipse((x - r, y - r, x + r, y + r), fill=colour + (255,))
    return im.resize((size, size), Image.Resampling.LANCZOS)


def ring(n=10):
    return [(0.5 + 0.5 * math.cos(2 * math.pi * i / n - math.pi / 2), 0.5 + 0.5 * math.sin(2 * math.pi * i / n - math.pi / 2)) for i in range(n)]


def icons(kind, size, colour):
    """A film strip of pictures, one per choice of the parameter `kind`."""
    f = []
    if kind == "hshape":
        f = [curve_icon(hammer_curve(k), size, colour, steps=k in (4, 9)) for k in range(12)]
    elif kind == "path":        # the order the scanner visits eight masses, drawn as the route it takes
        orders = [[0, 1, 2, 3, 4, 5, 6, 7], [0, 2, 4, 6, 7, 5, 3, 1], [0, 3, 6, 1, 4, 7, 2, 5], [0, 5, 2, 7, 4, 1, 6, 3],
                  [0, 4, 1, 5, 2, 6, 3, 7], [0, 6, 3, 1, 7, 2, 5, 4]]
        for o in orders:
            f.append(curve_icon([v for v in o], size, colour, steps=True))
    elif kind == "links":
        n = 10
        r = ring(n)
        line = [(i / (n - 1), 0.5) for i in range(n)]
        grid = [(x / 2, y / 2) for y in range(3) for x in range(3)]
        f = [dots_icon(r, size, colour, [(i, (i + 1) % n) for i in range(n)]),
             dots_icon([(p[0], p[1], 1.0 if i in (0, n - 1) else 0.3) for i, p in enumerate(line)], size, colour, [(i, i + 1) for i in range(n - 1)]),
             dots_icon(line, size, colour, [(i, i + 1) for i in range(n - 1)]),
             dots_icon(r, size, colour, [(i, (i + 1) % n) for i in range(n)] + [(i, (i + 2) % n) for i in range(n)]),
             dots_icon(r, size, colour, [(i, (i + 1) % n) for i in range(n)] + [(i, i + n // 2) for i in range(n // 2)]),
             dots_icon(grid, size, colour, [(a, a + 1) for a in (0, 1, 3, 4, 6, 7)] + [(a, a + 3) for a in range(6)])]
    elif kind == "mshape":
        n = 9
        prof = [lambda u: 0.4, lambda u: math.sin(math.pi * u), lambda u: 1 - math.sin(math.pi * u), lambda u: u,
                lambda u: None, lambda u: 1.0 if math.cos(6 * math.pi * u) > 0.3 else 0.0, lambda u: None]
        for k, p in enumerate(prof):
            pts = []
            for i in range(n):
                u = i / (n - 1)
                wgt = (i & 1) * 1.0 if k == 4 else (_rand(i * 5 + 3) * 0.5 + 0.5) if k == 6 else p(u)
                pts.append((u, 0.5, wgt))
            f.append(dots_icon(pts, size, colour, [(i, i + 1) for i in range(n - 1)]))
    elif kind == "lshape":
        m = 64
        tri = lambda p: 4 * p if p < 0.25 else 2 - 4 * p if p < 0.75 else 4 * p - 4
        f = [curve_icon([math.sin(2 * math.pi * i / m) for i in range(m + 1)], size, colour),
             curve_icon([tri(i / m) for i in range(m + 1)], size, colour),
             curve_icon([1 - 2 * ((2 * i / m) % 1) for i in range(m + 1)], size, colour),
             curve_icon([1.0 if (2 * i / m) % 1 < 0.5 else -1.0 for i in range(m + 1)], size, colour),
             curve_icon([_rand(k + 3) for k in range(7)], size, colour, steps=True),
             curve_icon([sum(math.sin(2 * math.pi * (a * i / m + b)) * c for a, b, c in ((1, .1, .6), (2.3, .4, .3), (3.7, .7, .2))) for i in range(m + 1)], size, colour)]
    elif kind == "ftype":
        m = 48
        lp = lambda u, k: 1 / math.sqrt(1 + (u / 0.55) ** (2 * k))
        f = [curve_icon([0.5] * 2 + [0.5], size, tuple(int(c * 0.5) for c in colour)),
             curve_icon([lp(i / m, 2) for i in range(m + 1)], size, colour),
             curve_icon([lp(i / m, 4) for i in range(m + 1)], size, colour),
             curve_icon([math.exp(-((i / m - 0.5) / 0.13) ** 2) for i in range(m + 1)], size, colour),
             curve_icon([1 - lp(i / m, 2) for i in range(m + 1)], size, colour),
             curve_icon([1 - 0.95 * math.exp(-((i / m - 0.5) / 0.09) ** 2) for i in range(m + 1)], size, colour)]
    return strip(f)


# ---- the Sounds mode tile ------------------------------------------------------------------------------------------
def tile_art(w=810, h=330):
    """Background for the Sounds mode tile: the specimen, large, on culture green running into teal."""
    import specimen
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    u, v = xx / w, yy / h
    a, b, c = (np.array(k, np.float32) for k in ((16, 96, 68), (22, 120, 116), (150, 110, 40)))
    rgb = a[None, None, :] * (1 - u)[:, :, None] + b[None, None, :] * u[:, :, None]
    rgb = rgb * (1 - 0.40 * v)[:, :, None] + c[None, None, :] * (0.26 * u * v)[:, :, None]
    r = np.sqrt((u - 0.5) ** 2 * 3 + (v - 0.5) ** 2)
    rgb += ((0.5 + 0.5 * np.cos(r * 40)) ** 8 * 12)[:, :, None]
    im = Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8), "RGB").convert("RGBA")
    swing = [0.5 + 0.44 * math.sin(2 * math.pi * (i + 0.5) / 16 + 0.4) * (0.55 + 0.45 * math.cos(6 * math.pi * (i + 0.5) / 16)) for i in range(16)]
    animal = specimen.animal(swing)
    k = 2.5
    animal = animal.resize((int(animal.width * k), int(animal.height * k)), Image.LANCZOS)
    im.alpha_composite(animal, ((w - animal.width) // 2, (h - animal.height) // 2))
    return im.convert("RGB")
