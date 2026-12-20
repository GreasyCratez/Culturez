# GreasyCratez Culturez 0.2.0

![Culturez](docs/screenshots/culturez.png)

Standalone instrument • own skin • standard MIDI • 20 December 2026

A scanned-synthesis instrument for Akai MPC standalones. Every note has a **culture**: a small network of masses joined by springs. A **hammer** strikes it, it keeps
moving by itself at its own slow **Speed**, and **scanners** read its shape as one cycle of the waveform at the pitch
you play. The tone is never still: it changes the way the culture moves, so a held chord breathes, rings or shimmers
without a single LFO.

## Status (honest)

- **Tested on an MPC Key 61 (MPC OS 3.11.0.12) on 2026-12-20 with 0.2.0** (`tested.json`). Not tried on a 64-bit (Gen2)
  MPC or in the MPC desktop software.
- **Built and tested on the PC** (2026-12-20): engine probe (pitch 440.00 Hz, aliasing below -65 dB in Clean
  mode, Hold, every program, display limits, Mutate, retriggering, stress at 44.1 / 48 / 96 kHz), SDK validator
  0 errors, host simulator 19 passed / 0 warnings / 0 failures, preset report PASS, logo check PASS,
  native + arm32 + arm64 builds, previews of all eight pages looked at.
- **0.2.0 is a new skin only** (same engine, parameters and Q-Link map as 0.1.0): the instrument is drawn as a real
  synth, a satin-black printed panel between walnut cheeks with turned knobs and glass read-outs, rendered in 3D.
  The specimen under the porthole is the newest note's culture: sixteen arms that reach and draw in as the culture
  swings. Its nucleus and the small creatures round it move by themselves, so the glass is never still.
- The 32 programs were levelled (-19 dB RMS) by measurement (loudness, peaks, left/right balance, envelope,
  brightness).
- Details not separately checked and worth watching on an MPC: the live specimen (16 pictures moved by the plugin
  about 15 times a second), its seven self-running loops ("animated" film strips of SDK 1.2: if an MPC does not run
  them they stand still, nothing else changes), and the MUTATE key (a touch button that changes about 24 knobs at
  once and tells the MPC about them over a few blocks). The skin's moving pictures unpack to 21 MB on the MPC, so the
  first load takes a moment.
- CPU on the PC: 8 voices of 64 cells use about 1.8 % of one core with one scanner, 2.5 % with three. The heaviest
  setting there is (8 voices, 128 cells, 6 scanners, both filters, Speed 4000 Hz) uses 9.3 %. The MPC's processor is
  several times slower; no hardware CPU figure is claimed. If the MPC's CPU meter climbs: lower **Voices** (PLAY), **Cells**
  (MODEL) or **Scanners** (SCAN).

## Not in this version

- No drawing of your own hammer shapes, mass lists or link tables: the 12 hammers, 7 mass shapes and 6 link layouts
  are built in. No user wavetable or sample import.
- No audio input into the culture, no MPE, no BENT page, no desktop (MPC software) layout: the desktop shows the
  touch pages.
- It does not run on the MPC Sample (instruments do not).

## Install

1. Copy the whole **GreasyCratez - VST - Culturez** folder into **VST2 Plugins** at the top of a drive.
2. The MPC must run **MPC OS 3.10.1 or later**, with Preferences → Enhancements (Beta) → **Enable Enhancements** and
   **External Plugin Support** switched on. Restart with the drive in, then add Culturez to a plugin track.

## Pages (Q-Links are vertical columns of four on every page: top knob = top control)

| Key | Page | Columns |
| --- | --- | --- |
| 1 | **CULTURE** | The porthole shows the newest note's culture, live. **MUTATE** (touch) grows a new culture; **Mutation** is how far it goes. **HAMMER** Shape, Pos, Width, Force · **BODY** Speed, Tension, Decay, Hold · **SCAN** Path, Path Mix, Pickup, Tilt |
| 2 | **MODEL** | **NETWORK** Cells, Links, mass Shape, Amount · **SPRINGS** Center, Soften, Wild, Speed Key · **STIR** Stir, Rate, Travel · **STRIKE** Mode, Spin, Vel Force |
| 3 | **SCAN** | **SCANNERS** Scanners, Mode, Detune, Spread · **FM** Amount, Ratio, Env, Scan Mode |
| 4 | **FILTER** | **FILTER 1** and **FILTER 2** Type, Cutoff, Reso, Env · **ROUTE** Route, Key, Drive, Vel |
| 5 | **ENV** / **MATRIX** (press again) | **AMP** and **MOD** envelopes · **LFO 1**, **LFO 2** Rate, Shape, Sync, Fade · four modulation slots: Source, Target, Amount |
| 6 | **FX** / **PLAY** (press again) | **CHORUS**, **DELAY**, **REVERB**, **TONE** (Drive, Low, High, Volume) · **KEYS** Voices, Glide, Bend, Fine Tune · **TOUCH** Vel Level, Drift |

In the MPC's Program mode the 16 Q-Links are: Hammer Pos / Width / Force / Spin, Speed / Tension / Decay / Hold,
Path Mix / Pickup / Tilt / Scanners, Cutoff 1 / Reso 1 / Attack / Release.

## What the controls do

- **Hammer**: the shape the culture is given when a key goes down (12: from a soft bump to saws, chirps and random
  shapes), where on the culture it lands (**Pos**), how wide it is and how hard (**Force**).
- **Speed** is how fast the culture moves, 1 to 4000 Hz. Slow cultures breathe; fast ones ring like metal.
  **Tension** stiffens the springs (brighter motion), **Decay** is how long the motion lasts, **Hold** keeps the
  loudness up while the culture slowly comes to rest (100 % for pads, low for plucks and bells).
- **Path** is the order the scanners visit the masses (6); **Path Mix** fades from the plain order to it.
  **Pickup** fades from reading positions to reading speeds (brighter, thinner). **Tilt** makes the read darker or
  brighter.
- **Cells** 16 / 32 / 64 / 128 masses. **Links**: Ring, String (fixed ends), Open, Braid, Ladder, Lattice. Mass
  **Shape** and **Amount** make some masses heavier. **Center** pulls every mass home, **Soften** blurs sharp shapes
  away over time, **Wild** makes the springs non-linear (hard hits bend the tone), **Speed Key** makes high notes'
  cultures move faster.
- **Stir** keeps pushing the culture while a key is held, at **Rate**, walking round it with **Travel**.
- **Strike Mode**: Strike (a new note starts a new shape), Add (the hammer adds to the motion that is there), Push
  (the hammer gives speed, not shape: a soft start). **Spin** 0 = the shape stands and its harmonics beat; ±100 = it
  travels round the culture and shimmers at an even level.
- **Scanners** 1 to 6, fading in one by one. Mode: Unison (with **Detune**), Octaves, Fifths, Harmonics, Subs.
  **FM** wobbles the scan position with a sine at **Ratio** times the note. **Scan Mode** Clean keeps only the
  harmonics that fit the pitch (no aliasing); Raw draws straight lines between the cells, gritty like the first
  scanned synths.
- **Matrix** sources: LFO 1, LFO 2, Amp Env, Mod Env, Velocity, Key, Wheel, Pressure, Random, **Energy** (how hard
  the culture is moving). 20 targets, from Speed and Tension to Cutoff, Pan and Scanners.
- **MUTATE** re-rolls only the culture (hammer, body, scan, network, springs, stir, spin, scanners, FM). Filters,
  envelopes, matrix, effects and Volume stay, so a mutated sound still sits in your track.

## Programs (32)

Pads: Petri Dish, Slow Bloom, Agar Strings, Glass Colony, Tide Pool, Breathing Wall, Choir Of Spores, Warm Medium,
Fold Sweep · Keys and plucks: Wire Harp, Culture Keys, Membrane Bell, Glass Slides, Kalimba Cell, Felt Organism,
Plucked Petri, Energy Wah, Mitosis Bells, Tuning Forks, Iron Lung · Bass: Gut Bass, Sub Culture, Acid Bath, Rubber
Vein · Leads: Spore Lead, Phage Lead · Motion: Primordial Soup, Wild Type, Pulse Colony, Stirred Slowly, Haptic Rate,
Clean Culture.

## Build

    python tools/build_all.py [--wav]

needs the MPC Plugin SDK 1.2 two folders up (or `MPC_SDK`), Pillow and NumPy. It runs the parameter contract
(`tools/panel.py`), the bank (`tools/bank.py`), the engine probe (`tests/probe.cpp`), draws the skin's live parts onto the baked panel plates (`tools/make_skin.py`, `tools/specimen.py`, `tools/art.py`), builds
native + arm32 + arm64, runs the host simulator and the preset report check, and packages
`dist/culturez-0.2.0-mpc.zip`.

The panel plates in `tools/chassis/` are baked art and are only remade when the layout changes (needs Blender 5):

    python tools/panel_paint.py
    blender -b -P tools/render_plates.py -- --page CULTURE      (and MODEL, SCAN, FILTER, ENV, MATRIX, FX, PLAY)

Every position is in `tools/panel_geom.py`, which the print, the Blender scene and the skin all read.

## Changes

- **0.2.0**: first public release. A new skin drawn as a real synth: a satin-black printed panel between walnut cheeks
  with turned knobs and glass read-outs, rendered in 3D, with a live specimen under the porthole and the Greasy.wtf
  mark. 114 parameters (98 sound + 16 display), 32 programs, eight pages, MUTATE.

## Contact

Found a bug? Open an issue here with the plugin version, your MPC model and MPC OS version.
Anything else: [support@greasy.wtf](mailto:support@greasy.wtf). New releases and announcements:
[Discord](https://greasy.wtf/discord). Made something with it? We love being tagged:
[X @GreasyCratez](https://x.com/GreasyCratez) · [Instagram @greasy.wtf](https://instagram.com/greasy.wtf) ·
[Reddit u/GreasyCratez](https://www.reddit.com/user/GreasyCratez/),
or post it in #show-and-tell on [Discord](https://greasy.wtf/discord).
All GreasyCratez plugins: [greasy.wtf/cratez](https://greasy.wtf/cratez).

## Licence and credits

MIT (see LICENSE), Copyright (c) 2026 GreasyCratez. All DSP is written for this plugin from the published idea of scanned synthesis (Verplank,
Mathews and Shaw, 2000); no code, tables or presets from any other product. Fonts: Barlow Semi Condensed and
Titillium Web (SIL OFL). Not affiliated with or endorsed by the maker of any synthesizer.
