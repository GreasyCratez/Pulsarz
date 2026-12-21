// Pulsarz engine: the pulsar train (one voice = one train with three formants), the masks, the sub oscillator, Air,
// envelopes, the LFO and the effects. No allocation, locks, files or logging anywhere in here; buffers are members
// sized in the constructor and the wave / envelope tables are built once, before any audio runs.
//
// How a voice works.
//   One phase runs 0..1 at the pitch of the note: one turn is one PERIOD of the train. At the start of every period
//   the voice emits a PULSAR on each of its three formants: a short burst (the pulsaret) of `Cycles` turns of the
//   chosen wave at the formant's frequency, under the chosen envelope, and then silence until the period ends.
//   So the period sets the pitch and the burst sets the tone: a peak at the formant frequency that stays where it
//   is while the notes move, the way the shape of a mouth does (pulsar synthesis; with the Sine Sq wave, the Flat
//   envelope and Pulse Decay it is the classic VOSIM pulse train, each squared-sine pulse a fixed factor quieter
//   than the one before).
//   The burst is worked out from the period's own phase (formant phase = phase x formant / pitch), so it starts
//   exactly on the period and can never drift. A burst always ends on a whole turn of its wave, where every wave
//   is zero, so nothing is cut off: when the period is too short for all the cycles asked for, the burst has as
//   many as fit (at least one), and a formant below the pitch is raised to it. Everything that shapes a burst is
//   latched when its period starts, so a burst is never bent half way through.
//   MASKS decide period by period whether the pulsar sounds: Burst (so many on, so many off), Chance (a coin toss)
//   and Scatter (pulsars thrown left and right in turn). Jitter makes every period a little longer or shorter.
#pragma once
#include "pz_params.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace pz {
constexpr int TICK = 64, MAXV = 6, NF = 3, MAXCYC = 16, NWAVE = 5, NWIN = 6;
constexpr int WAVE_N = 1024, WIN_N = 256;
constexpr float kPi = 3.14159265358979f, kTwoPi = 6.28318530717959f;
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

// The pulsaret waves (one turn, all zero at both ends) and the envelopes over a whole burst.
struct Tables {
    float wave[NWAVE][WAVE_N + 1], win[NWIN][WIN_N + 1];
    Tables() {
        for (int i = 0; i <= WAVE_N; i++) {
            double x = double(i) / WAVE_N, a = 2 * 3.14159265358979323846 * x;
            double s = std::sin(a * 0.5);
            wave[0][i] = float(s * s);                                            // Sine Sq: the VOSIM pulse
            wave[1][i] = float(std::sin(a));
            wave[2][i] = float(x < 0.25 ? 4 * x : x < 0.75 ? 2 - 4 * x : 4 * x - 4);
            wave[3][i] = float((std::sin(a) + 0.5 * std::sin(2 * a)) / 1.3);      // Double: with its octave
            wave[4][i] = float((std::sin(a) + std::sin(2 * a) / 2 + std::sin(3 * a) / 3 + std::sin(4 * a) / 4) / 1.52);  // Buzz
        }
        for (int w = 0; w < NWAVE; w++) wave[w][0] = wave[w][WAVE_N] = 0;
        for (int i = 0; i <= WIN_N; i++) {
            double u = double(i) / WIN_N, g = (u - 0.5) / 0.19, h = std::sin(3.14159265358979323846 * u);
            win[0][i] = 1;                                                        // Flat
            win[1][i] = float(std::exp(-0.5 * g * g));                            // Gauss
            win[2][i] = float(std::exp(-5.5 * u));                                // Expodec: struck
            win[3][i] = float(std::exp(-5.5 * (1 - u)));                          // Rexpodec: the same, backwards
            win[4][i] = float(1 - u);                                             // Ramp
            win[5][i] = float(h * h);                                             // Hann
        }
    }
};
inline const Tables& tables() { static const Tables t; return t; }
// How loud a burst under each envelope is next to a flat one (so the Envelope knob does not also turn the volume).
constexpr float kWinGain[NWIN] = {1.0f, 1.55f, 2.1f, 2.1f, 1.5f, 1.45f};
// A E I O U, a man's voice in Hz (Peterson & Barney 1952 averages; "O" is their /aw/).
constexpr float kVowel[5][NF] = {{730, 1090, 2440}, {530, 1840, 2480}, {270, 2290, 3010}, {570, 840, 2410}, {300, 870, 2240}};

struct Env { float atk, dec, sus, rel; };
struct Lfo { float inc; int shape; float fadeTicks; };

// Everything the voices need, worked out from the parameters once a block.
struct Ctl {
    float sr = 44100;
    int wave = 0, window = 0, cycles = 3, burstOn = 1, burstOff = 0;
    float decay = 0.3f, chance = 1, jitter = 0, chirp = 0, scatter = 0, sub = 0, air = 0;
    float flog[NF] = {9.45f, 10.17f, 11.34f}, flevel[NF] = {1, 0.6f, 0.35f}, fpan[NF] = {0, -0.45f, 0.45f}, ftrack[NF] = {0, 0, 0};
    float vowel = 0, vowelAmt = 0, shift = 0;
    float eformant = 0, evowel = 0, edecay = 0, echirp = 0, vib = 0, lformant = 0, lvowel = 0, trem = 0;
    float vformant = 0, pformant = 0, pvowel = 0, wvowel = 0;
    Env amp{}, mod{};
    Lfo lfo{};
    int limit = 4; bool mono = false, legato = false;
    float octave = 0, glide = 0, bendRange = 2, fine = 0, velLevel = 0.4f, pressLevel = 0, wheelVib = 0;
};
struct Controls { float bend = 0, wheel = 0, pressure = 0; bool pedal = false; };

// What shapes one burst; `next` is refreshed every tick and becomes `cur` when a period starts.
struct Burst {
    float ratio[NF] = {1, 1, 1}, rn[NF] = {1, 1, 1}, comp[NF] = {1, 1, 1};
    int n[NF] = {1, 1, 1};
    float dp[MAXCYC] = {1}, chirp = 0;
    const float* wave = nullptr; const float* win = nullptr;
};

struct Voice {
    int index = 0, note = -1, ch = 0;
    float vel = 0, pitch = 60, target = 60, glideCoef = 1, level = 0, modLevel = 0;
    int stage = 0, modStage = 0;                  // 0 idle, 1 attack, 2 decay / sustain, 3 release
    bool down = false, releasing = false, held = false;
    unsigned stamp = 0;
    // the train
    float ph = 1, inc = 0.01f, jit = 1;
    Burst cur, next;
    int burstIdx = -1; bool gate = true, flip = false;
    uint32_t rng = 1;
    float lvNow[NF] = {0}, lvTo[NF] = {0}, pan[NF] = {0}, pl[NF] = {1, 1, 1}, pr[NF] = {1, 1, 1};
    float subNow = 0, subTo = 0, drive = 1, driveComp = 1;
    float ampNow = 0, ampTo = 0;
    int left = 0, age = 0;
    bool fresh = true;
    float lfoPhase = 0, lfoVal = 0, lfoA = 0, lfoB = 0, driftPhase = 0;

    bool active() const { return stage != 0; }
    bool sounding() const { return stage != 0 || left > 0; }
    void kill() {
        stage = modStage = 0; level = modLevel = 0; note = -1; down = releasing = held = false;
        left = 0; ampNow = ampTo = 0; fresh = true;
        for (int q = 0; q < NF; q++) lvNow[q] = lvTo[q] = 0;
    }
    void off(bool pedal) {
        down = false;
        if (pedal) { held = true; return; }
        held = false;
        if (stage) { stage = 3; releasing = true; }
        if (modStage) modStage = 3;
    }
    void start(const Ctl& c, int nn, int channel, int velocity, unsigned seq, float from, bool tie) {
        bool was = active();
        note = nn; ch = channel; stamp = seq; down = true; held = false; releasing = false;
        target = float(nn);
        if (from >= 0 && c.glide > 0) {
            pitch = from;
            glideCoef = 1.0f - std::exp(-float(TICK) / (c.sr * 0.001f * c.glide * 0.33f));
        } else { pitch = target; glideCoef = 1; }
        if (tie) return;                                   // legato: the envelopes carry on, only the pitch moves
        vel = velocity / 127.0f;
        if (!was) {
            ph = 1; burstIdx = -1; gate = true; flip = false; jit = 1;      // the first sample starts a period
            rng = hash32(seq * 2246822519u + uint32_t(nn)) | 1u;
            age = 0; lfoPhase = 0; lfoA = lfoB = 0; driftPhase = 0.37f * index; level = 0; modLevel = 0; left = 0;
            fresh = true;
        }
        stage = 1; modStage = 1;
    }

    static float envStep(float& lv, int& st, const Env& e) {
        if (st == 1) { lv += e.atk * (1.3f - lv); if (lv >= 1) { lv = 1; st = 2; } }
        else if (st == 2) lv += e.dec * (e.sus - lv);
        else if (st == 3) { lv += e.rel * (0 - lv); if (lv < 1e-4f) { lv = 0; st = 0; } }
        return lv;
    }
    float lfoStep(const Lfo& l) {
        float p = lfoPhase + l.inc;
        bool wrap = p >= 1;
        if (wrap) p -= std::floor(p);
        lfoPhase = p;
        float y;
        switch (l.shape) {
        case 0: y = fastSin(p); break;
        case 1: y = p < 0.25f ? 4 * p : p < 0.75f ? 2 - 4 * p : 4 * p - 4; break;
        case 2: y = 1 - 2 * p; break;
        case 3: y = p < 0.5f ? 1.0f : -1.0f; break;
        case 4:
            if (wrap || age == 0) lfoA = hashBi(stamp * 31u + uint32_t(age) * 7u);
            y = lfoA; break;
        default:
            if (wrap || age == 0) { lfoA = age == 0 ? 0 : lfoB; lfoB = hashBi(stamp * 17u + uint32_t(age) * 3u); }
            { float t = p * p * (3 - 2 * p); y = lerp(lfoA, lfoB, t); }
        }
        float fade = l.fadeTicks > 0 ? std::min(1.0f, age / l.fadeTicks) : 1.0f;
        return lfoVal = y * fade;
    }
    float rnd() { rng = rng * 1664525u + 1013904223u; return float(rng >> 8) * (1.0f / 16777216.0f); }   // 0..1

    // ---- once a tick (64 samples): envelopes, the LFO, pitch, and what the next burst will be -------------------
    void tick(const Ctl& c, const Controls& kc) {
        float ae = envStep(level, stage, c.amp);
        float me = envStep(modLevel, modStage, c.mod);
        float lf = lfoStep(c.lfo);
        age++;
        pitch += glideCoef * (target - pitch);
        float p = pitch + kc.bend * c.bendRange + c.fine + (c.vib + c.wheelVib * kc.wheel) * lf;
        float hz = clampf(440.0f * std::exp2((p + 12.0f * c.octave - 69.0f) / 12.0f), 0.25f, 0.24f * c.sr);
        inc = hz / c.sr;
        // the formants: the knobs, pulled towards the vowel, then moved together
        float v = sat(c.vowel + c.evowel * me + 0.5f * c.lvowel * lf + c.pvowel * kc.pressure + c.wvowel * kc.wheel) * 4.0f;
        int vi = std::min(3, int(v));
        float vf = v - vi;
        float oct = c.shift * (1.0f / 12.0f) + 3 * c.eformant * me + 2 * c.lformant * lf + 3 * c.vformant * (vel - 0.5f) +
                    3 * c.pformant * kc.pressure;
        const float top = 0.42f * c.sr;
        const Tables& tb = tables();
        Burst& b = next;
        for (int q = 0; q < NF; q++) {
            float vowelLog = lerp(std::log2(kVowel[vi][q]), std::log2(kVowel[vi + 1][q]), vf);
            float lg = lerp(c.flog[q], vowelLog, c.vowelAmt) + oct + c.ftrack[q] * (p - 60.0f) * (1.0f / 12.0f);
            float fq = clampf(std::exp2(clampf(lg, 3.0f, 15.0f)), hz, top);
            float ratio = std::max(1.0f, fq / hz);
            int n = std::max(1, std::min(c.cycles, int(ratio)));
            b.ratio[q] = ratio; b.n[q] = n; b.rn[q] = 1.0f / n;
            // a burst that fills little of its period is quiet: lift it some of the way (not all: sparse stays sparse)
            b.comp[q] = std::min(4.0f, std::pow(ratio * b.rn[q], 0.4f)) * kWinGain[c.window];
            float g = c.flevel[q];
            lvTo[q] = g * g * 0.30f;
            pan[q] = c.fpan[q];
        }
        float keep = sat(1.0f - sat(c.decay + c.edecay * me));
        b.dp[0] = 1;
        for (int k = 1; k < MAXCYC; k++) b.dp[k] = b.dp[k - 1] * keep;
        b.chirp = clampf(c.chirp + c.echirp * me, -1.0f, 1.0f) * 0.9f;
        b.wave = tb.wave[c.wave]; b.win = tb.win[c.window];
        subTo = c.sub * c.sub * 0.5f;
        if (fresh) { for (int q = 0; q < NF; q++) lvNow[q] = lvTo[q]; subNow = subTo; cur = next; fresh = false; }
        float velGain = 1 - c.velLevel + c.velLevel * vel * vel;
        float pressGain = 1 - c.pressLevel + c.pressLevel * kc.pressure;
        float tremGain = 1 - c.trem * (0.5f + 0.5f * lf);
        ampTo = ae * ae * velGain * pressGain * tremGain * (c.mono ? 2.0f : 1.0f);   // one voice alone: 6 dB up
        drive = 1 + 7 * c.air * c.air; driveComp = 1.0f / (1 + 1.9f * c.air * c.air);
    }
    // A period starts: latch the burst, toss the masks.
    void period(const Ctl& c) {
        cur = next;
        int span = c.burstOn + c.burstOff;
        if (++burstIdx >= span) burstIdx = 0;
        gate = burstIdx < c.burstOn;
        if (c.chance < 1 && rnd() >= c.chance) gate = false;
        jit = c.jitter > 0 ? 1.0f + 0.25f * c.jitter * c.jitter * (2 * rnd() - 1) : 1.0f;
        flip = !flip;
        for (int q = 0; q < NF; q++) {
            float side = (flip != bool(q & 1)) ? 1.0f : -1.0f;
            float a = (clampf(pan[q] + c.scatter * side, -1.0f, 1.0f) + 1) * 0.125f;      // an eighth of a turn at the centre
            pl[q] = 1.41421356f * fastSin(a + 0.25f); pr[q] = 1.41421356f * fastSin(a);
        }
    }

    void render(const Ctl& c, const Controls& kc, float* L, float* R, int nframes) {
        int done = 0;
        while (done < nframes) {
            if (left == 0) {
                ampNow = ampTo; subNow = subTo;
                for (int q = 0; q < NF; q++) lvNow[q] = lvTo[q];
                tick(c, kc);
                if (!active() && ampNow <= 0 && ampTo <= 0) return;
                left = TICK;
            }
            int m = std::min(nframes - done, left);
            const float inv = 1.0f / TICK;
            float t = float(TICK - left) * inv;
            const bool driven = drive > 1.001f, subOn = subNow > 0 || subTo > 0;
            bool on[NF];
            for (int q = 0; q < NF; q++) on[q] = lvNow[q] > 0 || lvTo[q] > 0;
            for (int i = 0; i < m; i++, t += inv) {
                float p = ph + inc * jit;
                if (p >= 1) { p -= 1; if (p >= 1) p = 0; period(c); }
                ph = p;
                float l = 0, r = 0;
                if (gate) {
                    const Burst& b = cur;
                    for (int q = 0; q < NF; q++) {
                        if (!on[q]) continue;
                        float x = p * b.ratio[q];
                        const int n = b.n[q];
                        if (x >= n) continue;                          // the silent part of the period
                        const float u = x * b.rn[q];
                        if (b.chirp != 0) x = (u + b.chirp * u * (1 - u)) * n;
                        int k = int(x);
                        if (k >= n) k = n - 1;
                        float wp = std::min(x - k, 0.99999f) * WAVE_N;
                        int wi = int(wp);
                        float y = b.wave[wi] + (wp - wi) * (b.wave[wi + 1] - b.wave[wi]);
                        float ep = u * WIN_N;
                        int ei = int(ep);
                        y *= (b.win[ei] + (ep - ei) * (b.win[ei + 1] - b.win[ei])) * b.dp[k] * b.comp[q] * lerp(lvNow[q], lvTo[q], t);
                        l += y * pl[q]; r += y * pr[q];
                    }
                }
                if (subOn) { float s = fastSin(p) * lerp(subNow, subTo, t); l += s; r += s; }
                if (driven) {
                    l = softClip(l * drive) * driveComp;
                    r = softClip(r * drive) * driveComp;
                }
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
            dc[0] += dcC * (l - dc[0]); dc[1] += dcC * (r - dc[1]);       // the drive can leave a little DC: block it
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
} // namespace pz
