"""Culturez factory programs: the source of truth. Writes src/cz_bank.h.

    python tools/bank.py            write the header (uses tools/bank_levels.json when it is there)
    python tools/bank.py --level    read build/levels.txt (written by the probe) and store a Volume for every program
                                    so they all play at about the same loudness, then write the header

A program is a name plus the parameters that differ from the defaults (ids from tools/panel.py; a choice may be given
by its name). Names are moods and lab words, never brands or artists.
"""
import json, sys, pathlib
import panel

root = pathlib.Path(__file__).resolve().parents[1]
TARGET_DB = -19.0       # RMS of the probe's four-note chord (or its one bass note) over three seconds
PEAK_MAX = 0.62         # ... but never a peak above this: plucked programs are quiet on average and loud at the start


def prog(name, **kw):
    v = {}
    for k, x in kw.items():
        assert k in panel.ID, (name, k)
        p = panel.params[panel.ID[k]]
        if isinstance(x, str):
            assert p[6] == "choice" and x in p[7], (name, k, x)
            x = p[7].index(x)
        v[k] = x
    return name, v


def slot(n, src, dst, amt):
    return {"m%dsrc" % n: src, "m%ddst" % n: dst, "m%damt" % n: amt}


OFF = dict(m1amt=0, m2amt=0)         # the default wheel and pressure routings, switched off
DRY = dict(chorus=0, rmix=0, dmix=0)

PROGRAMS = [
    # ---- pads: Hold up, a travelling shape (Spin) so the tone shimmers instead of beating ----
    prog("Petri Dish", hshape="Bump", hpos=30, hwidth=40, speed=120, tension=55, decay=20, hold=100, spin=85, soften=8,
         center=5, scanners=3, detune=18, spread=80, path="Fold", pathmix=35, f1type="LP 24", f1cut=5200, f1res=10,
         aatk=300, arel=1800, chorus=30, rmix=40, l2rate=0.1, **slot(1, "Wheel", "Speed", 60),
         **slot(2, "Pressure", "Cutoff 1", 30), **slot(3, "LFO 2", "Path Mix", 40)),
    prog("Slow Bloom", hshape="Pluck", hpos=22, hwidth=30, speed=40, tension=70, decay=30, hold=100, spin=100, stir=30,
         stirrate=0.15, cells="128", scanners=4, detune=22, spread=90, f1type="LP 12", f1cut=3000, f1env=25, matk=2500,
         msus=100, aatk=1200, arel=3500, rmix=55, rsize=80, chorus=25),
    prog("Agar Strings", hshape="Saw", hwidth=1, speed=90, tension=40, decay=30, hold=100, spin=80, soften=5, scanners=5,
         detune=30, spread=85, f1type="LP 24", f1cut=4200, fkey=45, aatk=180, arel=900, chorus=40, rmix=30,
         **slot(1, "Wheel", "Cutoff 1", 40), **slot(3, "LFO 1", "Pitch", 6), l1rate=5.2, l1fade=600),
    prog("Glass Colony", hshape="Sine", hwidth=30, mshape="Pairs", mamt=50, speed=300, tension=60, decay=25, hold=100,
         spin=40, scanners=3, smode="Octaves", detune=12, tilt=20, aatk=400, arel=2200, rmix=50, rsize=70, chorus=20),
    prog("Tide Pool", hshape="Twin", hwidth=35, links="Ladder", speed=60, tension=50, decay=30, stir=45, stirrate=0.2,
         stirmove=60, hold=100, spin=80, path="Weave", pathmix=40, scanners=2, smode="Fifths", f1type="LP 12", f1cut=2500,
         aatk=500, arel=2500, rmix=50, dmix=20, l1rate=0.13, **slot(3, "LFO 1", "Path Mix", 25)),
    prog("Breathing Wall", hshape="Noise", hwidth=20, cells="128", speed=25, tension=80, decay=40, hold=100, spin=100,
         soften=20, f1type="LP 24", f1cut=1800, f1res=20, scanners=4, detune=26, spread=100, aatk=2000, arel=4000,
         rmix=60, rsize=85, l2rate=0.08, **slot(3, "LFO 2", "Cutoff 1", 30)),
    prog("Choir Of Spores", hshape="Comb", hwidth=30, mshape="Lumps", mamt=60, speed=150, tension=50, decay=30, hold=100,
         spin=70, f1type="BP", f1cut=900, f1res=35, f2type="BP", f2cut=2400, f2res=35, froute="Parallel", fkey=15,
         scanners=3, detune=20, chorus=35, rmix=45, aatk=250, arel=1200, **slot(1, "Wheel", "Cutoff 2", 30)),
    prog("Warm Medium", hshape="Bump", hwidth=60, tilt=-30, speed=70, tension=45, decay=30, hold=100, spin=90,
         scanners=3, detune=25, f1type="LP 24", f1cut=1500, fkey=60, chorus=45, aatk=300, arel=1500, rmix=30),
    prog("Fold Sweep", hshape="Saw", hwidth=20, speed=110, tension=50, decay=30, hold=100, spin=70, path="Fold",
         pathmix=50, scanners=3, detune=16, f1type="LP 24", f1cut=3800, aatk=200, arel=1400, chorus=25, rmix=35,
         l1sync="2 Bars", l1shape="Triangle", **slot(3, "LFO 1", "Path Mix", 50), **slot(4, "LFO 1", "Tilt", 25)),
    # ---- keys and plucks: Hold down, the culture's own dying is the envelope ----
    prog("Wire Harp", hshape="Pluck", hpos=20, hwidth=12, links="String", speed=900, tension=60, decay=2.5, hold=25,
         soften=35, velforce=80, tilt=10, arel=400, rmix=28, dmix=15, chorus=10, **OFF),
    prog("Culture Keys", hshape="Bump", hpos=15, hwidth=25, speed=350, tension=45, decay=3, hold=40, soften=30, spin=30,
         center=10, scanners=2, detune=8, f1type="LP 12", f1cut=6000, fvel=40, velforce=90, chorus=30, chrate=0.9,
         rmix=20, arel=350, **slot(1, "Wheel", "Pitch", 0)),
    prog("Membrane Bell", hshape="Spike", hwidth=10, links="Lattice", mshape="Random", mamt=40, speed=2400, tension=85,
         decay=4, hold=20, soften=10, scanners=2, smode="Octaves", tilt=10, rmix=45, arel=2500, chorus=10, **OFF),
    prog("Glass Slides", hshape="Sine", hwidth=20, mshape="Middle", mamt=50, speed=1400, tension=60, decay=3, hold=30,
         scanners=2, smode="Fifths", dmix=25, dtime="1/8 D", rmix=35, arel=1500, **OFF),
    prog("Kalimba Cell", hshape="Pluck", hpos=18, hwidth=8, cells="16", speed=1200, tension=70, decay=2.2, hold=15,
         soften=25, f1type="LP 12", f1cut=5000, velforce=85, rmix=22, dmix=18, chorus=8, arel=500, **OFF),
    prog("Felt Organism", hshape="Bump", hpos=12, hwidth=45, links="String", speed=500, tension=50, decay=2.5, hold=35,
         soften=45, tilt=-15, f1type="LP 24", f1cut=3500, fvel=50, fkey=50, velforce=100, rmix=25, chorus=12,
         arel=450, **OFF),
    prog("Plucked Petri", hshape="Pluck", hmode="Push", speed=700, tension=55, decay=1.5, hold=20, path="Skip 3",
         pathmix=30, f1type="LP 24", f1cut=900, f1env=60, f1res=20, mdec=250, arel=200, dmix=22, rmix=18, **OFF),
    prog("Energy Wah", hshape="Pluck", hwidth=20, speed=600, tension=60, decay=2, hold=80, soften=15,
         f1type="LP 24", f1cut=350, f1res=45, fkey=40, arel=500, rmix=22, dmix=15,
         **slot(1, "Energy", "Cutoff 1", 85), **slot(2, "Pressure", "Cutoff 1", 30)),
    # ---- bells and metal: the culture moves at audio speed, so the harmonics split ----
    prog("Mitosis Bells", hshape="Twin", hwidth=15, speed=3200, tension=90, mshape="Pairs", mamt=70, decay=6, hold=30,
         scanners=3, smode="Harmonics", rmix=50, rsize=75, arel=3000, chorus=10, **OFF),
    prog("Tuning Forks", hshape="Sine", hwidth=1, speed=600, tension=30, center=40, decay=10, hold=20, scanners=2,
         detune=5, rmix=40, arel=2500, chorus=15, **OFF),
    prog("Iron Lung", hshape="Square", hwidth=20, links="Braid", speed=2000, tension=75, wild=40, decay=8, hold=60,
         scanmode="Raw", f1type="LP 24", f1cut=2500, f1res=25, f1env=30, mdec=900, fdrive=30, rmix=30, arel=900,
         scanners=2, detune=10, **OFF),
    # ---- bass ----
    prog("Gut Bass", voices="Legato", glide=30, hshape="Pluck", hpos=25, hwidth=30, cells="32", speed=500, tension=55,
         decay=1.8, hold=50, soften=30, tilt=-10, f1type="LP 24", f1cut=700, f1res=20, f1env=45, mdec=220, fkey=50,
         fdrive=20, spread=0, arel=160, **DRY, **OFF),
    prog("Sub Culture", voices="Mono", hshape="Bump", hwidth=70, cells="16", speed=60, tension=40, decay=30, hold=100,
         spin=100, scanners=2, smode="Subs", spread=0, f1type="LP 24", f1cut=400, fkey=40, arel=140, **DRY, **OFF),
    prog("Acid Bath", voices="Legato", glide=60, hshape="Saw", hwidth=1, speed=250, tension=50, decay=30, hold=100,
         spin=100, f1type="LP 24", f1cut=500, f1res=72, f1env=55, mdec=200, fdrive=40, fkey=40, spread=0, arel=120,
         dmix=15, chorus=0, rmix=5, **slot(1, "Wheel", "Cutoff 1", 50), m2amt=0),
    prog("Rubber Vein", voices="Mono", hshape="Square", hwidth=1, cells="32", speed=800, tension=80, decay=0.8, hold=60,
         f1type="LP 24", f1cut=900, f1res=15, f1env=50, mdec=180, fkey=50, spread=0, arel=120, **DRY, **OFF),
    # ---- leads ----
    prog("Spore Lead", voices="Legato", glide=50, hshape="Saw", hwidth=1, speed=400, tension=50, decay=30, hold=100,
         spin=100, scanners=2, detune=12, spread=15, f1type="LP 24", f1cut=3500, f1res=25, fkey=60, arel=200, dmix=22, rmix=20,
         l1rate=5.5, l1fade=400, **slot(1, "Wheel", "Cutoff 1", 40), **slot(3, "LFO 1", "Pitch", 9)),
    prog("Phage Lead", voices="Legato", glide=40, hshape="Sine", hwidth=1, speed=300, decay=30, hold=100, spin=100,
         fmamt=45, fmratio="2", fmenv=40, mdec=600, msus=20, arel=200, dmix=20, rmix=22, chorus=20,
         **slot(1, "Wheel", "FM", 50), **slot(2, "Pressure", "FM", 40)),
    # ---- textures and motion ----
    prog("Primordial Soup", hshape="Noise", hwidth=40, path="Scatter", pathmix=60, wild=55, stir=60, stirrate=1.2,
         stirmove=80, speed=500, tension=60, decay=20, hold=100, cells="128", scanmode="Raw", f1type="LP 12", f1cut=3000,
         scanners=3, smode="Fifths", rmix=55, dmix=30, aatk=400, arel=2500, l1rate=0.3, **slot(3, "LFO 1", "Cutoff 1", 40)),
    prog("Wild Type", hshape="Shards", hwidth=30, wild=70, links="Lattice", speed=1800, tension=70, decay=15, hold=100,
         scanners=2, detune=14, f2type="HP", f2cut=300, rmix=40, dmix=25, arel=1200,
         **slot(3, "Random", "Hammer Pos", 100)),
    prog("Pulse Colony", hshape="Steps", hwidth=40, speed=200, tension=50, decay=30, hold=100, spin=60, scanners=2,
         detune=10, f1type="LP 24", f1cut=700, f1res=30, fkey=40, l1sync="1/8", l1shape="Saw", dmix=30, dtime="1/8 D",
         rmix=20, arel=300, **slot(3, "LFO 1", "Cutoff 1", 55)),
    prog("Stirred Slowly", hshape="Chirp", hwidth=40, speed=150, tension=55, decay=30, hold=100, stir=45, stirrate=0.4,
         stirmove=50, spin=70, scanners=3, detune=20, f1type="LP 24", f1cut=3200, aatk=350, arel=1800, chorus=30,
         rmix=42, l2sync="1 Bar", l2shape="Triangle", **slot(3, "LFO 2", "Speed", 40)),
    # ---- where it came from, and a clean start ----
    prog("Haptic Rate", hshape="Pluck", hpos=25, hwidth=30, cells="128", path="Line", speed=15, tension=65, decay=8,
         hold=0, soften=10, center=10, scanmode="Raw", f1type="Off", rmix=30, chorus=0, arel=600, **OFF),
    prog("Clean Culture", hshape="Pluck", hold=70, f1type="Off", spread=0, drift=0, arel=300, **DRY, **OFF),
]


def main():
    levels_file = root / "tools/bank_levels.json"
    levels = json.loads(levels_file.read_text()) if levels_file.exists() else {}
    if "--level" in sys.argv:
        import math
        for line in (root / "build/levels.txt").read_text().splitlines():
            parts = line.split("\t")
            if len(parts) < 4 or parts[0] != "LEVEL":
                continue
            name, rms, peak = parts[1], float(parts[2]), float(parts[3])
            now = levels.get(name, panel.params[0][2])
            step = min(TARGET_DB - rms, 20 * math.log10(PEAK_MAX / max(peak, 1e-6)))
            levels[name] = round(max(-30.0, min(3.0, now + step)), 1)
        levels_file.write_text(json.dumps(levels, indent=1) + "\n")
    names = [n for n, _ in PROGRAMS]
    assert len(set(names)) == len(names)
    out = ["// Written by tools/bank.py: do not edit.", "#pragma once", '#include "cz_params.h"', "namespace cz {",
           "struct BankValue { int id; float value; };", "struct BankProgram { const char* name; int count; BankValue values[48]; };",
           "static const BankProgram factoryBank[] = {"]
    for name, v in PROGRAMS:
        v = dict(v)
        if name in levels:
            v["volume"] = levels[name]
        for k, x in v.items():
            _, _, _, lo, hi, _, _, _, _ = panel.params[panel.ID[k]]
            assert lo <= x <= hi, (name, k, x)
        assert len(v) <= 48 and len(name) <= 24, name
        items = ", ".join("{k%s, %gf}" % (k, x) if isinstance(x, float) and x != int(x) else "{k%s, %d}" % (k, x)
                          for k, x in v.items())
        out.append('    {"%s", %d, {%s}},' % (name, len(v), items))
    out += ["};", "}"]
    (root / "src/cz_bank.h").write_text("\n".join(out) + "\n")
    print("bank: %d programs%s" % (len(PROGRAMS), "" if levels else " (not levelled yet)"))


if __name__ == "__main__":
    main()
