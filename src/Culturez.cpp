// GreasyCratez Culturez: a scanned-synthesis instrument.
//
// Signal flow:
//   MIDI -> up to eight voices. Each voice owns a culture: 16-128 masses joined by springs (src/cz_engine.h).
//   A note strikes it with the HAMMER (shape, position, width, force). The culture then moves by itself at its own
//   slow SPEED (tension, centring, friction, decay, optional stirring while the key is held).
//   -> SCAN: the culture's shape, read along a scan path, is one cycle of the waveform. Up to six scanners read it
//      at the pitch of the note (unison detune, octaves, fifths, harmonics or subs), optionally frequency-modulated.
//      Clean mode keeps only the harmonics that fit under half the sample rate; Raw mode reads straight lines.
//   -> Hold levels the tone -> filter drive -> filter 1 and filter 2 (serial or parallel) -> amp envelope
//   -> sum of the voices -> width -> drive -> low / high shelves -> chorus -> ping-pong delay (in time with the MPC)
//      -> reverb -> volume -> soft clip -> out.
//   Two envelopes, two LFOs, velocity, key, wheel, pressure, a random value per note and the culture's own energy
//   reach twenty targets through a four-slot matrix.
//   MUTATE grows a new culture: it re-rolls the hammer, body, scan, network, springs, stir and scanner settings
//   (never the filters, envelopes, matrix or effects, so a patch cannot be silenced by it), as far as Mutation says.
//
// Parameters (the list, order and ids live in tools/panel.py, which writes src/cz_params.h; never reorder them):
//   0 Volume (the MPC nudges parameter 0 on every load, so it is the harmless one), then HAMMER, BODY, SCAN,
//   NETWORK, SPRINGS, STIR, STRIKE, SCANNERS, FM, the filters, envelopes, LFOs, matrix, effects, PLAY, Mutate + Mutation.
//   The last 16 are display parameters (Cell 1-16: the live shape of the newest note's culture). They are worked
//   out once a block on the audio thread and reported about 15 times a second, at most six a time and only when a
//   picture would change, never in the two seconds after a load. Nothing in the sound reads them.
#include "cz_engine.h"
#include "cz_bank.h"
#include "gc_preset_report.h"

using namespace cz;

class Culturez : public mpc::Plugin {
    Shared shared;
    Ctl ctl;
    Fx fx;
    Voice voice[MAXV];
    Controls ctrl[16]{};
    std::atomic<bool> clear{true};
    float sr = 44100, lastPitch = -1, volume = 0;
    unsigned sequence = 0;
    int stack[16]{}, stackCh[16]{}, stackN = 0;       // held notes, for Mono and Legato
    // live display
    static constexpr int kPerTick = 6, kCellFrames = 25;
    int shown[kLive], liveClock = 0, liveQuiet = 0, liveNext = 0;
    float cellLevel[kLive]{};
    // mutate
    float mutateLast = 0; bool mutateArmed = false;
    uint32_t seed = 0x9e3779b9u;
    bool pendingReport[Count]{}; int reportNext = 0, reportLeft = 0;

    static mpc::PluginInfo infoForHost() {
        mpc::PluginInfo i;
        i.name = "Culturez";
        i.vendor = "GreasyCratez";
        i.isInstrument = true;
        i.uniqueId = MPC_FOURCC('C', 'l', 't', 'z');
        i.version = 20;
        i.numInputs = 0;
        i.numOutputs = 2;
        i.tailSamples = 441000;
        return i;
    }

    void bank() {
        Patch seedPatch{};
        for (int j = 0; j < Count; j++) {
            auto d = descriptor(j);
            if (j >= kSound || j == kmutate) d.automatable = false;
            addParam(d);
            seedPatch[j] = d.def;
        }
        for (const auto& program : factoryBank) {
            Patch p = seedPatch;
            for (int j = 0; j < program.count; j++) p[program.values[j].id] = program.values[j].value;
            addProgram(program.name, std::vector<float>(p.begin(), p.end()));
        }
    }

    static int pick(float x, int n) { return std::min(n - 1, std::max(0, int(x + 0.5f))); }

    // ---- parameters -> engine settings, once a block ------------------------------------------------------
    void derive(const Patch& p, const mpc::ProcessContext& ctx) {
        Ctl& c = ctl;
        c.sr = sr;
        float bpm = float(ctx.transport.bpm);
        if (!ctx.transport.tempoValid || !(bpm >= 20 && bpm <= 400)) bpm = 120;
        c.hshape = pick(p[khshape], kHammers); c.hmode = pick(p[khmode], 3); c.spin = p[kspin] * 0.01f;
        c.hpos = p[khpos] * 0.01f; c.hwidth = p[khwidth] * 0.01f; c.hforce = p[khforce] * 0.01f;
        c.speed = p[kspeed]; c.tension = p[ktension] * 0.01f; c.decay = p[kdecay]; c.hold = p[khold] * 0.01f;
        c.path = pick(p[kpath], kPaths); c.pathMix = p[kpathmix] * 0.01f; c.pickup = p[kpickup] * 0.01f;
        c.tilt = p[ktilt] * 0.01f;
        c.cells = 16 << pick(p[kcells], 4); c.links = pick(p[klinks], kLinks);
        c.mshape = pick(p[kmshape], kMasses); c.mamt = p[kmamt] * 0.01f;
        c.center = p[kcenter] * 0.01f; c.soften = p[ksoften] * 0.01f; c.wild = p[kwild] * 0.01f;
        c.speedKey = p[kspeedkey] * 0.01f;
        c.stir = p[kstir] * 0.01f; c.stirRate = p[kstirrate]; c.stirMove = p[kstirmove] * 0.01f;
        c.scanners = p[kscanners]; c.smode = pick(p[ksmode], 5);
        c.detune = p[kdetune] * 0.01f; c.spread = p[kspread] * 0.01f;
        static const float ratio[] = {0.5f, 1, 2, 3, 4, 5, 7};
        c.fm = p[kfmamt] * 0.01f; c.fmRatio = ratio[pick(p[kfmratio], 7)]; c.fmEnv = p[kfmenv] * 0.01f;
        c.raw = p[kscanmode] >= 0.5f;
        for (int q = 0; q < 2; q++) {
            int o = q * (kf2type - kf1type);
            c.ftype[q] = pick(p[kf1type + o], 6); c.fcut[q] = p[kf1cut + o];
            c.fres[q] = p[kf1res + o] * 0.01f; c.fenv[q] = p[kf1env + o] * 0.01f;
        }
        c.parallel = p[kfroute] >= 0.5f; c.fkey = p[kfkey] * 0.01f; c.fdrive = p[kfdrive] * 0.01f; c.fvel = p[kfvel] * 0.01f;
        c.amp = {envCoef(p[kaatk], sr), envCoef(p[kadec], sr), p[kasus] * 0.01f, envCoef(p[karel], sr)};
        c.mod = {envCoef(p[kmatk], sr), envCoef(p[kmdec], sr), p[kmsus] * 0.01f, envCoef(p[kmrel], sr)};
        static const float beats[] = {0, 32, 16, 8, 4, 2, 1, 0.5f, 0.25f};
        for (int q = 0; q < 2; q++) {
            int o = q * (kl2rate - kl1rate);
            int sync = pick(p[kl1sync + o], 9);
            float hz = sync > 0 ? bpm / (60.0f * beats[sync]) : p[kl1rate + o];
            c.lfo[q] = {hz * TICK / sr, pick(p[kl1shape + o], 6), p[kl1fade + o] * 0.001f * sr / TICK};
        }
        for (int q = 0; q < SLOTS; q++)
            c.slot[q] = {pick(p[km1src + 3 * q], kSources), pick(p[km1dst + 3 * q], kTargets), p[km1amt + 3 * q] * 0.01f};
        static const int limits[] = {1, 1, 4, 6, 8};
        int mode = pick(p[kvoices], 5);
        c.limit = limits[mode]; c.mono = mode < 2; c.legato = mode == 1;
        c.glide = p[kglide]; c.bendRange = p[kbend]; c.fine = p[ktune] * 0.01f;
        c.velForce = p[kvelforce] * 0.01f; c.velLevel = p[kvellevel] * 0.01f; c.drift = p[kdrift] * 0.01f;
    }
    Fx::Set effects(const Patch& p, const mpc::ProcessContext& ctx) const {
        Fx::Set s;
        float bpm = float(ctx.transport.bpm);
        if (!ctx.transport.tempoValid || !(bpm >= 20 && bpm <= 400)) bpm = 120;
        static const float beats[] = {0.25f, 1.0f / 3, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f};
        s.drive = p[kdrive] * 0.01f;
        s.chorus = p[kchorus] * 0.01f; s.chRate = p[kchrate]; s.chDepth = p[kchdepth] * 0.01f;
        s.width = p[kwidth] * 0.01f;
        s.dMix = p[kdmix] * 0.01f;
        s.dSamples = clampf(beats[pick(p[kdtime], 7)] * 60.0f / bpm * sr, 64.0f, Fx::kDl - 4.0f);
        s.dFb = p[kdfb] * 0.01f; s.dTone = p[kdtone] * 0.01f;
        s.rMix = p[krmix] * 0.01f * 0.9f; s.rSize = p[krsize] * 0.01f; s.rDamp = p[krdamp] * 0.01f; s.rMod = p[krmod] * 0.01f;
        s.low = std::pow(10.0f, p[klow] / 20.0f) - 1.0f; s.high = std::pow(10.0f, p[khigh] / 20.0f) - 1.0f;
        s.volume = std::pow(10.0f, p[kvolume] / 20.0f);
        return s;
    }

    // ---- notes ---------------------------------------------------------------------------------------------
    void noteOn(int ch, int n, int vel) {
        const Ctl& c = ctl;
        float from = c.glide > 0 ? lastPitch : -1.0f;
        lastPitch = float(n);
        if (c.mono) {
            if (stackN < 16) { stack[stackN] = n; stackCh[stackN++] = ch; }
            Voice& v = voice[0];
            bool tie = c.legato && v.active() && v.down;
            if (v.active() && c.glide > 0) from = v.pitch;
            v.start(shared, c, n, ch, vel, ++sequence, from, tie);
            return;
        }
        Voice* pick = nullptr;
        for (int i = 0; i < c.limit && !pick; i++)
            if (voice[i].active() && voice[i].note == n && voice[i].ch == ch) pick = &voice[i];   // re-struck: keeps ringing
        for (int i = 0; i < c.limit && !pick; i++)
            if (!voice[i].sounding()) pick = &voice[i];
        if (!pick) {
            pick = &voice[0];
            for (int i = 1; i < c.limit; i++) {
                Voice& v = voice[i];
                bool better = v.releasing != pick->releasing ? v.releasing
                              : v.releasing ? v.level < pick->level : v.stamp < pick->stamp;
                if (better) pick = &v;
            }
        }
        pick->start(shared, c, n, ch, vel, ++sequence, from, false);
    }
    void noteOff(int ch, int n) {
        const Ctl& c = ctl;
        if (c.mono) {
            for (int i = 0; i < stackN; i++)
                if (stack[i] == n && stackCh[i] == ch) {
                    for (int j = i; j + 1 < stackN; j++) { stack[j] = stack[j + 1]; stackCh[j] = stackCh[j + 1]; }
                    stackN--;
                    break;
                }
            Voice& v = voice[0];
            if (!v.active() || v.note != n) return;
            if (stackN > 0) {       // fall back to the key still held
                float from = v.pitch;
                v.start(shared, c, stack[stackN - 1], stackCh[stackN - 1], int(v.vel * 127), ++sequence,
                        c.glide > 0 ? from : -1.0f, true);
                return;
            }
            v.off(ctrl[ch].pedal);
            return;
        }
        for (auto& v : voice)
            if (v.active() && v.ch == ch && v.note == n && v.down) v.off(ctrl[ch].pedal);
    }
    void midi(const mpc::MidiEvent& e) {
        int ch = e.channel();
        Controls& k = ctrl[ch];
        if (e.isNoteOn()) { noteOn(ch, e.note(), e.velocity()); return; }
        if (e.isNoteOff()) { noteOff(ch, e.note()); return; }
        if (e.isPitchBend()) k.bend = e.pitchBend() / 8192.0f;
        if (e.isAftertouch()) k.pressure = e.data[1] / 127.0f;
        if (e.isController()) {
            int cc = e.controller();
            float x = e.controllerValue() / 127.0f;
            if (cc == 1) k.wheel = x;
            if (cc == 64) {
                k.pedal = x >= 0.5f;
                if (!k.pedal)
                    for (auto& v : voice)
                        if (v.active() && v.ch == ch && v.held) v.off(false);
            }
            if (cc == 121) k = Controls{};
            if (cc == 123 || cc == 120) {
                stackN = 0;
                for (auto& v : voice)
                    if (v.sounding() && v.ch == ch) {
                        if (cc == 120) v.kill(); else v.off(false);
                    }
            }
        }
    }

    // ---- Mutate: grow a new culture -------------------------------------------------------------------------
    float rnd() { seed = hash32(seed + 0x6d2b79f5u); return float(seed >> 8) * (1.0f / 16777216.0f); }
    void roll(int id, float lo, float hi, float amount, bool logScale = false) {
        float now = get(id), x = rnd();
        float to = logScale ? lo * std::pow(hi / lo, x) : lo + (hi - lo) * x;
        float v = logScale ? now * std::pow(to / std::max(now, 1e-6f), amount) : now + amount * (to - now);
        put(id, v);
    }
    void rollChoice(int id, int n, float amount) { if (rnd() < amount) put(id, float(int(rnd() * n * 0.9999f))); }
    void put(int id, float v) {
        const mpc::Param& d = param(id);
        v = clampf(v, d.min, d.max);
        if (d.kind != mpc::Param::Kind::Float) v = std::round(v);
        if (get(id) == v) return;
        set(id, v);
        if (!pendingReport[id]) { pendingReport[id] = true; reportLeft++; }
    }
    void mutate(float a) {
        rollChoice(khshape, kHammers, a);
        roll(khpos, 5, 95, a); roll(khwidth, 5, 85, a); roll(khforce, 60, 100, a);
        roll(kspeed, 20, 1500, a, true); roll(ktension, 15, 92, a); roll(kdecay, 1, 30, a, true); roll(khold, 55, 100, a);
        rollChoice(kpath, kPaths, a); roll(kpathmix, 0, 100, a);
        if (rnd() < 0.3f) roll(kpickup, 0, 60, a); else roll(kpickup, 0, 0, a);
        roll(ktilt, -30, 30, a);
        if (rnd() < a) put(kcells, float(1 + int(rnd() * 2.999f)));
        rollChoice(klinks, kLinks, a); rollChoice(kmshape, kMasses, a);
        if (rnd() < 0.5f) roll(kmamt, 10, 80, a); else roll(kmamt, 0, 0, a);
        roll(kcenter, 0, 60, a); roll(ksoften, 0, 50, a);
        if (rnd() < 0.35f) roll(kwild, 10, 70, a); else roll(kwild, 0, 0, a);
        if (rnd() < a) put(kspeedkey, rnd() < 0.5f ? 0.0f : rnd() < 0.5f ? 50.0f : 100.0f);
        if (rnd() < 0.5f) roll(kstir, 15, 70, a); else roll(kstir, 0, 0, a);
        roll(kstirrate, 0.05f, 6, a, true); roll(kstirmove, 0, 100, a);
        if (rnd() < 0.6f) roll(kspin, -100, 100, a); else roll(kspin, 0, 0, a);
        roll(kscanners, 1, rnd() < 0.5f ? 1.0f : 4.0f, a);
        if (rnd() < a) put(ksmode, rnd() < 0.6f ? 0.0f : float(1 + int(rnd() * 3.999f)));
        roll(kdetune, 5, 40, a); roll(kspread, 30, 100, a);
        if (rnd() < 0.25f) roll(kfmamt, 5, 40, a); else roll(kfmamt, 0, 0, a);
        rollChoice(kfmratio, 7, a);
    }
    // Tell the MPC about the values Mutate wrote, a few a block, so its knobs follow.
    void report() {
        for (int sent = 0, n = 0; n < Count && sent < 8 && reportLeft > 0; n++) {
            int j = (reportNext + n) % Count;
            if (!pendingReport[j]) continue;
            pendingReport[j] = false; reportLeft--; sent++;
            notifyHostParameterChanged(j);
            if (sent == 8 || reportLeft == 0) reportNext = (j + 1) % Count;
        }
    }

    // ---- the live picture: audio thread, once a block, bounded ---------------------------------------------
    void show(int frames) {
        const Voice* newest = nullptr;
        for (const auto& v : voice)
            if (v.active() && v.n > 0 && (!newest || v.stamp > newest->stamp)) newest = &v;
        float rate = std::min(1.0f, frames / (0.03f * sr));
        for (int b = 0; b < kLive; b++) {
            float x = 0.5f;
            if (newest) {
                const Voice& v = *newest;
                float pos = (b + 0.5f) * v.n / kLive;
                int i = std::min(v.n - 1, int(pos));
                x = 0.5f + 0.5f * clampf(v.x[i] / std::max(v.peak, 0.02f), -1, 1) * std::min(1.0f, v.level * 3);
            }
            cellLevel[b] += rate * (x - cellLevel[b]);
        }
        if (liveQuiet > 0) { liveQuiet -= frames; return; }
        if ((liveClock -= frames) > 0) return;
        liveClock = int(sr / 15);
        for (int n = 0, sent = 0; n < kLive && sent < kPerTick; n++) {
            int j = (liveNext + n) % kLive;
            int q = int(sat(cellLevel[j]) * (kCellFrames - 1) + 0.5f);
            if (q == shown[j]) continue;
            shown[j] = q;
            set(kcell1 + j, q / float(kCellFrames - 1));
            notifyHostParameterChanged(kcell1 + j);
            if (++sent == kPerTick) liveNext = (j + 1) % kLive;
        }
    }

  public:
    Culturez() : mpc::Plugin(infoForHost()) {
        for (int i = 0; i < MAXV; i++) { voice[i].index = i; voice[i].kill(); }
        bank();
        std::fill(shown, shown + kLive, -1);
        std::fill(cellLevel, cellLevel + kLive, 0.5f);
    }
    bool formatValue(int index, float value, std::string& out) override {
        if (index >= kSound || index == kmutate) { out.clear(); return true; }   // pictures and the button: no text
        if (index == kscanners) {
            char b[16]; std::snprintf(b, sizeof(b), "%.1f", double(value)); out = b; return true;
        }
        return false;
    }
    void prepare(double, int) override { reset(); }
    void reset() override { clear.store(true, std::memory_order_release); }

    void process(mpc::ProcessContext& ctx) override {
        if (ctx.numOutputs < 1) return;
        Patch p;
        for (int j = 0; j < Count; j++) {
            float x = get(j);
            p[j] = std::isfinite(x) ? x : param(j).def;
        }
        float rate = ctx.sampleRate >= 16000 && ctx.sampleRate <= 192000 ? float(ctx.sampleRate) : 44100;
        if (clear.exchange(false, std::memory_order_acq_rel) || sr != rate) {
            sr = rate;
            fx.sr = sr;
            fx.clear();
            for (auto& v : voice) v.kill();
            for (auto& k : ctrl) k = Controls{};
            stackN = 0; sequence = 0; lastPitch = -1; volume = 0;
            std::fill(shown, shown + kLive, -1);
            std::fill(cellLevel, cellLevel + kLive, 0.5f);
            liveQuiet = int(2 * sr);
            mutateLast = p[kmutate]; mutateArmed = true;      // a load writes the button too: that is not a press
            std::fill(pendingReport, pendingReport + Count, false); reportLeft = 0;
        }
        if (!mutateArmed) { mutateLast = p[kmutate]; mutateArmed = true; }
        if (std::fabs(p[kmutate] - mutateLast) > 0.25f) {
            mutateLast = p[kmutate];
            seed ^= hash32(uint32_t(sequence) * 2654435761u + uint32_t(ctx.numFrames) + uint32_t(p[khpos] * 977.0f));
            mutate(clampf(p[kmutamt] * 0.01f, 0.0f, 1.0f));
            for (int j = 0; j < Count; j++) p[j] = get(j);
        }
        if (reportLeft > 0) report();
        derive(p, ctx);
        Fx::Set set = effects(p, ctx);
        float volumeTarget = set.volume;
        if (volume <= 0) volume = volumeTarget;
        int event = 0, done = 0;
        while (done < ctx.numFrames) {
            while (event < ctx.numMidiEvents && ctx.midi[event].sampleOffset <= done) midi(ctx.midi[event++]);
            int n = std::min(TICK, ctx.numFrames - done);
            if (event < ctx.numMidiEvents) n = std::min(n, std::max(1, ctx.midi[event].sampleOffset - done));
            float l[TICK], r[TICK];
            for (int i = 0; i < n; i++) l[i] = r[i] = 0;
            for (int i = 0; i < MAXV; i++) {
                Voice& v = voice[i];
                if (!v.sounding()) continue;
                if (i >= ctl.limit && v.active() && !v.releasing) v.off(false);      // voices beyond a lowered limit let go
                v.render(shared, ctl, ctrl[v.ch], l, r, n);
            }
            volume += (volumeTarget - volume) * std::min(1.0f, n / (0.01f * sr));
            set.volume = volume;
            fx.process(l, r, n, set);
            for (int i = 0; i < n; i++) {
                ctx.outputs[0][done + i] = l[i];
                if (ctx.numOutputs > 1) ctx.outputs[1][done + i] = r[i];
            }
            done += n;
        }
        while (event < ctx.numMidiEvents) midi(ctx.midi[event++]);
        show(ctx.numFrames);
    }
};
GC_PLUGIN_ENTRY(Culturez)
