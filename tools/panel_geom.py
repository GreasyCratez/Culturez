"""panel_geom.py - where everything sits on Culturez's eight pages, in final screen pixels (1280 x 628).

The print painter (panel_paint.py), the Blender bake (render_plates.py) and the skin (make_skin.py) all read this one
file, so the art, the hardware and the touch areas cannot drift apart. It needs only panel.py (the parameter contract).

The bake's camera is orthographic and tilted TILT degrees, so a rectangle on the panel stays a rectangle on the screen
and a point of the panel's top lands exactly where it is written here. Only things that stand up shift upwards, by
height * sin(TILT) * PPU pixels (a knob's cap: about 9 px).

The instrument: a satin-black steel panel between two walnut cheeks. Every Q-Link column is a printed frame with an
ivory header tab; in it up to four cells, each a knob on the left, its name in print and its live value in a small
glass read-out. CULTURE adds the porthole (the specimen) and the MUTATE lamp key on the left.
"""
import math

import panel

W, H = 1280, 628
PPU = 100.0
TILT = 15.0
CT = math.cos(math.radians(TILT))    # a circle on the panel is this much flatter on the screen
PANEL_Z = 0.42                    # top of the black panel over the chassis
CHEEK = 36                        # each wooden cheek, in screen pixels
KNOB = (0.33, 0.37)               # skirt radius and height, in units (1 unit = PPU pixels)
CAP = 0.56                        # the black cap's radius, in skirt radii
SWEEP = 270.0                     # a knob's travel in degrees, centred on 12 o'clock

HEADER_Y = 32                     # centre line of the header print
COL_TOP, COL_BOT = 64, 620        # a column's printed frame
TAB_H = 26                        # its header tab
ROW0, PITCH, CELL_H = 98, 129, 124
WIN_H = 42                        # a read-out's glass


def columns_x(page):
    """(x of the first column, column width, gap)."""
    return (470, 250, 8) if page == "CULTURE" else (44, 292, 8)


def cell_rect(page, c, r):
    x0, w, gap = columns_x(page)
    x = x0 + (w + gap) * c
    return (x + 5, ROW0 + PITCH * r, x + w - 5, ROW0 + PITCH * r + CELL_H)


def parts(cell):
    """Where a cell's parts are: knob centre on the panel, the name's left-middle point, the read-out's glass."""
    x0, y0, x1, y1 = cell
    return dict(knob=(x0 + 50, y0 + 66), name=(x0 + 104, y0 + 36), window=(x0 + 100, y0 + 56, x1 - 5, y0 + 56 + WIN_H))


# ---- CULTURE's left side ---------------------------------------------------------------------------------------------
PORT = (253, 244)                 # centre of the porthole
PORT_GLASS = 142                  # radius of the glass
PORT_BEZEL = 164                  # outer radius of the ring
MUT_FRAME = (44, 430, 462, COL_BOT)
MUT_KEY = (60, 484, 212, 594)     # the lamp key's cap (its top face)
MUT_CELL = (222, 474, 457, 474 + CELL_H)

# ---- what is on each page -------------------------------------------------------------------------------------------
SUBTITLE = {
    "CULTURE": "scanned synthesis: strike it, let it move, read it",
    "MODEL": "the culture: its network, springs and what keeps it moving",
    "SCAN": "scanners: how the culture is read as a wave",
    "FILTER": "two filters, in a row or side by side",
    "ENV": "envelopes and LFOs",
    "MATRIX": "modulation: four routes, source to target",
    "FX": "effects",
    "PLAY": "playing",
}
# Notes: (column, lines). A column the page does not have becomes a NOTES frame of its own (first line = its title);
# otherwise the lines go under that column's cells.
NOTES = {
    "MODEL": [(2, ["Stir pushes the culture while", "a key is held; Travel walks", "the push round it."]),
              (3, ["Spin 0: the shape stands and", "beats. Spin 100: it travels", "and shimmers instead."])],
    "SCAN": [(2, ["HOW IT IS READ", "The culture's shape is one", "cycle of the wave. Scanners", "read it at the note's pitch.", "",
                  "Scanners 1-6 fade in one by", "one. Unison detunes them;", "the other modes tune them", "to octaves, fifths, harmonics",
                  "or sub-harmonics.", "", "FM wobbles the scan position", "with a sine at a ratio of", "the note."]),
             (3, ["SCAN MODE", "Clean keeps only harmonics", "that fit the pitch being", "played: no aliasing.", "",
                  "Raw draws straight lines", "between the cells, like the", "first scanned synths:", "gritty and bright.", "",
                  "Path, Path Mix, Pickup and", "Tilt are on the CULTURE", "page."])],
    "FILTER": [(3, ["NOTES", "Type Off takes a filter out", "of the path (and off the", "processor).", "",
                    "Env is the MOD envelope.", "Key 100 % tracks the keys.", "Vel opens both filters with", "harder hits.", "",
                    "Parallel needs both filters", "on; BP + BP there makes", "vowel-like tones."])],
    "MATRIX": [(0, ["Sources include Energy:", "how hard the culture itself", "is moving."]),
               (1, ["Targets reach the culture,", "the scan, pitch, the filters,", "level and pan."]),
               (2, ["Hammer Pos is read when the", "note starts: use Velocity,", "Key or Random with it."]),
               (3, ["Amount is +/-. Pitch at", "100 % is an octave; small", "amounts are fine vibrato."])],
    "PLAY": [(1, ["Vel Force (MODEL page) sets", "how much harder a hard hit", "strikes. Drift lets the", "pitch wander a little."]),
             (2, ["HOW IT WORKS", "Every note has a culture:", "masses joined by springs.", "", "1  The HAMMER strikes it.",
                  "2  The BODY keeps it moving,", "    slowly, at Speed.", "3  SCAN reads its shape as", "    the waveform, at the",
                  "    pitch you play.", "", "So the tone is alive: it", "changes as the culture", "moves. Hold keeps the level",
                  "up while it does."]),
             (3, ["TRY THIS", "Turn Speed: slow cultures", "breathe, fast ones ring like", "metal.", "",
                  "Turn Hold down for plucks", "and bells that die away,", "up for pads.", "",
                  "MUTATE grows a new culture", "and leaves your filters,", "envelopes and effects alone.", "Mutation sets how far."])],
}
PREFIX = ("Mod 1 ", "Mod 2 ", "Mod 3 ", "Mod 4 ", "LFO 1 ", "LFO 2 ", "Hammer ", "Scan ", "Mass ", "Stir ", "FM ", "F1 ", "F2 ",
          "Filter ", "Amp ", "Mod ", "Chorus ", "Delay ", "Reverb ", "Scanner ")
ICONS = {"hshape": "hshape", "path": "path", "links": "links", "mshape": "mshape", "l1shape": "lshape", "l2shape": "lshape",
         "f1type": "ftype", "f2type": "ftype"}
PAGES = [t[0] for t in panel.TABS]


def short(i):
    """A cell's printed name drops the column's own word: 'Amp Attack' under AMP ENVELOPE reads 'ATTACK'."""
    n = panel.params[i][1]
    for pre in PREFIX:
        if n.startswith(pre) and len(n) > len(pre):
            n = n[len(pre):]
            break
    return n.upper()


def columns(page):
    """[(caption, frame rectangle, [(parameter index, cell rectangle)])] for a page's Q-Link columns."""
    x0, w, gap = columns_x(page)
    out = []
    for c, (caption, ids) in enumerate(panel.pages[page]):
        x = x0 + (w + gap) * c
        out.append((caption, (x, COL_TOP, x + w, COL_BOT), [(i, cell_rect(page, c, r)) for r, i in enumerate(ids)]))
    return out


def cells(page):
    """Every knob cell of a page: (parameter index, cell rectangle), MUTATE's amount included."""
    out = [q for _, _, col in columns(page) for q in col]
    if page == "CULTURE":
        out.append((panel.ID["mutamt"], MUT_CELL))
    return out


def notes(page):
    """(frame rectangle or None, title or None, x, first baseline y, lines) for each block of notes."""
    x0, w, gap = columns_x(page)
    n = len(panel.pages[page])
    out = []
    for c, lines in NOTES.get(page, []):
        x = x0 + (w + gap) * c
        if c >= n:
            out.append(((x, COL_TOP, x + w, COL_BOT), lines[0], x + 16, COL_TOP + 58, lines[1:]))
        else:
            rows = len(panel.pages[page][c][1])
            out.append((None, None, x + 16, ROW0 + PITCH * rows + 22, lines))
    return out
