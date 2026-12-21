// GreasyCratez Pulsarz: a pulsar and VOSIM formant synthesizer.
//
// Signal flow:
//   MIDI -> up to six voices. A voice is one PULSAR TRAIN (src/pz_engine.h): every period of the note it emits one
//   short burst on each of three FORMANTS (so many cycles of a wave at the formant's frequency, under an envelope)
//   and is then silent until the next period. The period is the pitch; the bursts are the tone.
//   The formants' frequencies come from their knobs, pulled towards a VOWEL (A E I O U) by Vowel Amount, moved
//   together by Formant Shift, the mod envelope, the LFO, velocity and pressure; Track makes one follow the keys.
//   Masks (Burst On / Off, Chance) drop whole pulsars, Scatter throws them left and right, Jitter loosens the period.
//   -> formants panned and summed, + Sub (a sine at the pitch) -> Air (drive) -> loudness envelope
//   -> sum of the voices -> width -> drive -> low / high shelves -> chorus -> ping-pong delay (in time with the MPC)
//      -> reverb -> volume -> soft clip -> out.
//
// Parameters (the list, order and ids live in tools/panel.py, which writes src/pz_params.h; never reorder them):
//   0 Volume (the MPC nudges parameter 0 on every load, so it is the harmless one), then PULSAR (the burst, the
//   masks, the body), FORMANT (three formants and the vowel), MOVE (what the envelope, LFO and touch move), ENV,
//   FX, PLAY. The last 5 are display parameters (Meter 1-3: how loud each formant is; Mask View and Scope View: which
//   picture of the burst mask and of the burst to show). They are worked out once a block on the audio thread and reported about 12 times a
//   second, only when a picture would change, never in the two seconds after a load. Nothing in the sound reads them.
#include "pz_engine.h"
#include "pz_bank.h"
#include "gc_preset_report.h"

using namespace pz;

class Pulsarz : public mpc::Plugin {
    Ctl ctl;
    Fx fx;
    Voice voice[MAXV];
    Controls ctrl[16]{};
    std::atomic<bool> clear{true};
    float sr = 44100, lastPitch = -1, volume = 0, bpm = 120;
    unsigned sequence = 0;
    int stack[16]{}, stackCh[16]{}, stackN = 0;       // held notes, for Mono and Legato
    // live display
    static constexpr int kMeterFrames = 16, kShow = kLamps + 2;
    int shown[kShow], liveClock = 0, liveQuiet = 0;
    float lampLevel[kLamps]{};

    static mpc::PluginInfo infoForHost() {
        mpc::PluginInfo i;
        i.name = "Pulsarz";
        i.vendor = "GreasyCratez";
        i.isInstrument = true;
        i.uniqueId = MPC_FOURCC('P', 'l', 's', 'z');
        i.version = 1000;                               // 0.1.0 = X*10000 + Y*1000 + Z*10
        i.numInputs = 0;
        i.numOutputs = 2;
        i.tailSamples = 441000;
        return i;
    }

    void bank() {
        Patch seedPatch{};
        for (int j = 0; j < Count; j++) {
            auto d = descriptor(j);
            if (j >= kSound) d.automatable = false;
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
    static int whole(float x) { return int(std::floor(x + 0.5f)); }

    // ---- parameters -> engine settings, once a block ------------------------------------------------------
    void derive(const Patch& p, const mpc::ProcessContext& ctx) {
        Ctl& c = ctl;
        c.sr = sr;
        bpm = float(ctx.transport.bpm);
        if (!ctx.transport.tempoValid || !(bpm >= 20 && bpm <= 400)) bpm = 120;
        c.wave = pick(p[kwave], NWAVE); c.window = pick(p[kwindow], NWIN);
        c.cycles = std::min(MAXCYC, std::max(1, whole(p[kcycles])));
        c.decay = p[kdecay] * 0.01f;
        c.burstOn = std::min(8, std::max(1, whole(p[kburston])));
        c.burstOff = std::min(8, std::max(0, whole(p[kburstoff])));
        c.chance = p[kchance] * 0.01f; c.jitter = p[kjitter] * 0.01f;
        c.chirp = p[kchirp] * 0.01f; c.scatter = p[kscatter] * 0.01f; c.sub = p[ksub] * 0.01f; c.air = p[kair] * 0.01f;
        for (int q = 0; q < NF; q++) {
            int o = q * (kf2freq - kf1freq);
            c.flog[q] = std::log2(clampf(p[kf1freq + o], 20.0f, 20000.0f));
            c.flevel[q] = p[kf1level + o] * 0.01f; c.fpan[q] = p[kf1pan + o] * 0.01f; c.ftrack[q] = p[kf1track + o] * 0.01f;
        }
        c.vowel = p[kvowel] * 0.01f; c.vowelAmt = p[kvowelamt] * 0.01f; c.shift = p[kshift];
        c.eformant = p[keformant] * 0.01f; c.evowel = p[kevowel] * 0.01f; c.edecay = p[kedecay] * 0.01f; c.echirp = p[kechirp] * 0.01f;
        c.vib = p[kvib] * 0.01f; c.lformant = p[klformant] * 0.01f; c.lvowel = p[klvowel] * 0.01f; c.trem = p[ktrem] * 0.01f;
        c.vformant = p[kvformant] * 0.01f; c.pformant = p[kpformant] * 0.01f; c.pvowel = p[kpvowel] * 0.01f; c.wvowel = p[kwvowel] * 0.01f;
        c.amp = {envCoef(p[kaatk], sr), envCoef(p[kadec], sr), p[kasus] * 0.01f, envCoef(p[karel], sr)};
        c.mod = {envCoef(p[kmatk], sr), envCoef(p[kmdec], sr), p[kmsus] * 0.01f, envCoef(p[kmrel], sr)};
        static const float beats[] = {0, 32, 16, 8, 4, 2, 1, 0.5f, 0.25f};
        int sync = pick(p[klsync], 9);
        float hz = sync > 0 ? bpm / (60.0f * beats[sync]) : p[klrate];
        c.lfo = {hz * TICK / sr, pick(p[klshape], 6), p[klfade] * 0.001f * sr / TICK};
        static const int limits[] = {1, 1, 2, 4, 6};
        int mode = pick(p[kvoices], 5);
        c.limit = limits[mode]; c.mono = mode < 2; c.legato = mode == 1;
        c.octave = float(whole(p[koctave]));
        c.glide = p[kglide]; c.bendRange = p[kbend]; c.fine = p[ktune] * 0.01f;
        c.velLevel = p[kvellevel] * 0.01f; c.pressLevel = p[kpresslevel] * 0.01f; c.wheelVib = p[kwheelvib] * 0.01f;
    }
    Fx::Set effects(const Patch& p) const {
        Fx::Set s;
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
            v.start(c, n, ch, vel, ++sequence, from, tie);
            return;
        }
        Voice* pick = nullptr;
        for (int i = 0; i < c.limit && !pick; i++)
            if (voice[i].active() && voice[i].note == n && voice[i].ch == ch) pick = &voice[i];   // played again: same voice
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
        pick->start(c, n, ch, vel, ++sequence, from, false);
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
                v.start(c, stack[stackN - 1], stackCh[stackN - 1], int(v.vel * 127), ++sequence,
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

    // ---- the live picture: audio thread, once a block, bounded ---------------------------------------------
    void show(int frames) {
        float loud = 0;
        for (const auto& v : voice)
            if (v.active()) loud = std::max(loud, v.level);
        float rate = std::min(1.0f, frames / (0.03f * sr));
        for (int b = 0; b < kLamps; b++) {
            float x = loud > 0 ? sat(ctl.flevel[b] * std::min(1.0f, loud * 1.5f)) : 0.0f;
            lampLevel[b] += rate * (x - lampLevel[b]);
        }
        if (liveQuiet > 0) { liveQuiet -= frames; return; }
        if ((liveClock -= frames) > 0) return;
        liveClock = int(sr / 12);
        int want[kShow];
        for (int b = 0; b < kLamps; b++) want[b] = int(sat(lampLevel[b]) * (kMeterFrames - 1) + 0.5f);
        want[kLamps] = (ctl.burstOn - 1) * 9 + ctl.burstOff;          // 72 pictures: 1-8 on, 0-8 off
        want[kLamps + 1] = ctl.wave * NWIN + ctl.window;              // 30 pictures of the burst
        for (int j = 0; j < kShow; j++) {
            if (want[j] == shown[j]) continue;
            shown[j] = want[j];
            set(klamp1 + j, j < kLamps ? want[j] / float(kMeterFrames - 1) : want[j] / (j == kLamps ? 71.0f : float(NWAVE * NWIN - 1)));
            notifyHostParameterChanged(klamp1 + j);
        }
    }

  public:
    Pulsarz() : mpc::Plugin(infoForHost()) {
        tables();                                      // build the wave and envelope tables now, not in process()
        for (int i = 0; i < MAXV; i++) { voice[i].index = i; voice[i].kill(); }
        bank();
        std::fill(shown, shown + kShow, -1);
    }
    bool formatValue(int index, float value, std::string& out) override {
        if (index >= kSound) { out.clear(); return true; }               // pictures: no text
        char b[16];
        if (index == kcycles) { std::snprintf(b, sizeof(b), "x %d", whole(value)); out = b; return true; }
        if (index == kburstoff && whole(value) == 0) { out = "None"; return true; }
        if (index == koctave) { std::snprintf(b, sizeof(b), "%+d", whole(value)); out = b; return true; }
        if (index == kvowel) {
            static const char* names[] = {"A", "A > E", "E", "E > I", "I", "I > O", "O", "O > U", "U"};
            float v = sat(value * 0.01f) * 4;
            int i = std::min(4, int(v + 0.5f));
            out = names[std::fabs(v - i) < 0.18f ? 2 * i : 2 * std::min(3, int(v)) + 1];
            return true;
        }
        if (index == kf1pan || index == kf2pan || index == kf3pan) {
            int v = whole(value);
            if (v == 0) out = "Centre"; else { std::snprintf(b, sizeof(b), "%c %d", v < 0 ? 'L' : 'R', std::abs(v)); out = b; }
            return true;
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
            std::fill(shown, shown + kShow, -1);
            std::fill(lampLevel, lampLevel + kLamps, 0.0f);
            liveQuiet = int(2 * sr);
        }
        derive(p, ctx);
        Fx::Set set = effects(p);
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
                v.render(ctl, ctrl[v.ch], l, r, n);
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
GC_PLUGIN_ENTRY(Pulsarz)
