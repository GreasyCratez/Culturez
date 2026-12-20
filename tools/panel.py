"""One ordered contract for Culturez: the parameter list (order and ids are permanent once released), which page and
Q-Link column each parameter is on, and src/cz_params.h for the engine. tools/make_skin.py imports it to draw the skin.

    python tools/panel.py        writes src/cz_params.h and refreshes plugin.json
"""
import json, pathlib

VERSION = "0.2.0"
UID = "Cltz"
DESCRIPTION = ("Scanned-synthesis instrument. Every note strikes a living network of masses and springs with a hammer; "
               "the network keeps moving at its own slow speed while scanners read its shape as a waveform at the "
               "pitch you play, so the tone evolves like something growing. Six scan paths, up to six scanners, FM, "
               "two filters, two envelopes, two LFOs, a four-slot modulation matrix, chorus, delay, reverb and a "
               "Mutate button that grows a new culture.")
root = pathlib.Path(__file__).resolve().parents[1]

HAMMERS = ["Pluck", "Bump", "Spike", "Saw", "Square", "Sine", "Twin", "Comb", "Chirp", "Steps", "Noise", "Shards"]
PATHS = ["Line", "Fold", "Skip 3", "Skip 5", "Weave", "Scatter"]
CELLS = ["16", "32", "64", "128"]
LINKS = ["Ring", "String", "Open", "Braid", "Ladder", "Lattice"]
MASSES = ["Even", "Middle", "Ends", "Ramp", "Pairs", "Lumps", "Random"]
HMODES = ["Strike", "Add", "Push"]
SMODES = ["Unison", "Octaves", "Fifths", "Harmonics", "Subs"]
RATIOS = ["0.5", "1", "2", "3", "4", "5", "7"]
SCANMODES = ["Clean", "Raw"]
FTYPES = ["Off", "LP 12", "LP 24", "BP", "HP", "Notch"]
ROUTES = ["Serial", "Parallel"]
LSHAPES = ["Sine", "Triangle", "Saw", "Square", "Steps", "Drift"]
SYNC = ["Free", "8 Bars", "4 Bars", "2 Bars", "1 Bar", "1/2", "1/4", "1/8", "1/16"]
DIVS = ["1/16", "1/8 T", "1/8", "1/8 D", "1/4", "1/4 D", "1/2"]
SRC = ["Off", "LFO 1", "LFO 2", "Mod Env", "Amp Env", "Velocity", "Key", "Wheel", "Pressure", "Random", "Energy"]
DST = ["Off", "Pitch", "Speed", "Tension", "Decay", "Center", "Wild", "Stir", "Path Mix", "Pickup", "Tilt", "FM",
       "Detune", "Scanners", "Cutoff 1", "Cutoff 2", "Reso", "Level", "Pan", "Hammer Pos"]
VOICES = ["Mono", "Legato", "4", "6", "8"]

pages = {}      # page -> list of columns, each (caption, [parameter indices])
params = []     # (id, name, default, lo, hi, unit, kind, choices, decimals)


def page(label):
    global cols
    cols = pages.setdefault(label, [])


def col(caption):
    global slots
    slots = []
    cols.append((caption, slots))


def add(id, name, val, lo=0, hi=100, unit="%", kind="float", choices=None, dec=0):
    slots.append(len(params))
    params.append((id, name, val, lo, hi, unit, kind, choices, dec))


def choice(id, name, opts, index=0):
    add(id, name, index, 0, len(opts) - 1, "", "choice", opts)


def adsr(pre, name, a, d, s, r):
    add(pre + "atk", name + " Attack", a, 1, 8000, "ms", "log")
    add(pre + "dec", name + " Decay", d, 5, 10000, "ms", "log")
    add(pre + "sus", name + " Sustain", s)
    add(pre + "rel", name + " Release", r, 5, 12000, "ms", "log")


# Parameter 0 is the master volume: the MPC nudges parameter 0 on every load. It is drawn on the FX page (TONE).
page("FX")
col("TONE")
add("volume", "Volume", -8, -40, 6, "dB", dec=1)
tone = slots

page("CULTURE")
col("HAMMER")           # what hits the culture
choice("hshape", "Hammer Shape", HAMMERS, 0)
add("hpos", "Hammer Pos", 30)
add("hwidth", "Hammer Width", 35, 1, 100)
add("hforce", "Hammer Force", 80)
col("BODY")             # how the culture moves afterwards
add("speed", "Speed", 180, 1, 4000, "Hz", "log")
add("tension", "Tension", 50)
add("decay", "Decay", 6, 0.05, 60, "s", "log", dec=2)
add("hold", "Hold", 70)
col("SCAN")             # how it is read
choice("path", "Scan Path", PATHS, 1)
add("pathmix", "Path Mix", 0)
add("pickup", "Pickup", 0)
add("tilt", "Tilt", 0, -100, 100)

page("MODEL")
col("NETWORK")
choice("cells", "Cells", CELLS, 2)
choice("links", "Links", LINKS, 0)
choice("mshape", "Mass Shape", MASSES, 0)
add("mamt", "Mass Amount", 0)
col("SPRINGS")
add("center", "Center", 8)
add("soften", "Soften", 15)
add("wild", "Wild", 0)
add("speedkey", "Speed Key", 0)
col("STIR")
add("stir", "Stir", 0)
add("stirrate", "Stir Rate", 0.5, 0.02, 20, "Hz", "log", dec=2)
add("stirmove", "Stir Travel", 30)
col("STRIKE")
choice("hmode", "Hammer Mode", HMODES, 0)
add("spin", "Spin", 0, -100, 100)
add("velforce", "Vel Force", 60)

page("SCAN")
col("SCANNERS")
add("scanners", "Scanners", 1, 1, 6, "", dec=1)
choice("smode", "Scanner Mode", SMODES, 0)
add("detune", "Detune", 20)
add("spread", "Spread", 60)
col("FM")
add("fmamt", "FM Amount", 0)
choice("fmratio", "FM Ratio", RATIOS, 1)
add("fmenv", "FM Env", 0, -100, 100)
choice("scanmode", "Scan Mode", SCANMODES, 0)

page("FILTER")
for n, (typ, cut) in enumerate(((2, 20000), (0, 200)), 1):
    col("FILTER %d" % n)
    choice("f%dtype" % n, "F%d Type" % n, FTYPES, typ)
    add("f%dcut" % n, "F%d Cutoff" % n, cut, 20, 20000, "Hz", "log")
    add("f%dres" % n, "F%d Reso" % n, 10)
    add("f%denv" % n, "F%d Env" % n, 0, -100, 100)
col("ROUTE")
choice("froute", "Filter Route", ROUTES, 0)
add("fkey", "Filter Key", 30)
add("fdrive", "Filter Drive", 0)
add("fvel", "Filter Vel", 0)

page("ENV")
col("AMP ENVELOPE")
adsr("a", "Amp", 4, 1200, 100, 600)
col("MOD ENVELOPE")
adsr("m", "Mod", 4, 700, 0, 500)
for n in (1, 2):
    col("LFO %d" % n)
    add("l%drate" % n, "LFO %d Rate" % n, 2 if n == 1 else 0.2, 0.02, 30, "Hz", "log", dec=2)
    choice("l%dshape" % n, "LFO %d Shape" % n, LSHAPES, 0)
    choice("l%dsync" % n, "LFO %d Sync" % n, SYNC, 0)
    add("l%dfade" % n, "LFO %d Fade" % n, 0, 0, 5000, "ms")

page("MATRIX")
for n, (s, d, a) in enumerate(((7, 1, 0), (8, 14, 0), (1, 0, 0), (2, 0, 0)), 1):
    col("SLOT %d" % n)
    choice("m%dsrc" % n, "Mod %d Source" % n, SRC, s)
    choice("m%ddst" % n, "Mod %d Target" % n, DST, d)
    add("m%damt" % n, "Mod %d Amount" % n, a, -100, 100)

page("FX")
col("CHORUS")
add("chorus", "Chorus", 15)
add("chrate", "Chorus Rate", 0.5, 0.05, 8, "Hz", "log", dec=2)
add("chdepth", "Chorus Depth", 50)
add("width", "Width", 100, 0, 200)
col("DELAY")
add("dmix", "Delay", 0)
choice("dtime", "Delay Time", DIVS, 3)
add("dfb", "Delay Repeat", 40, 0, 95)
add("dtone", "Delay Tone", 60)
col("REVERB")
add("rmix", "Reverb", 25)
add("rsize", "Reverb Size", 60)
add("rdamp", "Reverb Damp", 45)
add("rmod", "Reverb Mod", 30)
slots = tone
add("drive", "Drive", 0)
add("low", "Low", 0, -12, 12, "dB", dec=1)
add("high", "High", 0, -12, 12, "dB", dec=1)
# on screen TONE is the last column, with Volume at the bottom
pages["FX"] = pages["FX"][1:] + [("TONE", tone[1:] + tone[:1])]

page("PLAY")
col("KEYS")
choice("voices", "Voices", VOICES, 4)
add("glide", "Glide", 0, 0, 2000, "ms")
add("bend", "Bend", 2, 1, 24, "st", "int")
add("tune", "Fine Tune", 0, -100, 100, "ct")
col("TOUCH")
add("vellevel", "Vel Level", 40)
add("drift", "Drift", 15)

# Mutate: a touch button and its amount, drawn beside the dish on the CULTURE page (not on a Q-Link).
page("EXTRA")
col("MUTATE")
add("mutate", "Mutate", 0, 0, 1, "", "bool")
add("mutamt", "Mutation", 100)

# Display parameters, appended after the sound: the live picture of the culture. Not on a Q-Link, not automatable,
# no value text. The engine sets them (Culturez.cpp, show()); the skin binds pictures to them.
LIVE = 16
page("LIVE")
col("LIVE")
for i in range(LIVE):
    add("cell%d" % (i + 1), "Cell %d" % (i + 1), 0.5, 0, 1, "")

ID = {p[0]: i for i, p in enumerate(params)}
SOUND = ID["cell1"]      # number of sound parameters (programs set these)
TABS = [("CULTURE", 0, 0), ("MODEL", 1, 0), ("SCAN", 2, 0), ("FILTER", 3, 0), ("ENV", 4, 0), ("MATRIX", 4, 1),
        ("FX", 5, 0), ("PLAY", 5, 1)]       # (page, function key, sub-tab)


def generate():
    p = json.loads((root / "plugin.json").read_text())
    p.update(version=VERSION, uid=UID, url="https://greasy.wtf/cratez", description=DESCRIPTION)
    (root / "plugin.json").write_text(json.dumps(p, indent=2) + "\n")
    enum = ", ".join("k" + a[0] for a in params)
    counts = ("constexpr int kSound = k%s, kLive = %d, kHammers = %d, kPaths = %d, kLinks = %d, kMasses = %d, "
              "kSources = %d, kTargets = %d;" % (params[SOUND][0], LIVE, len(HAMMERS), len(PATHS), len(LINKS),
                                                  len(MASSES), len(SRC), len(DST)))
    src = ["// Written by tools/panel.py: do not edit. The order and the ids are permanent.", "#pragma once",
           '#include "mpc_plugin.h"', "namespace cz {", "enum Param { " + enum + ", Count };", counts,
           "inline mpc::Param descriptor(int i) {", "    switch (i) {"]
    for i, (id, name, v, lo, hi, u, k, c, dec) in enumerate(params):
        a = '%s,%s,%s,"%s"' % (lo, hi, v, u)
        if k in ("float", "log"):
            a += ",%d" % dec
        if k == "choice":
            a = "{" + ",".join(json.dumps(t) for t in c) + "}," + str(v)
        if k == "bool":
            a = "false"
        src.append('    case %d: return mpc::%sParam("%s","%s",%s);' % (i, k, id, name, a))
    (root / "src/cz_params.h").write_text("\n".join(src + ["    default: return {};", "    }", "}", "}"]) + "\n")
    print("panel: %d parameters (%d sound + %d display), %d pages" % (len(params), SOUND, len(params) - SOUND, len(TABS)))


if __name__ == "__main__":
    generate()
