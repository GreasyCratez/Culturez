// Culturez engine probe: runs the real plugin class with no host.   build/probe [--wav]
// Checks pitch, that Clean mode does not alias, what Hold does, every factory program (finite, bounded, audible,
// balanced left/right, ends after release), the live display's limits, Mutate (never touches filters or effects, a
// load is not a press, 300 cultures stay finite), re-struck notes, a random-parameter stress run at three sample
// rates and block sizes from 1 to 512, and prints how fast it runs. Writes build/levels.txt for tools/bank.py --level.
#define GC_PLUGIN_ENTRY(X)
#include "../src/Culturez.cpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
using E = mpc::MidiEvent;
using Clock = std::chrono::steady_clock;

static void check(bool ok, const char* label) {
    if (!ok) { std::fprintf(stderr, "FAIL %s\n", label); std::exit(1); }
}
static Culturez* plugin;
static float L[512], R[512], *out[] = {L, R};
static double rate = 44100, spent = 0, bpm = 120;
static long rendered = 0;
static std::vector<float> tape;      // interleaved, when recording
static bool record = false;

static void block(int n, std::initializer_list<E> events = {}) {
    mpc::ProcessContext c;
    c.outputs = out; c.numOutputs = 2; c.numFrames = n;
    c.midi = events.begin(); c.numMidiEvents = int(events.size());
    c.sampleRate = rate;
    c.transport.tempoValid = true; c.transport.bpm = bpm;
    auto start = Clock::now();
    plugin->process(c);
    spent += std::chrono::duration<double>(Clock::now() - start).count();
    rendered += n;
    for (int j = 0; j < n; j++) {
        check(std::isfinite(L[j]) && std::isfinite(R[j]), "finite");
        check(std::fabs(L[j]) <= 1.0f && std::fabs(R[j]) <= 1.0f, "bounded");
        if (record) { tape.push_back(L[j]); tape.push_back(R[j]); }
    }
}
static void fresh(int program) {
    delete plugin;
    plugin = new Culturez();
    plugin->prepare(rate, 512);
    plugin->setProgram(program);
    plugin->reset();
}
static void setp(int id, float v) { plugin->set(id, v); }
static void wav(const char* path) {
    FILE* f = std::fopen(path, "wb");
    check(f, "wav file");
    uint32_t bytes = uint32_t(tape.size() * 2), sr = uint32_t(rate);
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 4, 1, f); u32(36 + bytes); std::fwrite("WAVEfmt ", 8, 1, f); u32(16); u16(1); u16(2);
    u32(sr); u32(sr * 4); u16(4); u16(16); std::fwrite("data", 4, 1, f); u32(bytes);
    for (float s : tape) { int16_t v = int16_t(std::lround(clampf(s, -1, 1) * 32767)); std::fwrite(&v, 2, 1, f); }
    std::fclose(f);
}
static int programCalled(const char* name) {
    for (int i = 0; i < plugin->numPrograms(); i++)
        if (!std::strcmp(plugin->programName(i), name)) return i;
    check(false, name);
    return 0;
}
// A bare culture: no filters, no effects, one scanner, nothing moving the pitch.
static void bare() {
    fresh(programCalled("Petri Dish"));
    setp(kf1type, 0); setp(kf2type, 0); setp(kchorus, 0); setp(kdmix, 0); setp(krmix, 0); setp(kdrive, 0);
    setp(kscanners, 1); setp(kdrift, 0); setp(kvolume, -6); setp(kwidth, 100); setp(klow, 0); setp(khigh, 0);
    setp(kfmamt, 0); setp(kfmenv, 0); setp(kstir, 0); setp(kpathmix, 0); setp(kpickup, 0); setp(ktilt, 0);
    setp(kwild, 0); setp(kmamt, 0); setp(klinks, 0); setp(kcells, 2); setp(kscanmode, 0); setp(kvelforce, 0);
    for (int q = 0; q < 4; q++) setp(km1amt + 3 * q, 0);
    setp(kaatk, 1); setp(kasus, 100);
}
static double rmsOf(int frames) {
    double e = 0; int n = 0;
    for (int s = 0; s < frames; s += 128) { block(128); for (int i = 0; i < 128; i++, n++) e += L[i] * L[i] + R[i] * R[i]; }
    return 10 * std::log10(e / (2.0 * n) + 1e-30);
}

static void pitch() {
    bare();
    setp(khshape, 5); setp(khwidth, 1); setp(khold, 100); setp(kspeed, 1); setp(kdecay, 60);    // one sine cycle round a ring: it stays a sine
    block(128, {E::noteOn(0, 69, 100)});
    for (int i = 0; i < 40; i++) block(128);
    double first = -1, last = -1; int n = 0; float prev = 0; long pos = 0;
    for (int s = 0; s < 44100; s += 128) {
        block(128);
        for (int i = 0; i < 128; i++, pos++) {
            if (prev <= 0 && L[i] > 0) {
                double t = pos - 1 + (0 - prev) / double(L[i] - prev);
                if (first < 0) first = t; else { last = t; n++; }
            }
            prev = L[i];
        }
    }
    double hz = n ? n * rate / (last - first) : 0;
    std::printf("pitch: A4 plays at %.3f Hz\n", hz);
    check(std::fabs(hz - 440) < 0.3, "A4 = 440 Hz");
}

// Power that is not on a harmonic of the note, against the power that is (Blackman-Harris window, direct DFT at chosen bins).
static int gShape = 3;
static double offHarmonic(int note, bool raw) {
    bare();
    setp(khshape, gShape); setp(khwidth, 1); setp(khold, 100); setp(kspeed, 1); setp(kdecay, 60); setp(kscanmode, raw ? 1 : 0);
    block(128, {E::noteOn(0, note, 100)});
    for (int i = 0; i < 80; i++) block(128);
    const int N = 16384;
    std::vector<double> x(N);
    for (int s = 0; s < N; s += 128) { block(128); for (int i = 0; i < 128; i++) { double a = 2 * 3.14159265358979323846 * (s + i) / N; x[s + i] = L[i] * (0.35875 - 0.48829 * std::cos(a) + 0.14128 * std::cos(2 * a) - 0.01168 * std::cos(3 * a)); } }
    double f0 = 440.0 * std::pow(2.0, (note - 69) / 12.0), on = 0, off = 0;
    for (int b = 8; b < N / 2; b += 1) {
        double hz = b * rate / N, nearest = std::round(hz / f0) * f0;
        bool harmonic = std::fabs(hz - nearest) < 8 * rate / N;
        if (!harmonic && (b % 3)) continue;             // a third of the bins between harmonics is enough
        double re = 0, im = 0, w = 2 * 3.14159265358979323846 * b / N;
        for (int i = 0; i < N; i++) { re += x[i] * std::cos(w * i); im -= x[i] * std::sin(w * i); }
        (harmonic ? on : off) += (re * re + im * im) * (harmonic ? 1 : 3);
    }
    return 10 * std::log10(off / on + 1e-30);
}
static void aliasing() {
    for (int note : {72, 96, 108}) {
        double clean = offHarmonic(note, false), raw = offHarmonic(note, true);
        std::printf("aliasing: note %d, a saw-shaped culture: off-harmonic power %.1f dB (Clean), %.1f dB (Raw)\n", note, clean, raw);
        check(clean < -60, "Clean mode stays on the harmonics");
    }
}

static void holdAndDecay() {
    bare();
    setp(khold, 100); setp(kdecay, 0.5f); setp(kspeed, 300);
    block(128, {E::noteOn(0, 57, 100)});
    double a = rmsOf(int(0.3 * rate)); rmsOf(int(3 * rate)); double b = rmsOf(int(0.3 * rate));
    std::printf("hold: at 100 %% the level moves %.1f dB in 3.6 s", b - a);
    check(std::fabs(b - a) < 3, "Hold 100 keeps the level");
    bare();
    setp(khold, 0); setp(kdecay, 0.5f); setp(kspeed, 300);
    block(128, {E::noteOn(0, 57, 100)});
    a = rmsOf(int(0.3 * rate)); rmsOf(int(3 * rate)); b = rmsOf(int(0.3 * rate));
    std::printf(", at 0 %% it falls %.1f dB\n", a - b);
    check(a - b > 30, "Hold 0 lets the culture die away");
}

static void programs(bool wavs) {
    FILE* levels = std::fopen("build/levels.txt", "w");
    check(levels, "build/levels.txt");
    int count = plugin->numPrograms();
    for (int index = 0; index < count; index++) {
        fresh(index);
        std::string name = plugin->programName(index);
        bool mono = plugin->get(kvoices) < 1.5f;
        double eL = 0, eR = 0, tail = 0, early = 0, late = 0; float peak = 0;
        const int hold = int(3.0 * rate), total = int(5.0 * rate);
        record = wavs; tape.clear();
        for (int s = 0; s < total; s += 128) {
            if (s == 0 && mono) block(128, {E::noteOn(0, 36, 100)});
            else if (s == 0) block(128, {E::noteOn(0, 48, 100), E::noteOn(0, 55, 100), E::noteOn(0, 60, 100), E::noteOn(0, 64, 100)});
            else if (mono && s / 128 == hold / 256) block(128, {E::noteOn(0, 41, 100), E::noteOff(0, 36)});   // a second note: one
            // steady low tone against its own echo says more about the echo than about the program's balance
            else if (s / 128 == hold / 128) block(128, {E::noteOff(0, 41), E::noteOff(0, 36), E::noteOff(0, 48), E::noteOff(0, 55), E::noteOff(0, 60), E::noteOff(0, 64)});
            else block(128);
            if (s < hold)
                for (int i = 0; i < 128; i++) {
                    double e = L[i] * L[i] + R[i] * R[i];
                    eL += L[i] * L[i]; eR += R[i] * R[i];
                    if (s < hold / 6) early += e;
                    if (s >= hold - hold / 6) late += e;
                    peak = std::max(peak, std::max(std::fabs(L[i]), std::fabs(R[i])));
                }
        }
        if (wavs) { wav(("build/demo/" + name + ".wav").c_str()); }
        record = false;
        for (int s = 0; s < int(40 * rate); s += 512) block(512);
        for (int i = 0; i < 512; i++) tail = std::max(tail, double(std::fabs(L[i]) + std::fabs(R[i])));
        double rms = 10 * std::log10((eL + eR) / (2.0 * hold) + 1e-20), bal = 10 * std::log10((eL + 1e-20) / (eR + 1e-20));
        std::printf("%-18s RMS %6.1f dB  peak %5.2f  L-R %+4.1f dB  first/last half second %+5.1f dB  rest %.1e\n", name.c_str(),
                    rms, peak, bal, 10 * std::log10((late + 1e-20) / (early + 1e-20)), tail);
        std::fprintf(levels, "LEVEL\t%s\t%.2f\t%.3f\t%.2f\n", name.c_str(), rms, peak, bal);
        check(rms > -45, "audible");
        check(peak < 0.98f, "under full scale");
        check(std::fabs(bal) < 3.0, "balanced left and right");
        check(tail < 2e-3, "silent 40 s after release");
    }
    std::fclose(levels);
}

static void display() {
    fresh(0);
    float last[Count];
    auto snap = [&] { for (int j = kSound; j < Count; j++) last[j] = plugin->get(j); };
    auto changed = [&] { int n = 0; for (int j = kSound; j < Count; j++) n += plugin->get(j) != last[j]; return n; };
    snap();
    block(128, {E::noteOn(0, 60, 100), E::noteOn(0, 67, 100)});
    for (int s = 0; s < int(1.9 * rate); s += 128) block(128);
    check(changed() == 0, "display quiet for 2 s after a load");
    int most = 0, total = 0;
    for (int s = 0; s < int(4 * rate); s += 128) {
        snap(); block(128); int n = changed(); most = std::max(most, n); total += n;
        for (int j = kSound; j < Count; j++) {
            float f = plugin->get(j) * 24;
            check(std::fabs(f - std::round(f)) < 1e-3f, "display values sit on film-strip frames");
        }
    }
    std::printf("display: %d reports in 4 s of playing, at most %d in a block\n", total, most);
    check(total > 20, "display moves while notes play");
    check(most <= 6 && total <= 4 * 90, "display stays inside its budget");
    block(128, {E::noteOff(0, 60), E::noteOff(0, 67)});
    for (int s = 0; s < int(30 * rate); s += 512) block(512);
    for (int b = 0; b < kLive; b++) check(plugin->get(kcell1 + b) == 0.5f, "cells rest on the centre line in silence");
}

static void mutate() {
    fresh(0);
    block(128);
    float before[Count];
    for (int j = 0; j < Count; j++) before[j] = plugin->get(j);
    for (int s = 0; s < int(3 * rate); s += 128) block(128);
    int moved = 0;
    for (int j = 0; j < kSound; j++) moved += plugin->get(j) != before[j];
    check(moved == 0, "a load is not a press of Mutate");
    int changedTotal = 0;
    for (int press = 0; press < 300; press++) {
        setp(kmutamt, press < 250 ? 100 : 30);
        setp(kmutate, press & 1 ? 0 : 1);
        block(128, {E::noteOn(0, 36 + press % 48, 100)});
        for (int k = 0; k < 30; k++) block(128);
        block(128, {E::noteOff(0, 36 + press % 48)});
        for (int j = 0; j < kSound; j++) {
            bool core = j >= khshape && j <= kfmratio;
            if (j == kmutate || j == kmutamt) continue;
            if (!core) check(plugin->get(j) == before[j], "Mutate leaves filters, envelopes, matrix, effects and volume alone");
            const auto& d = plugin->param(j);
            check(plugin->get(j) >= d.min && plugin->get(j) <= d.max, "mutated values stay in range");
        }
        if (press == 0) for (int j = khshape; j <= kfmratio; j++) changedTotal += plugin->get(j) != before[j];
    }
    std::printf("mutate: one press changed %d of %d culture settings; 300 cultures played, all finite and bounded\n",
                changedTotal, kfmratio - khshape + 1);
    check(changedTotal >= 12, "Mutate changes the culture");
}

static void stress() {
    uint32_t r = 22222;
    auto rnd = [&] { r = r * 1664525u + 1013904223u; return (r >> 8) * (1.0f / 16777216.0f); };
    for (double sr : {44100.0, 48000.0, 96000.0}) {
        rate = sr;
        fresh(0);
        int held[8] = {0};
        for (long s = 0; s < long(12 * sr);) {
            int n = 1 + int(rnd() * rnd() * 511);
            for (int k = 0; k < 6; k++) {
                int j = int(rnd() * kSound);
                const auto& d = plugin->param(j);
                setp(j, d.min + rnd() * (d.max - d.min));
            }
            if (rnd() < 0.02f) plugin->setProgram(int(rnd() * plugin->numPrograms()));
            if (rnd() < 0.004f) plugin->reset();
            int slot = int(rnd() * 8), note = 24 + int(rnd() * 84);
            if (rnd() < 0.5f) {
                if (held[slot]) block(n, {E::noteOff(0, held[slot])});
                else block(n, {E::noteOn(0, note, 1 + int(rnd() * 126), int(rnd() * n)), E::cc(0, 1, int(rnd() * 127)), E::cc(0, 64, rnd() < 0.3f ? 127 : 0)});
                held[slot] = held[slot] ? 0 : note;
            } else block(n);
            s += n;
        }
    }
    rate = 44100;
    std::printf("stress: random parameters, programs, resets and notes at 44.1 / 48 / 96 kHz passed\n");
}

static void retrigger() {
    for (int mode = 0; mode < 3; mode++) {
        fresh(0);
        setp(khmode, float(mode));
        float worst = 0, prev = 0, peak = 0;
        for (int hit = 0; hit < 12; hit++) {
            block(128, {E::noteOn(0, 57, 120)});
            for (int k = 0; k < 20; k++) {
                if (k) block(128);
                for (int i = 0; i < 128; i++) { worst = std::max(worst, std::fabs(L[i] - prev)); peak = std::max(peak, std::fabs(L[i])); prev = L[i]; }
            }
        }
        std::printf("retrigger (%s): largest step %.4f against a peak of %.3f\n", mode == 0 ? "Strike" : mode == 1 ? "Add" : "Push", worst, peak);
        check(worst < 0.3f * peak + 0.02f, "re-struck notes do not pop");
    }
}

static void speed() {
    struct Case { const char* what; float cells, scanners, smode, speed; int f2; };
    for (const Case& c : {Case{"64 cells, 1 scanner", 2, 1, 0, 180, 0}, Case{"64 cells, 3 scanners", 2, 3, 0, 180, 0},
                          Case{"128 cells, 6 harmonic scanners, both filters, Speed 4000", 3, 6, 3, 4000, 2}}) {
        fresh(0);
        setp(kvoices, 4); setp(kcells, c.cells); setp(kscanners, c.scanners); setp(ksmode, c.smode); setp(kspeed, c.speed);
        setp(kf2type, float(c.f2)); setp(kasus, 100); setp(khold, 100);
        block(128);
        std::vector<E> on;
        for (int i = 0; i < 8; i++) on.push_back(E::noteOn(0, 36 + 3 * i, 100));
        mpc::ProcessContext cx;
        cx.outputs = out; cx.numOutputs = 2; cx.numFrames = 128; cx.midi = on.data(); cx.numMidiEvents = 8; cx.sampleRate = rate;
        plugin->process(cx);
        spent = 0; rendered = 0;
        for (int s = 0; s < int(8 * rate); s += 128) block(128);
        std::printf("speed: 8 voices, %s: %.2f %% of one core of this computer (%.0f x real time)\n", c.what,
                    100 * spent / (rendered / rate), rendered / rate / spent);
    }
}

int main(int argc, char** argv) {
    bool wavs = argc > 1 && !std::strcmp(argv[1], "--wav");
    plugin = new Culturez();
    pitch();
    aliasing();
    holdAndDecay();
    programs(wavs);
    display();
    mutate();
    retrigger();
    stress();
    speed();
    std::printf("probe: all checks passed\n");
    return 0;
}
