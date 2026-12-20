"""specimen.py - what lives under Culturez's porthole, drawn from code (Pillow + NumPy).

A heliozoan-like cell seen in dark field: a round body with sixteen arms. Each arm is one cell of the newest note's
culture (the engine's display parameters Cell 1-16, 25 frames each): it reaches out when its part of the culture
swings up and draws in when it swings down, so the animal takes the shape the scanners are reading. A ring network
drawn as a ring.

It is never quite still. Three kinds of picture loop by themselves ("animated" film strips, no parameter, nothing sent
by the plugin): the nucleus beats and its vacuole fills and empties, and a few smaller creatures wander round it. Their
loops have different lengths, so the scene does not visibly repeat.

Layers, back to front (make_skin.py places them):
  field()      the dark field, put into the page picture inside the glass
  wanderers()  small animated strips
  arms()       sixteen strips of 25 frames, each cropped to its own arm
  nucleus()    one animated strip
  glass()      the shade of the ring and a soft glare, on top of everything
All of it is squashed by G.CT in y: the glass is seen at the panel's tilt.
"""
import math

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

import panel_geom as G

R = G.PORT_GLASS
CT = G.CT
N = 16
FRAMES = 25                                 # matches kCellFrames in src/Culturez.cpp
W, H = 2 * R, int(round(2 * R * CT))
CX, CY = W / 2.0, H / 2.0
SS = 3
BODY = 46.0                                 # the cell body's radius
ROOT = 29.0                                 # where an arm starts (under the body's edge)
GREEN = np.array((112, 232, 160), np.float32)
PALE = np.array((214, 255, 228), np.float32)
AMBER = np.array((255, 196, 96), np.float32)
TEAL = np.array((70, 190, 176), np.float32)


def _rand(i):
    x = (i * 2654435761 + 12345) & 0xffffffff
    x ^= x >> 16
    x = (x * 0x7feb352d) & 0xffffffff
    x ^= x >> 15
    return (x & 0xffff) / 65535.0


def pt(r, a, o=0.0):
    """Canvas point at radius r, angle a (0 = up, clockwise), moved o pixels sideways (to the right of the arm)."""
    s, c = math.sin(a), math.cos(a)
    return (CX + r * s + o * c, CY - (r * c - o * s) * CT)


def col(c, a=255):
    return tuple(int(max(0, min(255, v))) for v in c) + (int(max(0, min(255, a))),)


def _over(dst, src):
    dst.alpha_composite(src)
    return dst


def _small(im):
    """Down from the working size, premultiplied so soft edges do not go dark."""
    a = np.asarray(im, np.float32)
    pre = np.dstack([a[..., :3] * a[..., 3:] / 255.0, a[..., 3]])
    sm = np.asarray(Image.fromarray(pre.astype(np.uint8), "RGBA").resize((im.width // SS, im.height // SS), Image.LANCZOS), np.float32)
    al = sm[..., 3:]
    rgb = np.where(al > 0.5, sm[..., :3] * 255.0 / np.maximum(al, 0.5), 0)
    return Image.fromarray(np.dstack([np.clip(rgb, 0, 255), al]).astype(np.uint8), "RGBA")


# ---- the arms ---------------------------------------------------------------------------------------------------
def arm_angle(k):
    return 2 * math.pi * (k + 0.5) / N


def arm_frame(k, f):
    """Arm k at frame f, on the whole canvas at working size (so the caller can crop every frame alike)."""
    t = (f - (FRAMES - 1) / 2.0) / ((FRAMES - 1) / 2.0)               # -1 .. 1, 0 = at rest
    e = abs(t)
    a = arm_angle(k)
    rest = 58.0 + 9.0 * (_rand(k * 7 + 1) - 0.5)
    length = rest * (1.0 + 0.62 * t) if t > 0 else rest * (1.0 + 0.52 * t)
    bend = (_rand(k * 13 + 5) - 0.5) * 16.0                            # each arm has a lean of its own
    sway = (1 if k % 2 else -1) * 5.5 * t                              # and curls a little as it moves
    n = 26
    centre, left, right = [], [], []
    for i in range(n):
        s = i / (n - 1.0)
        r = ROOT + s * length
        o = bend * s * s + sway * math.sin(math.pi * s)
        hw = 2.4 + 8.0 * (1 - s) ** 1.7
        centre.append(pt(r, a, o))
        left.append(pt(r, a, o - hw))
        right.append(pt(r, a, o + hw))
    S = SS
    up = lambda p: (p[0] * S, p[1] * S)
    poly = [up(p) for p in left] + [up(p) for p in reversed(right)]
    tone = GREEN * (0.50 + 0.50 * e) + PALE * (0.10 + 0.30 * e)
    im = Image.new("RGBA", (W * S, H * S))
    glow = Image.new("RGBA", (W * S, H * S))
    gd = ImageDraw.Draw(glow)
    gd.polygon(poly, fill=col(GREEN, 70 + 110 * e))
    tip = centre[-1]
    tr = 4.2 + 2.0 * e
    gd.ellipse([(tip[0] - tr * 2.1) * S, (tip[1] - tr * 2.1) * S, (tip[0] + tr * 2.1) * S, (tip[1] + tr * 2.1) * S],
               fill=col(GREEN * (1 - max(t, 0)) + AMBER * max(t, 0), 60 + 130 * e))
    im = _over(im, glow.filter(ImageFilter.GaussianBlur(4.0 * S)))
    body = Image.new("RGBA", (W * S, H * S))
    d = ImageDraw.Draw(body)
    d.polygon(poly, fill=col(tone * 0.55, 74 + 40 * e))                # the membrane's sheet
    d.line([up(p) for p in left], fill=col(tone, 170 + 70 * e), width=int(1.3 * S), joint="curve")
    d.line([up(p) for p in right], fill=col(tone, 170 + 70 * e), width=int(1.3 * S), joint="curve")
    d.line([up(p) for p in centre], fill=col(PALE, 120 + 110 * e), width=int(1.1 * S), joint="curve")      # the stiff rod inside
    for j, s0 in enumerate((0.34, 0.58, 0.80)):                        # grains carried along the arm
        s = min(0.94, s0 + 0.10 * t)
        i = int(s * (n - 1))
        q = centre[i]
        gr = 1.5 + 0.7 * _rand(k * 3 + j)
        d.ellipse([(q[0] - gr) * S, (q[1] - gr) * S, (q[0] + gr) * S, (q[1] + gr) * S], fill=col(PALE, 150 + 90 * e))
    vc = GREEN * (1 - max(t, 0) * 0.85) + AMBER * max(t, 0) * 0.85     # the bead at the tip warms as the arm reaches
    d.ellipse([(tip[0] - tr) * S, (tip[1] - tr) * S, (tip[0] + tr) * S, (tip[1] + tr) * S], fill=col(vc * (0.55 + 0.45 * e) + PALE * 0.12, 240),
              outline=col(PALE, 200), width=int(0.9 * S))
    d.ellipse([(tip[0] - tr * 0.55) * S, (tip[1] - tr * 0.70) * S, (tip[0] + tr * 0.05) * S, (tip[1] - tr * 0.10) * S], fill=col(PALE, 150 + 90 * e))
    return _over(im, body)


def arm_strip(k):
    """(strip, x, y): arm k's 25 frames cropped to the arm's own box, and where that box sits on the canvas."""
    frames = [_small(arm_frame(k, f)) for f in range(FRAMES)]
    box = None
    for im in frames:
        b = im.getchannel("A").point(lambda v: 255 if v > 3 else 0).getbbox()
        if b:
            box = b if box is None else (min(box[0], b[0]), min(box[1], b[1]), max(box[2], b[2]), max(box[3], b[3]))
    w, h = box[2] - box[0], box[3] - box[1]
    strip = Image.new("RGBA", (w, h * FRAMES))
    for i, im in enumerate(frames):
        strip.paste(im.crop(box), (0, i * h))
    return strip, box[0], box[1]


# ---- the nucleus (animated) -------------------------------------------------------------------------------------
NUC_FRAMES = 60
NUC = 100                                    # its box, centred on the canvas centre


def nucleus_frame(f):
    S = SS
    ph = 2 * math.pi * f / NUC_FRAMES
    beat = 0.5 + 0.5 * math.sin(ph)                                    # 0 .. 1
    im = Image.new("RGBA", (NUC * S, NUC * S))
    c = NUC / 2.0
    put = lambda x, y: ((c + x) * S, (c + y * CT) * S)
    glow = Image.new("RGBA", im.size)
    gd = ImageDraw.Draw(glow)
    gr = 26 + 3 * beat
    gd.ellipse([put(-gr, -gr), put(gr, gr)], fill=col(AMBER, 70 + 60 * beat))
    im = _over(im, glow.filter(ImageFilter.GaussianBlur(6 * S)))
    d = ImageDraw.Draw(im)
    r = 18.5 + 1.3 * beat
    d.ellipse([put(-r, -r), put(r, r)], fill=col((34, 58, 44), 236), outline=col(GREEN * 0.5 + PALE * 0.5, 235), width=int(1.4 * S))
    for j in range(9):                                                 # chromatin: grains that slowly turn
        a = ph * (1 if j % 2 else -1) / 1.0 + j * 2.4
        rr = (5 + 9 * _rand(j * 11 + 3)) * (0.92 + 0.08 * beat)
        g = 1.4 + 1.6 * _rand(j * 5 + 9)
        x, y = rr * math.sin(a), rr * math.cos(a)
        d.ellipse([put(x - g, y - g), put(x + g, y + g)], fill=col(AMBER * 0.75 + PALE * 0.1, 150 + 60 * _rand(j)))
    nr = 6.2 + 1.2 * beat                                              # the nucleolus: the bright heart
    nx, ny = 2.5 * math.sin(ph), 2.0 * math.cos(ph)
    d.ellipse([put(nx - nr, ny - nr), put(nx + nr, ny + nr)], fill=col(AMBER * (0.8 + 0.2 * beat), 255))
    d.ellipse([put(nx - nr * 0.55, ny - nr * 0.65), put(nx + nr * 0.05, ny - nr * 0.05)], fill=col((255, 244, 214), 220))
    # the contractile vacuole, beside the nucleus: fills slowly, empties at once
    v = (f / NUC_FRAMES * 1.0) % 1.0
    vr = 2.0 + 8.5 * (v / 0.86) ** 0.8 if v < 0.86 else 10.5 * (1 - (v - 0.86) / 0.14) ** 2 + 0.5
    vx, vy = 31.0, -23.0
    d.ellipse([put(vx - vr, vy - vr), put(vx + vr, vy + vr)], fill=col((8, 20, 18), 170), outline=col(TEAL * 0.6 + PALE * 0.4, 220), width=int(1.2 * S))
    if vr > 3:
        d.arc([put(vx - vr * 0.62, vy - vr * 0.62), put(vx + vr * 0.62, vy + vr * 0.62)], 200, 280, fill=col(PALE, 170), width=int(1.0 * S))
    return _small(im)


def nucleus():
    strip = Image.new("RGBA", (NUC, NUC * NUC_FRAMES))
    for f in range(NUC_FRAMES):
        strip.paste(nucleus_frame(f), (0, f * NUC))
    return strip, int(round(CX - NUC / 2.0)), int(round(CY - NUC / 2.0))


# ---- the wanderers (animated) -----------------------------------------------------------------------------------
# (kind, centre radius, centre angle in degrees, box w, box h, frames, turns): smaller creatures in the gaps near the rim
WANDERERS = [("rod", 110, 28, 58, 46, 67, 1), ("twin", 114, 118, 50, 50, 53, 1), ("coil", 112, 203, 60, 44, 79, 1),
             ("rod", 106, 292, 54, 50, 71, -1), ("dot", 118, 338, 40, 40, 47, 1), ("dot", 116, 163, 40, 40, 59, -1)]


def wanderer_frame(kind, w, h, f, frames, turn, seed):
    S = SS
    im = Image.new("RGBA", (w * S, h * S))
    ph = 2 * math.pi * f / frames * turn
    ax, ay = w / 2.0 - 11, h / 2.0 - 10
    x = w / 2.0 + ax * math.sin(ph + seed)
    y = h / 2.0 + ay * math.sin(2 * ph + seed * 1.7) * 0.9             # a figure of eight
    dx, dy = ax * math.cos(ph + seed), 2 * ay * math.cos(2 * ph + seed * 1.7) * 0.9
    head = math.atan2(dy * turn, dx * turn)
    wig = 2 * math.pi * f / frames * max(1, round(0.8 * frames / (2 * math.pi)))      # whole turns a loop: no jump at its seam
    glow = Image.new("RGBA", im.size)
    ImageDraw.Draw(glow).ellipse([(x - 7) * S, (y - 7) * S, (x + 7) * S, (y + 7) * S], fill=col(TEAL, 90))
    im = _over(im, glow.filter(ImageFilter.GaussianBlur(3 * S)))
    d = ImageDraw.Draw(im)
    c, s = math.cos(head), math.sin(head)
    P = lambda u, v: ((x + u * c - v * s) * S, (y + (u * s + v * c)) * S)
    tone = TEAL * 0.6 + PALE * 0.4
    if kind == "rod":                                                  # a rod that rows with a tail
        d.line([P(-5, 0), P(5, 0)], fill=col(tone, 215), width=int(4.2 * S))
        for q in (-5, 5):
            d.ellipse([P(q, 0)[0] - 2.1 * S, P(q, 0)[1] - 2.1 * S, P(q, 0)[0] + 2.1 * S, P(q, 0)[1] + 2.1 * S], fill=col(tone, 215))
        tail = [P(-5 - i * 1.6, 2.4 * math.sin(i * 0.9 - wig) * (i / 6.0)) for i in range(7)]
        d.line(tail, fill=col(PALE, 150), width=int(1.0 * S), joint="curve")
        d.ellipse([P(2.4, -0.6)[0] - 1.1 * S, P(2.4, -0.6)[1] - 1.1 * S, P(2.4, -0.6)[0] + 1.1 * S, P(2.4, -0.6)[1] + 1.1 * S], fill=col(PALE, 235))
    elif kind == "twin":                                               # two cells stuck together, tumbling
        for q in (-3.4, 3.4):
            d.ellipse([P(q, 0)[0] - 3.6 * S, P(q, 0)[1] - 3.6 * S, P(q, 0)[0] + 3.6 * S, P(q, 0)[1] + 3.6 * S], fill=col(tone * 0.8, 200),
                      outline=col(PALE, 210), width=int(0.9 * S))
    elif kind == "coil":                                               # a corkscrew
        pts = [P(-9 + i * 1.5, 2.8 * math.sin(i * 1.05 + wig)) for i in range(13)]
        d.line(pts, fill=col(tone, 225), width=int(1.9 * S), joint="curve")
    else:                                                              # a grain that glints
        g = 2.2 + 1.0 * math.sin(ph * 3 + seed)
        d.ellipse([(x - g) * S, (y - g) * S, (x + g) * S, (y + g) * S], fill=col(PALE, 170 + 60 * math.sin(ph * 2 + seed)))
    return _small(im)


def wanderers():
    """[(strip, frames, x, y)] with x, y on the canvas."""
    out = []
    for i, (kind, r, deg, w, h, frames, turn) in enumerate(WANDERERS):
        strip = Image.new("RGBA", (w, h * frames))
        for f in range(frames):
            strip.paste(wanderer_frame(kind, w, h, f, frames, turn, 1.3 * i + 0.4), (0, f * h))
        x, y = pt(r, math.radians(deg))
        out.append((strip, frames, int(round(x - w / 2.0)), int(round(y - h / 2.0))))
    return out


# ---- the still parts ----------------------------------------------------------------------------------------------
def _mask(inset=0.0, ss=SS):
    m = Image.new("L", (W * ss, H * ss), 0)
    ImageDraw.Draw(m).ellipse([inset * ss, inset * CT * ss, (W - inset) * ss - 1, (H - inset * CT) * ss - 1], fill=255)
    return m.resize((W, H), Image.LANCZOS)


def body():
    """The cell body on a clear canvas: a soft glow, the membrane, cytoplasm with grains and a few food vacuoles."""
    S = SS
    big = Image.new("RGBA", (W * S, H * S))
    glow = Image.new("RGBA", big.size)
    gr = BODY + 12
    ImageDraw.Draw(glow).ellipse([(CX - gr) * S, (CY - gr * CT) * S, (CX + gr) * S, (CY + gr * CT) * S], fill=col(GREEN, 95))
    big = _over(big, glow.filter(ImageFilter.GaussianBlur(9 * S)))
    d = ImageDraw.Draw(big)
    d.ellipse([(CX - BODY) * S, (CY - BODY * CT) * S, (CX + BODY) * S, (CY + BODY * CT) * S], fill=col((20, 62, 46), 225),
              outline=col(GREEN * 0.6 + PALE * 0.4, 235), width=int(1.6 * S))
    d.ellipse([(CX - BODY + 4) * S, (CY - (BODY - 4) * CT) * S, (CX + BODY - 4) * S, (CY + (BODY - 4) * CT) * S], outline=col(GREEN, 70), width=S)
    for j in range(46):
        a, rr = _rand(j * 3 + 1) * 2 * math.pi, 23 + 20 * _rand(j * 3 + 2) ** 0.7
        g = 0.8 + 1.5 * _rand(j * 3 + 3)
        x, y = CX + rr * math.sin(a), CY - rr * math.cos(a) * CT
        d.ellipse([(x - g) * S, (y - g) * S, (x + g) * S, (y + g) * S], fill=col(GREEN * 0.7 + PALE * 0.3, 110 + 110 * _rand(j)))
    for j, (a, rr, g) in enumerate(((2.2, 33, 5.5), (3.6, 34, 4.2), (5.1, 32, 6.0), (0.5, 36, 3.6))):
        x, y = CX + rr * math.sin(a), CY - rr * math.cos(a) * CT
        d.ellipse([(x - g) * S, (y - g) * S, (x + g) * S, (y + g) * S], fill=col((10, 30, 24), 200), outline=col(GREEN * 0.8, 170), width=S)
    return _small(big)


def field():
    """The dark field with the cell body in it: goes into the page picture, under everything that moves."""
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    r = np.sqrt((xx - CX) ** 2 + ((yy - CY) / CT) ** 2) / R
    lit = np.clip(1 - r, 0, 1) ** 1.25
    rgb = np.array((3, 7, 7), np.float32)[None, None, :] + lit[..., None] * np.array((14, 44, 36), np.float32)[None, None, :]
    rings = (0.5 + 0.5 * np.cos(r * 30)) ** 8 * np.clip(1.0 - r, 0, 1) * 7.0          # faint growth rings in the medium
    rgb += rings[..., None] * np.array((0.5, 1.3, 1.0), np.float32)[None, None, :]
    rng = np.random.default_rng(7)
    speck = rng.random((H, W)).astype(np.float32)
    rgb += ((speck > 0.992) * 26.0 * np.clip(1.1 - r, 0, 1))[..., None] * np.array((0.7, 1.0, 0.9), np.float32)[None, None, :]
    im = Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8), "RGB").convert("RGBA")
    S = SS
    big = Image.new("RGBA", (W * S, H * S))
    d = ImageDraw.Draw(big)
    ink = (96, 150, 130, 70)
    d.line([(8 * S, CY * S), ((W - 8) * S, CY * S)], fill=ink, width=S)                 # the eyepiece's cross and its scale
    d.line([(CX * S, 8 * CT * S), (CX * S, (H - 8 * CT) * S)], fill=ink, width=S)
    for i in range(-12, 13):
        if i:
            q = i * 10
            t = 5 if i % 5 == 0 else 2.5
            d.line([((CX + q) * S, (CY - t) * S), ((CX + q) * S, (CY + t) * S)], fill=ink, width=S)
            d.line([((CX - t) * S, (CY + q * CT) * S), ((CX + t) * S, (CY + q * CT) * S)], fill=ink, width=S)
    im = _over(im, _small(big))
    im = _over(im, body())
    im.putalpha(_mask(2.0))
    return im


def glass():
    """Over everything: the ring's shade inside the rim and a soft glare, so the animal sits under glass."""
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    dx, dy = (xx - CX) / R, (yy - CY) / (R * CT)
    r = np.sqrt(dx * dx + dy * dy)
    shade = np.clip((r - 0.78) / 0.22, 0, 1) ** 2.2 * 205                               # darker to the rim
    shade += np.clip((r - 0.55) / 0.45, 0, 1) * np.clip(-(dx + dy) * 0.55, 0, 1) * 70   # the ring's shadow, top left
    g1 = np.exp(-(((dx + 0.42) / 0.36) ** 2 + ((dy + 0.50) / 0.13) ** 2) * 1.0)         # a window's reflection, upper left
    g1 *= np.clip(1.02 - r, 0, 1) ** 0.5
    g2 = np.exp(-(((dx - 0.50) / 0.20) ** 2 + ((dy - 0.58) / 0.07) ** 2)) * 0.45
    glare = np.clip((g1 + g2) * 58, 0, 255)
    a = np.clip(shade + glare, 0, 255)
    white = glare / np.maximum(a, 1)
    rgb = np.dstack([white * 226, white * 240, white * 236])
    im = Image.fromarray(np.dstack([rgb, a]).astype(np.uint8), "RGBA")
    al = np.asarray(im.getchannel("A"), np.float32) * np.asarray(_mask(2.0), np.float32) / 255.0
    im.putalpha(Image.fromarray(al.astype(np.uint8), "L"))
    return im


def animal(values, tick=14):
    """The animal alone on a clear canvas (the Sounds mode tile uses it)."""
    im = body()
    for k in range(N):
        im.alpha_composite(_small(arm_frame(k, int(round(max(0.0, min(1.0, values[k])) * (FRAMES - 1))))))
    nuc, nx, ny = nucleus()
    im.alpha_composite(nuc.crop((0, (tick % NUC_FRAMES) * NUC, NUC, (tick % NUC_FRAMES + 1) * NUC)), (nx, ny))
    return im


def compose(values, tick=0):
    """A still of the whole animal for previews: values = sixteen 0..1, tick = how far the loops have run."""
    im = field()
    for strip, frames, x, y in wanderers():
        h = strip.height // frames
        im.alpha_composite(strip.crop((0, (tick % frames) * h, strip.width, (tick % frames + 1) * h)), (x, y))
    for k in range(N):
        f = int(round(max(0.0, min(1.0, values[k])) * (FRAMES - 1)))
        im.alpha_composite(_small(arm_frame(k, f)))
    nuc, nx, ny = nucleus()
    im.alpha_composite(nuc.crop((0, (tick % NUC_FRAMES) * NUC, NUC, (tick % NUC_FRAMES + 1) * NUC)), (nx, ny))
    im.alpha_composite(glass())
    return im


if __name__ == "__main__":
    import sys
    out = sys.argv[1] if len(sys.argv) > 1 else "specimen.png"
    sheet = Image.new("RGBA", (W * 3 + 40, H + 20), (24, 25, 27, 255))
    rest = [0.5] * N
    swing = [0.5 + 0.42 * math.sin(2 * math.pi * (b + 0.5) / 16 + 0.4) * (0.55 + 0.45 * math.cos(2 * math.pi * (b + 0.5) / 16 * 3)) for b in range(N)]
    wild = [0.5 + 0.5 * math.sin(b * 2.3 + 1) for b in range(N)]
    for i, v in enumerate((rest, swing, wild)):
        sheet.alpha_composite(compose(v, i * 17), (10 + i * (W + 10), 10))
    sheet = sheet.resize((sheet.width * 2, sheet.height * 2), Image.LANCZOS)
    sheet.convert("RGB").save(out)
