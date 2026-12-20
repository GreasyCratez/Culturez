// Culturez engine: the culture (a network of masses and springs), the scanners that read it, filters, envelopes,
// LFOs, the modulation matrix and the effects.
// No allocation, locks, files or logging anywhere in here; buffers are members sized in the constructor.
//
// How a voice works (scanned synthesis: two clocks).
//   The slow clock is the culture. N masses (16-128) are joined by springs in one of six layouts. A note strikes them
//   with the hammer (a shape laid over the masses), and from then on they move by themselves: springs pull
//   neighbours together, a centring spring pulls each mass home, friction slows it. This runs "Speed" steps a second
//   (1-4000), far below audio rate, so the shape changes the way a struck wire or a ripple changes.
//   The fast clock is the scanner. Every 64 samples (a "tick") the shape of the culture, read along the scan path,
//   becomes one cycle of a waveform. In Clean mode that cycle is taken apart into harmonics (FFT), everything above
//   half the sample rate for the note being played is dropped, Tilt is applied, and it is put back together as a
//   512-point table (three more tables with fewer harmonics serve scanners tuned above the note). The scanners read
//   the old and the new table with cubic interpolation and crossfade between them over the tick, so nothing steps.
//   Raw mode skips the harmonic stage: straight lines between the masses, with the grit of the first scanned synths.
//   Hold levels the result: at 0 % the sound dies with the culture's movement, at 100 % it keeps its loudness and
//   only the tone changes.
#pragma once
#include "cz_params.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace cz {
constexpr int TICK = 64, MAXV = 8, MAXN = 128, TBL = 512, TBITS = 9, LEVELS = 4, MAXS = 6, SLOTS = 4, MAXSTEPS = 8;
constexpr float kPi = 3.14159265358979f, kTwoPi = 6.28318530717959f;
constexpr float kRef = 0.30f;          // the RMS a table is levelled to by Hold
typedef std::array<float, Count> Patch;

inline float clampf(float x, float lo, float hi) { return x < hi ? (x > lo ? x : lo) : hi; } // NaN comes out as hi
inline float sat(float x) { return clampf(x, 0.0f, 1.0f); }
inline float lerp(float a, float b, float t) { return a + t * (b - a); }
inline float softClip(float x) {
    x = clampf(x, -1.5f, 1.5f);
    return x - (4.0f / 27.0f) * x * x * x; // reaches 1.0 at 1.5, slope 1 at 0
}
inline float fastSin(float phase01) { // sin(2 pi phase), parabolic, within about 0.1 %
    float x = phase01 - std::floor(phase01);
    x = 2.0f * x - 1.0f;
    float y = 4.0f * x * (1.0f - std::fabs(x));
    return -(0.225f * (y * std::fabs(y) - y) + y);
}
inline uint32_t hash32(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}
inline float hashBi(uint32_t x) { return float(hash32(x) >> 8) * (2.0f / 16777216.0f) - 1.0f; }   // -1..1
inline float envCoef(float ms, float sr) { return 1.0f - std::exp(-float(TICK) / (sr * 0.001f * ms * 0.35f)); }

struct Env { float atk, dec, sus, rel; };
struct Lfo { float inc; int shape; float fadeTicks; };
struct Slot { int src, dst; float amt; };
enum Target { tOff, tPitch, tSpeed, tTension, tDecay, tCenter, tWild, tStir, tPathMix, tPickup, tTilt, tFm, tDetune,
              tScanners, tCut1, tCut2, tReso, tLevel, tPan, tHammerPos, tCount };

// Everything the voices need, worked out from the parameters once a block.
struct Ctl {
    float sr = 44100;
    int hshape = 0, hmode = 0; float spin = 0, hpos = 0.3f, hwidth = 0.35f, hforce = 0.8f;
    float speed = 180, tension = 0.5f, decay = 6, hold = 0.7f;
    int path = 0; float pathMix = 0, pickup = 0, tilt = 0;
    int cells = 64, links = 0, mshape = 0; float mamt = 0;
    float center = 0.2f, soften = 0.15f, wild = 0, speedKey = 0;
    float stir = 0, stirRate = 0.5f, stirMove = 0.3f;
    float scanners = 1; int smode = 0; float detune = 0.2f, spread = 0.6f;
    float fm = 0, fmRatio = 1, fmEnv = 0; bool raw = false;
    int ftype[2] = {2, 0}; float fcut[2] = {20000, 200}, fres[2] = {0.1f, 0.1f}, fenv[2] = {0, 0};
    bool parallel = false; float fkey = 0.3f, fdrive = 0, fvel = 0;
    Env amp{}, mod{};
    Lfo lfo[2]{};
    Slot slot[SLOTS]{};
    int limit = 8; bool mono = false, legato = false;
    float glide = 0, bendRange = 2, fine = 0, velForce = 0.6f, velLevel = 0.4f, drift = 0.15f;
};
struct Controls { float bend = 0, wheel = 0, pressure = 0; bool pedal = false; };

// Tables every voice reads: FFT twiddles, bit reversal, scan paths, mass profiles.
struct Shared {
    float cs[TBL], sn[TBL];
    uint16_t rev[TBL];
    uint8_t path[4][kPaths][MAXN];       // [size index][path][step] -> mass
    float mass[4][kMasses][MAXN];        // -1..1 profiles
    float lnk[MAXN / 2 + 1];
    Shared() {
        for (int i = 0; i < TBL; i++) {
            cs[i] = std::cos(kTwoPi * i / TBL);
            sn[i] = std::sin(kTwoPi * i / TBL);
            int r = 0;
            for (int b = 0; b < TBITS; b++) if (i & (1 << b)) r |= (TBL >> 1) >> b;
            rev[i] = uint16_t(r);
        }
        for (int k = 0; k <= MAXN / 2; k++) lnk[k] = std::log(float(std::max(1, k)));
        for (int s = 0; s < 4; s++) {
            int n = 16 << s;
            for (int j = 0; j < n; j++) {
                path[s][0][j] = uint8_t(j);
                path[s][1][j] = uint8_t(j < n / 2 ? 2 * j : 2 * (n - 1 - j) + 1);          // evens up, odds back down
                path[s][2][j] = uint8_t((3 * j) % n);
                path[s][3][j] = uint8_t((5 * j) % n);
                path[s][4][j] = uint8_t((j & 1) ? n / 2 + j / 2 : j / 2);                  // the two halves interleaved
                path[s][5][j] = uint8_t(j);
            }
            uint32_t seed = 0x1234567u + uint32_t(n);
            for (int j = n - 1; j > 0; j--) {                                              // a fixed shuffle
                seed = hash32(seed + uint32_t(j));
                std::swap(path[s][5][j], path[s][5][seed % uint32_t(j + 1)]);
            }
            for (int i = 0; i < n; i++) {
                float u = (i + 0.5f) / n;
                mass[s][0][i] = 0;
                mass[s][1][i] = std::sin(kPi * u) * 2 - 1;                                 // heavy middle
                mass[s][2][i] = 1 - std::sin(kPi * u) * 2;                                 // heavy ends
                mass[s][3][i] = 2 * u - 1;                                                 // ramp
                mass[s][4][i] = (i & 1) ? 1.0f : -1.0f;                                    // every other one heavy
                float l = std::cos(kTwoPi * 3 * u);
                mass[s][5][i] = l > 0.3f ? 1.0f : -1.0f;                                   // three lumps
                mass[s][6][i] = hashBi(uint32_t(i * 7919 + n));
            }
        }
    }
    // In-place complex FFT of size n (a power of two up to TBL). sign -1 forward, +1 inverse (not scaled).
    void fft(float* re, float* im, int n, int sign) const {
        int shift = 0;
        while ((n << shift) < TBL) shift++;
        for (int i = 0; i < n; i++) {
            int j = rev[i] >> shift;
            if (j > i) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
        }
        for (int len = 2; len <= n; len <<= 1) {
            int half = len >> 1, stride = TBL / len;
            for (int i = 0; i < n; i += len)
                for (int k = 0; k < half; k++) {
                    float wr = cs[k * stride], wi = sign * sn[k * stride];
                    float xr = re[i + k + half] * wr - im[i + k + half] * wi;
                    float xi = re[i + k + half] * wi + im[i + k + half] * wr;
                    re[i + k + half] = re[i + k] - xr; im[i + k + half] = im[i + k] - xi;
                    re[i + k] += xr; im[i + k] += xi;
                }
        }
    }
};

// One hammer shape laid over n masses, largest value 1. u runs round the culture, pos is where it lands.
inline void hammerShape(float* h, int n, int shape, float pos, float width) {
    float hw = 0.02f + 0.48f * width;
    int cycles = 1 + int(width * 7.99f);
    float peak = 1e-6f;
    for (int i = 0; i < n; i++) {
        float u = (i + 0.5f) / n;
        float t = u - pos; t -= std::floor(t);              // 0..1 from the landing point
        float d = t > 0.5f ? t - 1 : t;                     // -0.5..0.5
        float y = 0;
        switch (shape) {
        case 0: y = std::max(0.0f, 1 - std::fabs(d) / hw); break;                                       // Pluck
        case 1: y = std::fabs(d) < hw ? 0.5f + 0.5f * std::cos(kPi * d / hw) : 0; break;                // Bump
        case 2: { float q = d / (0.3f * hw); y = std::exp(-q * q); break; }                              // Spike
        case 3: { float f = t * cycles; y = 1 - 2 * (f - std::floor(f)); break; }                        // Saw
        case 4: { float f = t * cycles; y = (f - std::floor(f)) < 0.5f ? 1.0f : -1.0f; break; }          // Square
        case 5: y = std::sin(kTwoPi * t * cycles); break;                                                // Sine
        case 6: {                                                                                        // Twin
            float d2 = t - 0.5f;
            y = (std::fabs(d) < hw ? 0.5f + 0.5f * std::cos(kPi * d / hw) : 0) -
                (std::fabs(d2) < hw ? 0.5f + 0.5f * std::cos(kPi * d2 / hw) : 0);
            break;
        }
        case 7: {                                                                                        // Comb
            float c = std::cos(kPi * t * (cycles + 1)), c2 = c * c;
            y = c2 * c2 * c2 * c2 * (c < 0 ? -1.0f : 1.0f);
            break;
        }
        case 8: y = std::sin(kTwoPi * t * t * (2 + 10 * width)); break;                                  // Chirp
        case 9: y = hashBi(uint32_t(int(t * (2 + int(width * 14))) + 31 * (2 + int(width * 14)))); break; // Steps
        case 10: {                                                                                       // Noise
            float g = t * (4 + int(width * 60)); int a = int(g);
            int m = 4 + int(width * 60);
            y = lerp(hashBi(uint32_t(a % m + 977)), hashBi(uint32_t((a + 1) % m + 977)), g - a);
            break;
        }
        default: {                                                                                       // Shards
            uint32_t r = hash32(uint32_t(i * 2654435761u + 12345u));
            y = float(r & 0xffff) / 65535.0f < 0.06f + 0.3f * width ? ((r >> 16) & 1 ? 1.0f : -1.0f) : 0.0f;
            if (i == int(pos * n)) y = 1;
        }
        }
        h[i] = y;
        peak = std::max(peak, std::fabs(y));
    }
    for (int i = 0; i < n; i++) h[i] /= peak;
}

struct Svf {
    float s1 = 0, s2 = 0;
    void clear() { s1 = s2 = 0; }
    // One sample. a1 = 1 / (1 + g (g + k)), a2 = g a1, a3 = g a2 with g = tan(pi fc / sr), k = 1 / Q.
    inline void run(float in, float a1, float a2, float a3, float k, float& low, float& band, float& high) {
        float v3 = in - s2;
        float v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
        s1 = clampf(2 * v1 - s1, -8.0f, 8.0f); s2 = clampf(2 * v2 - s2, -8.0f, 8.0f);
        low = v2; band = v1; high = in - k * v1 - v2;
    }
};

struct Voice {
    int index = 0, note = -1, ch = 0;
    float vel = 0, pitch = 60, target = 60, glideCoef = 1, rnd = 0, level = 0, modLevel = 0;
    int stage = 0, modStage = 0;                  // 0 idle, 1 attack, 2 decay / sustain, 3 release
    bool down = false, releasing = false, held = false;
    unsigned stamp = 0;
    // the culture
    int n = 0, links = -1, mshape = -1, sizeIx = 2;
    float mamt = -1, mmax = 1;
    float x[MAXN], v[MAXN], xp[MAXN], vp[MAXN], invm[MAXN], h[MAXN], acc[MAXN];
    uint8_t l1[MAXN], r1[MAXN], l2[MAXN], r2[MAXN];
    bool skip = false, fixedEnds = false;
    int hsShape = -1; float hsPos = -1, hsWidth = -1;
    float simPhase = 0, stirPhase = 0, stirPos = 0, energy = 0, peak = 1e-3f;
    // the tables: [which][level][TBL + 3 guard points]; cur is the newer one
    float tab[2][LEVELS][TBL + 4];
    int cur = 0, left = 0, tsz[2] = {4, 4}, sub = 0, every = 1, tiltN = 0;
    float xf = 0, xfInc = 0, hz = 440, mult[MAXS];
    bool mono = true;
    float holdGain = 1, accR = 0, accE = 0, tiltNow = 1e9f, tiltW[MAXN / 2 + 1];
    bool fresh = true;
    // scanners
    float phase[MAXS], inc[MAXS], gl[MAXS], gr[MAXS]; int lev[MAXS], count = 1;
    float fmPhase = 0, fmInc = 0, fmDepth = 0, fmDepthTo = 0;
    float ampNow = 0, ampTo = 0;
    // filters
    Svf f[2][2][2];                                // [filter][channel][stage]
    float g[2] = {0.5f, 0.5f}, gTo[2] = {0.5f, 0.5f}, k[2] = {1, 1};
    int ftype[2] = {0, 0}; bool parallel = false; float drive = 1, driveComp = 1;
    // modulation
    float lfoPhase[2] = {0, 0}, lfoVal[2] = {0, 0}, lfoA[2] = {0, 0}, lfoB[2] = {0, 0}; int age = 0;
    float driftPhase = 0, mods[tCount];

    bool active() const { return stage != 0; }
    bool sounding() const { return stage != 0 || left > 0; }
    void kill() {
        stage = modStage = 0; level = modLevel = 0; note = -1; down = releasing = held = false;
        left = 0; sub = 0; ampNow = ampTo = 0; fresh = true; energy = 0; count = 0;
        for (auto& a : f) for (auto& b : a) for (auto& c : b) c.clear();
        std::memset(tab, 0, sizeof(tab));
        std::memset(x, 0, sizeof(x)); std::memset(v, 0, sizeof(v));
        std::memset(xp, 0, sizeof(xp)); std::memset(vp, 0, sizeof(vp));
        n = 0;
    }
    void off(bool pedal) {
        down = false;
        if (pedal) { held = true; return; }
        held = false;
        if (stage) { stage = 3; releasing = true; }
        if (modStage) modStage = 3;
    }

    // ---- the network -------------------------------------------------------------------------------------------
    void network(const Shared& sh, const Ctl& c) {
        int want = c.cells;
        if (want != n) {                               // a new size: carry the shape over
            float ox[MAXN], ov[MAXN];
            int old = n;
            if (old > 0) { std::memcpy(ox, x, sizeof(float) * old); std::memcpy(ov, v, sizeof(float) * old); }
            n = want;
            sizeIx = n == 16 ? 0 : n == 32 ? 1 : n == 64 ? 2 : 3;
            for (int i = 0; i < n; i++) {
                x[i] = old > 0 ? ox[i * old / n] : 0;
                v[i] = old > 0 ? ov[i * old / n] : 0;
                xp[i] = x[i]; vp[i] = v[i];
            }
            links = -1; mshape = -1; hsShape = -1;
        }
        if (c.links != links) {
            links = c.links;
            fixedEnds = links == 1;
            bool open = links == 1 || links == 2;
            int s = links == 3 ? 2 : links == 4 ? n / 2 : links == 5 ? (n == 16 ? 4 : n == 32 ? 4 : n == 64 ? 8 : 8) : 0;
            skip = s > 0;
            for (int i = 0; i < n; i++) {
                l1[i] = uint8_t(i == 0 ? (open ? 0 : n - 1) : i - 1);
                r1[i] = uint8_t(i == n - 1 ? (open ? n - 1 : 0) : i + 1);
                l2[i] = uint8_t((i - s + n) % n);
                r2[i] = uint8_t((i + s) % n);
            }
        }
        if (c.mshape != mshape || c.mamt != mamt) {
            mshape = c.mshape; mamt = c.mamt;
            const float* p = sh.mass[sizeIx][mshape];
            for (int i = 0; i < n; i++) invm[i] = std::exp(-1.3f * mamt * (p[i] + 1.0f));   // lightest mass is 1
        }
    }
    void hammer(const Ctl& c, float pos) {
        if (c.hshape != hsShape || pos != hsPos || c.hwidth != hsWidth) {
            hsShape = c.hshape; hsPos = pos; hsWidth = c.hwidth;
            hammerShape(h, n, hsShape, pos, hsWidth);
        }
    }
    // Spring strengths for the knob positions alone (no modulation): used to scale a push and to launch a spin.
    static void springs(const Ctl& c, bool skips, float& k1, float& k2, float& cen) {
        k1 = 0.2f * c.tension * c.tension + 0.0004f; k2 = skips ? 0.6f * k1 : 0; cen = 0.15f * c.center * c.center;
    }
    void strike(const Shared& sh, const Ctl& c, float force, bool wasActive) {
        float pos = c.hpos + mods[tHammerPos];
        pos -= std::floor(pos);
        hammer(c, pos);
        float k1, k2, cen;
        springs(c, skip, k1, k2, cen);
        float vs = std::sqrt(2 * k1 + cen + 0.002f);
        int mode = c.hmode;
        bool clean = mode == 0 || !wasActive;
        if (clean) { std::memset(x, 0, sizeof(float) * n); std::memset(v, 0, sizeof(float) * n); }
        // On a culture with no fixed ends the average of the hammer would only shove the whole thing sideways:
        // nothing to hear, and it eats the headroom. Leave it out.
        float hm = 0;
        if (!fixedEnds) { for (int i = 0; i < n; i++) hm += h[i]; hm /= n; }
        if (mode == 2)
            for (int i = 0; i < n; i++) v[i] += force * (h[i] - hm) * vs;
        else {
            for (int i = 0; i < n; i++) x[i] += force * (h[i] - hm);
            // Spin: give the shape the speed it would have if it were already travelling round the culture. A shape
            // that stands still beats (each harmonic swings through zero); one that travels keeps its level and its
            // harmonics drift apart instead. Each mode q gets the velocity of a wave moving at that mode's own rate.
            if (c.spin != 0) {
                float re[MAXN], im[MAXN];
                for (int i = 0; i < n; i++) { re[i] = force * h[i]; im[i] = 0; }
                sh.fft(re, im, n, -1);
                int s2 = skip ? (r2[0] + n) % n : 0;
                re[0] = im[0] = 0; re[n / 2] = im[n / 2] = 0;
                for (int q = 1; q < n / 2; q++) {
                    float a = std::sin(kPi * q / n), b = std::sin(kPi * q * s2 / n);
                    float w = std::sqrt(4 * k1 * a * a + 4 * k2 * b * b + cen) * c.spin / n;
                    float xr = re[q], xi = im[q];
                    re[q] = -xi * w; im[q] = xr * w;                    // times i w
                    re[n - q] = re[q]; im[n - q] = -im[q];
                }
                sh.fft(re, im, n, +1);
                for (int i = 0; i < n; i++) v[i] += re[i];
            }
        }
        if (fixedEnds) { x[0] = x[n - 1] = v[0] = v[n - 1] = 0; }
        std::memcpy(xp, x, sizeof(float) * n); std::memcpy(vp, v, sizeof(float) * n);
        simPhase = 0;
    }
    void start(const Shared& sh, const Ctl& c, int nn, int channel, int velocity, unsigned seq, float from, bool tie) {
        bool was = active();
        note = nn; ch = channel; stamp = seq; down = true; held = false; releasing = false;
        target = float(nn);
        if (from >= 0 && c.glide > 0) {
            pitch = from;
            glideCoef = 1.0f - std::exp(-float(TICK) / (c.sr * 0.001f * c.glide * 0.33f));
        } else { pitch = target; glideCoef = 1; }
        if (tie) return;                                   // legato: the culture carries on, only the pitch moves
        vel = velocity / 127.0f;
        rnd = hashBi(seq * 2246822519u + uint32_t(nn));
        if (!was) {
            std::memset(mods, 0, sizeof(mods));
            for (int s = 0; s < MAXS; s++) phase[s] = 0.5f + 0.5f * hashBi(uint32_t(s * 97 + index * 13)) * (s ? 1.0f : 0.0f);
            fmPhase = 0; age = 0; lfoPhase[0] = lfoPhase[1] = 0; lfoA[0] = lfoA[1] = lfoB[0] = lfoB[1] = 0;
            driftPhase = 0.37f * index; level = 0; modLevel = 0; holdGain = 1; fresh = true; left = 0;
            had[1] = had[2] = had[3] = false;
            stirPhase = 0; stirPos = 0;
            for (auto& a : f) for (auto& b : a) for (auto& s : b) s.clear();
        }
        network(sh, c);
        // sources that exist at the moment of the strike can already move the hammer
        float m = 0;
        for (const Slot& s : c.slot)
            if (s.dst == tHammerPos) m += s.amt * (s.src == 5 ? vel : s.src == 6 ? clampf((nn - 60) / 36.0f, -1, 1) : s.src == 9 ? rnd : 0);
        mods[tHammerPos] = m;
        float force = c.hforce * (1 - c.velForce + c.velForce * vel);
        strike(sh, c, force, was);
        sub = 0;                                           // the next tick reads the struck culture at once
        stage = 1; modStage = 1;
    }

    // One step of the culture. kappa1 / kappa2 spring strengths, cen centring, eta inner friction, g overall loss.
    void step(float k1, float k2, float cen, float eta, float w, float g, float stirF, const float* push) {
        std::memcpy(xp, x, sizeof(float) * n); std::memcpy(vp, v, sizeof(float) * n);
        for (int i = 0; i < n; i++) {
            float xi = x[i], vi = v[i];
            float dl = x[l1[i]] - xi, dr = x[r1[i]] - xi;
            float a = k1 * (dl + dr);
            if (w > 0) a += k1 * w * (dl * std::min(dl * dl, 1.0f) + dr * std::min(dr * dr, 1.0f));
            if (skip) a += k2 * ((x[l2[i]] - xi) + (x[r2[i]] - xi));
            a += eta * ((v[l1[i]] - vi) + (v[r1[i]] - vi)) - cen * xi + stirF * push[i];
            acc[i] = a * invm[i];
        }
        for (int i = 0; i < n; i++) {
            v[i] = clampf((v[i] + acc[i]) * g, -8.0f, 8.0f);
            x[i] = clampf(x[i] + v[i], -8.0f, 8.0f);
        }
        if (fixedEnds) { x[0] = x[n - 1] = v[0] = v[n - 1] = 0; }
    }

    static float envStep(float& lv, int& st, const Env& e) {
        if (st == 1) { lv += e.atk * (1.3f - lv); if (lv >= 1) { lv = 1; st = 2; } }
        else if (st == 2) lv += e.dec * (e.sus - lv);
        else if (st == 3) { lv += e.rel * (0 - lv) ; if (lv < 1e-4f) { lv = 0; st = 0; } }
        return lv;
    }
    float lfoStep(int i, const Lfo& l) {
        float p = lfoPhase[i] + l.inc;
        bool wrap = p >= 1;
        if (wrap) p -= std::floor(p);
        lfoPhase[i] = p;
        float y;
        switch (l.shape) {
        case 0: y = fastSin(p); break;
        case 1: y = p < 0.25f ? 4 * p : p < 0.75f ? 2 - 4 * p : 4 * p - 4; break;
        case 2: y = 1 - 2 * p; break;
        case 3: y = p < 0.5f ? 1.0f : -1.0f; break;
        case 4:
            if (wrap || age == 0) lfoA[i] = hashBi(stamp * 31u + uint32_t(age) * 7u + uint32_t(i));
            y = lfoA[i]; break;
        default:
            if (wrap || age == 0) { lfoA[i] = age == 0 ? 0 : lfoB[i]; lfoB[i] = hashBi(stamp * 17u + uint32_t(age) * 3u + uint32_t(i)); }
            { float t = p * p * (3 - 2 * p); y = lerp(lfoA[i], lfoB[i], t); }
        }
        float fade = l.fadeTicks > 0 ? std::min(1.0f, age / l.fadeTicks) : 1.0f;
        return lfoVal[i] = y * fade;
    }

    // ---- the culture and the tables: every 1-4 ticks, as often as the culture's own speed needs -----------------
    void rebuild(const Shared& sh, const Ctl& c) {
        const float* m = mods;
        network(sh, c);
        float tension = sat(c.tension + m[tTension]);
        float k1 = 0.2f * tension * tension + 0.0004f, k2 = skip ? 0.6f * k1 : 0;
        float cz = sat(c.center + m[tCenter]); float cen = 0.15f * cz * cz;
        float wild = sat(c.wild + m[tWild]); float w = 3 * wild * wild;
        float eta = 0.12f * c.soften * c.soften;
        // keep the explicit step stable whatever the knobs say (largest mode must stay under 2 radians a step)
        float bound = (4 * k1 + 4 * k2) * (1 + w) + cen + 8 * eta;
        if (bound > 3.2f) { float s = 3.2f / bound; k1 *= s; k2 *= s; cen *= s; eta *= s; }
        float spd = c.speed * std::exp2(c.speedKey * (note - 60) / 12.0f + 4 * m[tSpeed]);
        spd = clampf(spd, 0.25f, MAXSTEPS * c.sr / TICK);
        every = std::min(4, std::max(1, int(c.sr / (TICK * spd))));      // a slow culture needs fewer new tables
        xf = 0; xfInc = 1.0f / (every * TICK);
        const float span = float(every * TICK) / c.sr;                   // seconds until the next rebuild
        float tau = clampf(c.decay * std::exp2(3 * m[tDecay]), 0.02f, 240.0f);
        float loss = std::exp(-2.0f / (tau * spd));       // friction acts on speed: twice the rate, so Decay is the level's time
        float stirAmt = sat(c.stir + m[tStir]);
        float push[MAXN];
        float stirF = 0;
        if (stirAmt > 0 && (down || held)) {
            hammer(c, hsPos < 0 ? c.hpos : hsPos);
            stirPhase += c.stirRate * span; stirPhase -= std::floor(stirPhase);
            stirPos += c.stirRate * c.stirMove * 0.25f * span; stirPos -= std::floor(stirPos);
            float o = stirPos * n; int oi = int(o); float of = o - oi;
            float mean = 0;
            for (int i = 0; i < n; i++) {
                int a = (i - oi + 2 * n) % n, b = (a - 1 + n) % n;
                push[i] = lerp(h[a], h[b], of);
                mean += push[i];
            }
            mean /= n;
            if (!fixedEnds) for (int i = 0; i < n; i++) push[i] -= mean;
            stirF = stirAmt * stirAmt * 0.5f * (4 * k1 + cen + 0.002f) * 0.25f * fastSin(stirPhase);
        } else
            std::memset(push, 0, sizeof(float) * n);
        simPhase += spd * span;
        int steps = 0;
        while (simPhase >= 1 && steps < MAXSTEPS) { step(k1, k2, cen, eta, w, loss, stirF, push); simPhase -= 1; steps++; }
        if (simPhase >= 1) simPhase = 0.999f;

        // ---- read it along the path ----
        float pm = sat(c.pathMix + m[tPathMix]), pk = sat(c.pickup + m[tPickup]);
        float vs = pk / std::sqrt(2 * k1 + cen + 1e-4f), ps = 1 - pk, fr = simPhase;
        const uint8_t* pa = sh.path[sizeIx][c.path];
        float re[TBL], im[TBL], y[MAXN];
        float e = 0, ev = 0, pkv = 0;
        for (int i = 0; i < n; i++) {
            float xi = lerp(xp[i], x[i], fr);
            y[i] = ps * xi + vs * lerp(vp[i], v[i], fr);
            e += xi * xi; ev += v[i] * v[i]; pkv = std::max(pkv, std::fabs(xi));
        }
        if (!(e + ev < 1e9f)) { kill(); return; }          // a blown-up or NaN culture is put down, never heard
        if (e + ev < 1e-16f) { std::memset(x, 0, sizeof(float) * n); std::memset(v, 0, sizeof(float) * n); }   // no denormals
        energy = sat(std::sqrt(e / n) * 2.5f);
        peak = std::max(pkv, peak * 0.995f);
        float mean = 0;
        if (pm > 0) for (int j = 0; j < n; j++) { re[j] = lerp(y[j], y[pa[j]], pm); mean += re[j]; }
        else for (int j = 0; j < n; j++) { re[j] = y[j]; mean += re[j]; }
        mean /= n;

        // ---- the scanners ----
        float cnt = clampf(c.scanners + 5 * m[tScanners], 1.0f, float(MAXS));
        count = std::min(MAXS, int(std::ceil(cnt - 1e-4f)));
        float det = sat(c.detune + m[tDetune]);
        static const float ratios[5][MAXS] = {{1, 1, 1, 1, 1, 1}, {1, 2, 0.5f, 4, 0.25f, 8}, {1, 1.5f, 2, 3, 0.5f, 4},
                                              {1, 2, 3, 4, 5, 6}, {1, 0.5f, 1 / 3.0f, 0.25f, 0.2f, 1 / 6.0f}};
        static const float cents[MAXS] = {0, 1, -1, 2.1f, -1.9f, 3.2f}, pans[MAXS] = {-1, 1, 0, -0.5f, 0.5f, 0};
        float pan0 = clampf(m[tPan], -1, 1), sumsq = 0, top = 1;
        bool need[LEVELS] = {true, false, false, false};
        float gains[MAXS];
        for (int s = 0; s < count; s++) {
            float ratio = ratios[c.smode][s];
            float ct = cents[s] * det * (c.smode == 0 ? 12.0f : 4.0f);
            mult[s] = ratio * (1 + ct * 0.00057762f);
            lev[s] = ratio <= 1.01f ? 0 : ratio <= 2.01f ? 1 : ratio <= 4.01f ? 2 : 3;
            if (c.raw) lev[s] = 0;
            need[lev[s]] = true;
            if (ratio <= 1.01f) top = std::max(top, mult[s]);
            gains[s] = sat(cnt - s);
            sumsq += gains[s] * gains[s] * (s == 0 || c.smode == 0 ? 1.0f : 0.6f);
        }
        float norm = 1.0f / std::sqrt(std::max(sumsq, 1e-3f));
        float panMean = 0, panSum = 0;                          // keep the scanners centred as a group, however many
        for (int s = 0; s < count; s++) { panMean += gains[s] * pans[s]; panSum += gains[s]; }
        panMean /= std::max(panSum, 1e-3f);
        mono = true;
        for (int s = 0; s < count; s++) {
            float gn = gains[s] * norm * (s == 0 || c.smode == 0 ? 1.0f : 0.775f);
            float pn = clampf((pans[s] - panMean) * c.spread + pan0, -1, 1);
            float a = (pn + 1) * 0.25f * kPi;
            gl[s] = gn * std::cos(a) * 1.41421356f; gr[s] = gn * std::sin(a) * 1.41421356f;
            if (std::fabs(pn) > 1e-4f) mono = false;
        }

        // ---- the new table ----
        cur ^= 1;
        const int S = 4 * n;                                    // eight points a cycle for the highest harmonic kept
        tsz[cur] = S;
        float harm = 0.45f * c.sr / (hz * top * 1.03f);         // harmonics that fit under half the sample rate
        harm = (harm - c.fmRatio * (fmDepthTo > 0 ? 1 : 0)) / (1 + kTwoPi * c.fmRatio * fmDepthTo);
        harm = std::max(harm, 1.0f);
        float rms;
        if (c.raw) {
            float sq = 0;
            float* t = tab[cur][0] + 1;
            for (int j = 0; j < n; j++) {
                float a = re[j] - mean, b = re[j + 1 == n ? 0 : j + 1] - mean, d = (b - a) * 0.25f;
                sq += a * a;
                t[4 * j] = a; t[4 * j + 1] = a + d; t[4 * j + 2] = a + 2 * d; t[4 * j + 3] = a + 3 * d;
            }
            rms = std::sqrt(sq / n);
        } else {
            std::memset(im, 0, sizeof(float) * n);
            sh.fft(re, im, n, -1);
            float tilt = clampf(c.tilt + m[tTilt], -1, 1);
            if (std::fabs(tilt - tiltNow) > 0.004f || fresh || tiltN != n) {
                tiltNow = tilt; tiltN = n;
                for (int q = 1; q < n / 2; q++) tiltW[q] = std::exp(tilt * sh.lnk[q]);     // +-6 dB an octave at full
            }
            float xr[MAXN / 2], xi[MAXN / 2], sc = 1.0f / n, pw = 0;
            int top0 = std::min(n / 2 - 1, int(harm) + 1);
            for (int q = 1; q < n / 2; q++) {
                float g0 = tiltW[q] * sc;
                xr[q] = re[q] * g0; xi[q] = im[q] * g0;
                if (q <= top0) { float wq = sat(harm - q + 1); pw += (xr[q] * xr[q] + xi[q] * xi[q]) * wq * wq; }
            }
            rms = std::sqrt(2 * pw);
            for (int L = 0; L < LEVELS; L++) {
                if (!need[L]) continue;
                float hl = std::max(1.0f, harm / float(1 << L));
                int tp = std::min(n / 2 - 1, int(hl) + 1);
                const int SL = std::max(32, S >> L);           // fewer harmonics, a shorter table
                tp = std::min(tp, SL / 8);
                std::memset(re, 0, sizeof(float) * SL); std::memset(im, 0, sizeof(float) * SL);
                for (int q = 1; q <= tp; q++) {
                    float wq = sat(hl - q + 1);
                    re[q] = xr[q] * wq; im[q] = xi[q] * wq;
                    re[SL - q] = re[q]; im[SL - q] = -im[q];
                }
                sh.fft(re, im, SL, +1);
                std::memcpy(tab[cur][L] + 1, re, sizeof(float) * SL);
            }
        }
        // Hold: level the tone (0 % natural, 100 % constant loudness). It follows the culture's energy, which falls
        // smoothly, not the table's level, which beats as the modes swing: so the beating stays and only the dying is
        // made up for. accR / accE learn how loud a unit of energy is for this culture (about two seconds of memory).
        float en = 0;
        for (int i = 0; i < n; i++) {
            float d1 = x[r1[i]] - x[i];
            en += v[i] * v[i] / invm[i] + cen * x[i] * x[i] + k1 * d1 * d1;
            if (skip) { float d2 = x[r2[i]] - x[i]; en += k2 * d2 * d2; }
        }
        float forget = 1.0f - span * 0.5f;
        if (fresh) { accR = accE = 0; }
        accR = accR * forget + rms * rms; accE = accE * forget + en;
        float want = 0;
        if (en > 1e-15f && accR > 1e-15f)
            want = std::exp(c.hold * std::log(clampf(kRef / std::sqrt(accR / accE * en), 1e-3f, 3000.0f)));
        holdGain = fresh ? want : holdGain + (every == 1 ? 0.12f : every == 2 ? 0.2256f : every == 3 ? 0.3185f : 0.4003f) * (want - holdGain);
        // With nothing older of the same size to fade from (first table, a level a new scanner needs, Cells turned
        // under a held note), the old table becomes a copy of the new one.
        const bool resized = tsz[cur ^ 1] != S;
        for (int L = 0; L < LEVELS; L++) {
            if (!need[L]) continue;
            float* t = tab[cur][L];
            const int SL = c.raw ? S : std::max(32, S >> L);
            for (int j = 1; j <= SL; j++) t[j] *= holdGain;
            t[0] = t[SL]; t[SL + 1] = t[1]; t[SL + 2] = t[2]; t[SL + 3] = t[3];
            if (fresh || resized || !had[L]) std::memcpy(tab[cur ^ 1][L], t, sizeof(float) * (SL + 4));
        }
        tsz[cur ^ 1] = S;
        std::memcpy(had, need, sizeof(had));
        fresh = false;
    }

    // ---- once a tick (64 samples): envelopes, LFOs, the matrix, pitch, level and filter settings ----------------
    void tick(const Shared& sh, const Ctl& c, const Controls& kc) {
        float ae = envStep(level, stage, c.amp);
        float me = envStep(modLevel, modStage, c.mod);
        float l[2] = {lfoStep(0, c.lfo[0]), lfoStep(1, c.lfo[1])};
        age++;
        pitch += glideCoef * (target - pitch);
        float src[kSources] = {0, l[0], l[1], me, ae, vel, clampf((note - 60) / 36.0f, -1, 1), kc.wheel, kc.pressure, rnd, energy};
        float m[tCount] = {0};
        for (const Slot& s : c.slot) m[s.dst] += s.amt * src[s.src];
        m[tHammerPos] = mods[tHammerPos];
        std::memcpy(mods, m, sizeof(m));

        driftPhase += 0.31f * TICK / c.sr;
        float dr = c.drift * 0.08f * (fastSin(driftPhase + 0.61f * index) + 0.6f * fastSin(driftPhase * 2.7f + 0.23f * index));
        float p = pitch + kc.bend * c.bendRange + c.fine + dr + 12 * m[tPitch] * std::fabs(m[tPitch]);
        hz = clampf(440.0f * std::exp2((p - 69.0f) / 12.0f), 8.0f, 0.4f * c.sr);
        // FM: a sine at a ratio of the note pushes the scan position back and forth
        float fm = sat(c.fm + m[tFm] + c.fmEnv * me);
        fmDepthTo = 0.5f * fm * fm;
        fmInc = std::min(hz * c.fmRatio / c.sr, 0.45f);

        if (sub == 0) {
            rebuild(sh, c);
            if (n == 0) return;                                 // put down
        }
        if (++sub >= every) sub = 0;
        for (int s = 0; s < count; s++) inc[s] = std::min(hz * mult[s] / c.sr, 0.45f);

        float velGain = 1 - c.velLevel + c.velLevel * vel * vel;
        ampTo = ae * ae * velGain * std::exp2(3 * m[tLevel]) * 0.5f;
        float keyOct = c.fkey * (p - 60.0f) / 12.0f;
        float reso = sat(m[tReso]);
        for (int q = 0; q < 2; q++) {
            ftype[q] = c.ftype[q];
            if (!ftype[q]) continue;
            float oct = keyOct + 5 * c.fenv[q] * me + 4 * c.fvel * (vel - 0.5f) + 5 * m[q ? tCut2 : tCut1];
            float fc = clampf(c.fcut[q] * std::exp2(oct), 16.0f, 0.45f * c.sr);
            gTo[q] = std::tan(kPi * fc / c.sr);
            float r = sat(c.fres[q] + reso);
            k[q] = std::max(0.04f, 2.0f - 1.96f * std::sqrt(r));          // Q from 0.5 up to 25
        }
        parallel = c.parallel;
        drive = 1 + 7 * c.fdrive * c.fdrive; driveComp = 1.0f / (1 + 2.2f * c.fdrive * c.fdrive);
    }
    bool had[LEVELS] = {true, false, false, false};

    // One filter on one or both channels; the coefficients are worked out once a sample and shared.
    inline void filter(int q, float gg, bool both, float& l, float& r) {
        const float kk = k[q];
        const float a1 = 1.0f / (1.0f + gg * (gg + kk)), a2 = gg * a1, a3 = gg * a2;
        float lo, bd, hi, lo2 = 0, bd2 = 0, hi2 = 0;
        f[q][0][0].run(l, a1, a2, a3, kk, lo, bd, hi);
        if (both) f[q][1][0].run(r, a1, a2, a3, kk, lo2, bd2, hi2);
        switch (ftype[q]) {
        case 1: l = lo; r = lo2; break;
        case 2: {
            const float b1 = 1.0f / (1.0f + gg * (gg + 1.41421356f)), b2 = gg * b1, b3 = gg * b2;
            float x1, x2;
            f[q][0][1].run(lo, b1, b2, b3, 1.41421356f, l, x1, x2);
            if (both) f[q][1][1].run(lo2, b1, b2, b3, 1.41421356f, r, x1, x2);
            break;
        }
        case 3: { float gn = std::min(1.0f, kk + 0.35f); l = bd * gn; r = bd2 * gn; break; }
        case 4: l = hi; r = hi2; break;
        default: l = lo + hi; r = lo2 + hi2;
        }
    }

    void render(const Shared& sh, const Ctl& c, const Controls& kc, float* L, float* R, int nframes) {
        int done = 0;
        while (done < nframes) {
            if (left == 0) {
                ampNow = ampTo; fmDepth = fmDepthTo; g[0] = gTo[0]; g[1] = gTo[1];
                tick(sh, c, kc);
                if (!active() && ampNow <= 0 && ampTo <= 0) return;
                left = TICK;
            }
            int m = std::min(nframes - done, left);
            const float inv = 1.0f / TICK;
            float t = float(TICK - left) * inv;
            const bool fmOn = fmDepth > 0 || fmDepthTo > 0;
            const bool f1 = ftype[0] != 0, f2 = ftype[1] != 0, both = !mono;
            const int sbase = tsz[cur];
            for (int i = 0; i < m; i++, t += inv) {
                float l = 0, r = 0, pmod = 0;
                if (fmOn) {
                    fmPhase += fmInc; if (fmPhase >= 1) fmPhase -= 1;
                    pmod = lerp(fmDepth, fmDepthTo, t) * fastSin(fmPhase);
                }
                const float tx = xf; xf = std::min(1.0f, xf + xfInc);
                for (int s = 0; s < count; s++) {
                    float ph = phase[s] + inc[s]; if (ph >= 1) ph -= 1;
                    phase[s] = ph;
                    float pp = ph + pmod;
                    if (fmOn) { pp -= float(int(pp)); if (pp < 0) pp += 1; if (pp >= 1) pp = 0; }
                    float pos = pp * float(std::max(32, sbase >> lev[s])); int ix = int(pos); float fr = pos - ix;
                    float f2_ = fr * fr, f3 = f2_ * fr;
                    float w0 = -0.5f * fr + f2_ - 0.5f * f3, w1 = 1 - 2.5f * f2_ + 1.5f * f3;
                    float w2 = 0.5f * fr + 2 * f2_ - 1.5f * f3, w3 = -0.5f * f2_ + 0.5f * f3;
                    const float* b = tab[cur][lev[s]] + ix;
                    float yb = w0 * b[0] + w1 * b[1] + w2 * b[2] + w3 * b[3], ya;
                    const float* a = tab[cur ^ 1][lev[s]] + ix;
                    ya = w0 * a[0] + w1 * a[1] + w2 * a[2] + w3 * a[3];
                    float y = ya + tx * (yb - ya);
                    l += y * gl[s]; if (both) r += y * gr[s];
                }
                if (f1 || f2) {
                    l += 1e-18f; r += 1e-18f;
                    if (drive > 1.001f) { l = softClip(l * drive) * driveComp; if (both) r = softClip(r * drive) * driveComp; }
                    float g1 = lerp(g[0], gTo[0], t), g2 = lerp(g[1], gTo[1], t);
                    if (parallel && f1 && f2) {
                        float l2 = l, r2_ = r;
                        filter(0, g1, both, l, r); filter(1, g2, both, l2, r2_);
                        l = 0.7f * (l + l2); r = 0.7f * (r + r2_);
                    } else {
                        if (f1) filter(0, g1, both, l, r);
                        if (f2) filter(1, g2, both, l, r);
                    }
                }
                if (!both) r = l;
                float am = lerp(ampNow, ampTo, t);
                L[done + i] += l * am; R[done + i] += r * am;
            }
            left -= m; done += m;
        }
    }
};

// Chorus, tempo delay, reverb, drive and two shelves on the sum of the voices (the family's shared block).
struct Fx {
    static constexpr int kCh = 8192, kDl = 1 << 18, kRv = 16384;
    std::vector<float> ch[2], dl[2], rv[8], ap[4];
    int chW = 0, dlW = 0, rvW = 0, apW = 0;
    float chPh = 0, dlLp[2] = {0, 0}, rvLp[8] = {0}, rvPh = 0, lowS[2] = {0, 0}, highS[2] = {0, 0}, dlTime = 0, dc[2] = {0, 0};
    float sr = 44100;
    Fx() {
        for (auto& b : ch) b.assign(kCh, 0.0f);
        for (auto& b : dl) b.assign(kDl, 0.0f);
        for (auto& b : rv) b.assign(kRv, 0.0f);
        for (auto& b : ap) b.assign(2048, 0.0f);
    }
    void clear() {
        for (auto& b : ch) std::fill(b.begin(), b.end(), 0.0f);
        for (auto& b : dl) std::fill(b.begin(), b.end(), 0.0f);
        for (auto& b : rv) std::fill(b.begin(), b.end(), 0.0f);
        for (auto& b : ap) std::fill(b.begin(), b.end(), 0.0f);
        dlLp[0] = dlLp[1] = lowS[0] = lowS[1] = highS[0] = highS[1] = dc[0] = dc[1] = 0;
        for (float& v : rvLp) v = 0;
        dlTime = 0;
    }
    static float tap(const std::vector<float>& b, int w, float d, int mask) {
        int i = int(d);
        float f = d - i;
        float a = b[(w - i) & mask], c = b[(w - i - 1) & mask];
        return a + f * (c - a);
    }
    struct Set {
        float drive, chorus, chRate, chDepth, width, dMix, dSamples, dFb, dTone, rMix, rSize, rDamp, rMod, low, high, volume;
    };
    void process(float* L, float* R, int n, const Set& s) {
        const float k = sr / 44100.0f;
        static const float len[8] = {1423, 1637, 1877, 2141, 2399, 2687, 2957, 3251};
        static const float apLen[4] = {347, 113, 397, 131};
        float scale = (0.45f + 0.75f * s.rSize) * k;
        float t60 = 0.5f * std::pow(24.0f, s.rSize);
        float fb[8];
        for (int i = 0; i < 8; i++) fb[i] = std::pow(10.0f, -3.0f * len[i] * scale / (sr * t60));
        float damp = 0.08f + 0.8f * (1 - s.rDamp) * (1 - s.rDamp);
        damp = 1.0f - std::exp(-damp * 3.0f * 44100.0f / sr);
        float dCoef = 1.0f - std::exp(-kTwoPi * (300.0f * std::pow(40.0f, s.dTone)) / sr);
        float lowC = 1.0f - std::exp(-kTwoPi * 180.0f / sr), highC = 1.0f - std::exp(-kTwoPi * 4200.0f / sr);
        float dcC = 1.0f - std::exp(-kTwoPi * 12.0f / sr);
        float drv = 1.0f + 5.0f * s.drive * s.drive, comp = 1.0f / (1.0f + 1.6f * s.drive * s.drive);
        if (dlTime <= 0) dlTime = s.dSamples;
        for (int i = 0; i < n; i++) {
            float l = L[i], r = R[i];
            dc[0] += dcC * (l - dc[0]); dc[1] += dcC * (r - dc[1]);       // the filters can pass a little DC: block it
            l -= dc[0]; r -= dc[1];
            float mid = 0.5f * (l + r), side = 0.5f * (l - r) * s.width;
            l = mid + side; r = mid - side;
            if (s.drive > 0) { l = softClip(l * drv) * comp; r = softClip(r * drv) * comp; }
            lowS[0] += lowC * (l - lowS[0]); lowS[1] += lowC * (r - lowS[1]);
            highS[0] += highC * (l - highS[0]); highS[1] += highC * (r - highS[1]);
            l += s.low * lowS[0] + s.high * (l - highS[0]);
            r += s.low * lowS[1] + s.high * (r - highS[1]);
            ch[0][chW] = l; ch[1][chW] = r;
            if (s.chorus > 0) {
                chPh += s.chRate / sr;
                if (chPh > 1) chPh -= 1;
                float base = 0.012f * sr, dep = 0.0045f * sr * s.chDepth;
                float a = tap(ch[0], chW, base + dep * fastSin(chPh), kCh - 1);
                float b = tap(ch[1], chW, base + dep * fastSin(chPh + 0.333f), kCh - 1);
                float c = tap(ch[0], chW, 1.6f * base + dep * fastSin(chPh + 0.666f), kCh - 1);
                float d = tap(ch[1], chW, 1.6f * base + dep * fastSin(chPh + 0.5f), kCh - 1);
                l = l * (1 - 0.3f * s.chorus) + s.chorus * 0.55f * (a + 0.6f * d);
                r = r * (1 - 0.3f * s.chorus) + s.chorus * 0.55f * (b + 0.6f * c);
            }
            chW = (chW + 1) & (kCh - 1);
            dlTime += (s.dSamples - dlTime) * 0.0005f;
            float dL = tap(dl[0], dlW, dlTime, kDl - 1), dR = tap(dl[1], dlW, dlTime, kDl - 1);
            dlLp[0] += dCoef * (dL - dlLp[0]); dlLp[1] += dCoef * (dR - dlLp[1]);
            dl[0][dlW] = (l + r) * 0.5f * (s.dMix > 0 ? 1.0f : 0.0f) + s.dFb * dlLp[1] + 1e-20f;
            dl[1][dlW] = s.dFb * dlLp[0] + 1e-20f;
            dlW = (dlW + 1) & (kDl - 1);
            l += s.dMix * dlLp[0]; r += s.dMix * dlLp[1];
            {
                float in[2] = {l, r};
                for (int q = 0; q < 4; q++) {
                    float d = apLen[q] * k;
                    float o = tap(ap[q], apW, d, 2047);
                    float v = in[q & 1] - 0.6f * o;
                    ap[q][apW] = v + 1e-20f;
                    in[q & 1] = o + 0.6f * v;
                }
                rvPh += 0.31f / sr;
                if (rvPh > 1) rvPh -= 1;
                float o[8];
                for (int q = 0; q < 8; q++) {
                    float d = len[q] * scale + s.rMod * 9.0f * k * (1.0f + fastSin(rvPh + q * 0.125f));
                    float v = tap(rv[q], rvW, d, kRv - 1);
                    rvLp[q] += damp * (v - rvLp[q]);
                    o[q] = rvLp[q];
                }
                float wl = 0.5f * (o[0] - o[2] + o[4] - o[6]), wr = 0.5f * (o[1] - o[3] + o[5] - o[7]);
                for (int step = 1; step < 8; step <<= 1)
                    for (int a = 0; a < 8; a += step << 1)
                        for (int b = a; b < a + step; b++) {
                            float u = o[b], v = o[b + step];
                            o[b] = u + v; o[b + step] = u - v;
                        }
                for (int q = 0; q < 8; q++) rv[q][rvW] = in[q & 1] * 0.5f + o[q] * 0.35355339f * fb[q] + 1e-20f;
                l += s.rMix * wl; r += s.rMix * wr;
            }
            apW = (apW + 1) & 2047;
            rvW = (rvW + 1) & (kRv - 1);
            L[i] = softClip(l * s.volume);
            R[i] = softClip(r * s.volume);
        }
    }
};
} // namespace cz
