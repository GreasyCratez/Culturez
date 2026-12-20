"""panel_paint.py - the silk-screen print on Culturez's black panel, one picture per page, drawn from code.

    python tools/panel_paint.py          writes tools/chassis/print_<page>.png (3 x screen pixels) and print_key.png

Ivory ink on satin black: the Greasy.wtf mark and the CULTUREZ wordmark in the header, a thin frame with an ivory
header tab round every Q-Link column, a ring of scale marks round every knob, the names, the notes, and on CULTURE the
sixteen cell marks round the porthole. One accent, culture green, for the rule under the header and the bipolar zeros.
Original lettering; no maker's marks but our own.
"""
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gc_mark  # noqa: E402
import panel  # noqa: E402
import panel_geom as G  # noqa: E402

S = 3
PANEL = (25, 26, 28)
IVORY = (236, 230, 212)
SOFT = (168, 165, 154)
GREEN = (126, 226, 150)
AMBER = (240, 192, 104)
OUT = os.path.join(HERE, "chassis")


def font(size, kind="semi"):
    name = {"semi": "BarlowSemiCondensed-SemiBold.ttf", "medium": "BarlowSemiCondensed-Medium.ttf",
            "black": "TitilliumWeb-Black.ttf", "bold": "TitilliumWeb-Bold.ttf"}[kind]
    return ImageFont.truetype(os.path.join(HERE, "fonts", name), int(round(size * S)))


def text(d, x, y, s, size, fill=IVORY, anchor="lm", track=0.0, kind="semi"):
    """Text at screen pixel x, y. Returns its width in screen pixels."""
    f = font(size, kind)
    if not track:
        d.text((x * S, y * S), s, font=f, fill=fill, anchor=anchor)
        return f.getlength(s) / S
    w = sum(f.getlength(c) for c in s) / S + track * (len(s) - 1)
    cx = x - w / 2.0 if anchor[0] == "m" else x - w if anchor[0] == "r" else x
    for c in s:
        d.text((cx * S, y * S), c, font=f, fill=fill, anchor="l" + anchor[1])
        cx += f.getlength(c) / S + track
    return w


def frame(d, box, title):
    """A thin rounded frame; its title sits in an ivory tab at the top left, dark letters on light."""
    x0, y0, x1, y1 = box
    d.rounded_rectangle([x0 * S, y0 * S, x1 * S, y1 * S], radius=9 * S, outline=SOFT, width=int(1.4 * S))
    f = font(19)
    w = sum(f.getlength(c) for c in title) / S + 1.8 * (len(title) - 1)
    d.rounded_rectangle([x0 * S, y0 * S, (x0 + w + 30) * S, (y0 + G.TAB_H) * S], radius=9 * S, fill=IVORY)
    d.rectangle([x0 * S, (y0 + 12) * S, (x0 + 12) * S, (y0 + G.TAB_H) * S], fill=IVORY)          # square where it meets the frame
    d.rectangle([(x0 + w + 18) * S, y0 * S, (x0 + w + 30) * S, (y0 + 12) * S], fill=IVORY)
    text(d, x0 + 15, y0 + G.TAB_H / 2.0 - 0.5, title, 19, PANEL, "lm", 1.8)


def scale(d, x, y, bipolar, steps=0):
    """Scale marks round a knob: eleven (the ends and the middle longer), or one per choice of a short list."""
    r = G.KNOB[0] * G.PPU
    n = steps if 2 <= steps <= 9 else 11
    for i in range(n):
        a = math.radians(-G.SWEEP / 2 + G.SWEEP * i / (n - 1))
        major = i in (0, n - 1) or (n % 2 == 1 and i == n // 2) or steps
        r0, r1 = r + 5, r + (12 if major else 9.5)
        p = [(x + q * math.sin(a), y - q * math.cos(a)) for q in (r0, r1)]
        col = GREEN if bipolar and n % 2 == 1 and i == n // 2 else IVORY if major else SOFT
        d.line([(p[0][0] * S, p[0][1] * S), (p[1][0] * S, p[1][1] * S)], fill=col, width=int((2.2 if major else 1.5) * S))


def wordmark(d, x, y):
    """CULTUREZ: heavy, wide-set letters. Returns the right edge."""
    return x + text(d, x, y, "CULTUREZ", 31, IVORY, "lm", 5.5, "black")


def header(im, d, page):
    gc_mark.stamp(im, 64 * S, int((G.HEADER_Y - 100 / gc_mark.ASPECT / 2) * S), 100 * S, IVORY)
    x = wordmark(d, 182, G.HEADER_Y - 1) + 22
    d.line([x * S, (G.HEADER_Y - 14) * S, x * S, (G.HEADER_Y + 14) * S], fill=SOFT, width=int(1.4 * S))
    text(d, x + 20, G.HEADER_Y, G.SUBTITLE[page], 22, SOFT, "lm", 0.4, "medium")
    w = text(d, G.W - 74, G.HEADER_Y, page, 22, IVORY, "rm", 3.2)
    d.rounded_rectangle([(G.W - 74 - w - 30) * S, (G.HEADER_Y - 5) * S, (G.W - 74 - w - 14) * S, (G.HEADER_Y + 5) * S], radius=5 * S, fill=GREEN)
    d.line([44 * S, 57 * S, (G.W - 44) * S, 57 * S], fill=(62, 64, 66), width=int(1.2 * S))


def paint(page):
    im = Image.new("RGB", (G.W * S, G.H * S), PANEL)
    d = ImageDraw.Draw(im)
    header(im, d, page)
    for caption, box, col in G.columns(page):
        frame(d, box, caption)
    if page == "CULTURE":
        frame(d, G.MUT_FRAME, "MUTATE")
        cx, cy = G.PORT
        for b in range(panel.LIVE):                       # sixteen cells round the glass, every fourth one long
            a = 2 * math.pi * (b + 0.5) / panel.LIVE
            r0, r1 = G.PORT_BEZEL + 6, G.PORT_BEZEL + (15 if b % 4 == 0 else 11)
            d.line([((cx + r0 * math.sin(a)) * S, (cy - r0 * math.cos(a) * G.CT) * S),
                    ((cx + r1 * math.sin(a)) * S, (cy - r1 * math.cos(a) * G.CT) * S)],
                   fill=IVORY if b % 4 == 0 else SOFT, width=int(2.0 * S))
        text(d, 50, 80, "SPECIMEN", 22, IVORY, "lm", 2.4)
        text(d, 456, 80, "LIVE", 22, GREEN, "rm", 2.4)
        text(d, 50, 406, "x 400", 22, SOFT, "lm", 1.0, "medium")
        text(d, 456, 406, "DARK FIELD", 22, SOFT, "rm", 1.6, "medium")
    for i, cell in G.cells(page):
        p = G.parts(cell)
        par = panel.params[i]
        choices = len(par[7]) if par[6] == "choice" else 0
        scale(d, p["knob"][0], p["knob"][1], par[3] < 0, choices)
        text(d, p["name"][0], p["name"][1], G.short(i) if i != panel.ID["mutamt"] else "MUTATION", 22, IVORY, "lm", 1.5)
    for box, title, x, y, lines in G.notes(page):
        if box:
            frame(d, box, title)
        for line in lines:
            text(d, x, y, line, 22, SOFT, "lm", 0.2, "medium")
            y += 29
    im.save(os.path.join(OUT, "print_%s.png" % page.lower()))


def key_print():
    """The MUTATE lamp key's cap: a green lens with a cell dividing on it and the word, printed dark."""
    kx0, ky0, kx1, ky1 = G.MUT_KEY
    w, h = kx1 - kx0, ky1 - ky0
    im = Image.new("RGB", (w * S, h * S), (58, 190, 118))
    d = ImageDraw.Draw(im)
    for y in range(h * S):                               # lit from inside: brighter in the middle
        t = abs(y / (h * S - 1.0) - 0.5) * 2
        d.line([0, y, w * S, y], fill=tuple(int(a + (b - a) * t * t) for a, b in zip((112, 238, 156), (40, 150, 92))))
    ink = (10, 40, 24)
    cx, cy = w / 2.0, 38
    for dx in (-10, 10):
        d.ellipse([(cx + dx - 13) * S, (cy - 13) * S, (cx + dx + 13) * S, (cy + 13) * S], fill=ink)
    for dx in (-10, 10):
        d.ellipse([(cx + dx - 4.5) * S, (cy - 4.5) * S, (cx + dx + 4.5) * S, (cy + 4.5) * S], fill=(150, 246, 180))
    text(d, cx, 78, "MUTATE", 27, ink, "mm", 2.0, "black")
    im.save(os.path.join(OUT, "print_key.png"))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for page in G.PAGES:
        paint(page)
    key_print()
    print("print: %d pages + the key" % len(G.PAGES))
