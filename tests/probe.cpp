// Pulsarz engine probe: runs the real plugin class with no host.   build/probe [--wav]
// Checks the pitch, where a formant sits in the spectrum and that it stays there when the key moves, the VOSIM pulse
// decay, the burst and chance masks, every factory program (finite, bounded, audible, balanced left/right, ends after
// release), the live display's limits, played-again notes, a random-parameter stress run at three sample rates and
// block sizes from 1 to 512, and prints how fast it runs. Writes build/levels.txt for tools/bank.py --level.
#define GC_PLUGIN_ENTRY(X)
#include "../src/Pulsarz.cpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
using E = mpc::MidiEvent;
using Clock = std::chrono::steady_clock;

static void check(bool ok, const char* label) {
    if (!ok) { std::fprintf(stderr, "FAIL %s\n", label); std::exit(1); }
}
static Pulsarz* plugin;
static float L[512], R[512], *out[] = {L, R};
static double rate = 44100, spent = 0, bpm = 120, ppq = 0;
static bool playing = false;
static long rendered = 0;
static std::vector<float> tape;      // interleaved, when recording
static bool record = false;

static void block(int n, std::initializer_list<E> events = {}) {
    mpc::ProcessContext c;
    c.outputs = out; c.numOutputs = 2; c.numFrames = n;
    c.midi = events.begin(); c.numMidiEvents = int(events.size());
    c.sampleRate = rate;
    c.transport.valid = true; c.transport.tempoValid = true; c.transport.bpm = bpm;
    c.transport.playing = playing; c.transport.ppqValid = playing; c.transport.ppqPos = ppq;
    auto start = Clock::now();
    plugin->process(c);
    spent += std::chrono::duration<double>(Clock::now() - start).count();
    rendered += n;
    if (playing) ppq += n * bpm / (60.0 * rate);
    for (int j = 0; j < n; j++) {
        check(std::isfinite(L[j]) && std::isfinite(R[j]), "finite");
        check(std::fabs(L[j]) <= 1.0f && std::fabs(R[j]) <= 1.0f, "bounded");
        if (record) { tape.push_back(L[j]); tape.push_back(R[j]); }
    }
}
static void fresh(int program) {
    delete plugin;
    plugin = new Pulsarz();
    plugin->prepare(rate, 512);
    plugin->setProgram(program);
    plugin->reset();
    playing = false; ppq = 0;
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
// One formant and nothing else: no effects, no movement. Bare Train = one sine cycle that fills the period.
static void bare() {
    fresh(programCalled("Bare Train"));
    setp(kvolume, -6); setp(kvellevel, 0); setp(kwheelvib, 0); setp(kaatk, 1); setp(kasus, 100);
}
static double measureHz(double seconds) {
    double first = -1, last = -1; int n = 0; float prev = 0; long pos = 0;
    for (int s = 0; s < int(seconds * rate); s += 128) {
        block(128);
        for (int i = 0; i < 128; i++, pos++) {
            if (prev <= 0 && L[i] > 0) {
                double t = pos - 1 + (0 - prev) / double(L[i] - prev);
                if (first < 0) first = t; else { last = t; n++; }
            }
            prev = L[i];
        }
    }
    return n ? n * rate / (last - first) : 0;
}
static std::vector<double> capture(int N) {
    std::vector<double> x(N);
    for (int s = 0; s < N; s += 128) { block(128); for (int i = 0; i < 128; i++) x[s + i] = L[i]; }
    return x;
}
static double power(const std::vector<double>& x, double hz) {       // Blackman-Harris window, one DFT bin
    const double pi = 3.14159265358979323846;
    int N = int(x.size());
    double re = 0, im = 0, w = 2 * pi * hz / rate;
    for (int i = 0; i < N; i++) {
        double a = 2 * pi * i / N, v = x[i] * (0.35875 - 0.48829 * std::cos(a) + 0.14128 * std::cos(2 * a) - 0.01168 * std::cos(3 * a));
        re += v * std::cos(w * i); im -= v * std::sin(w * i);
    }
    return re * re + im * im;
}

static void pitch() {
    bare();
    block(128, {E::noteOn(0, 69, 100)});
    for (int i = 0; i < 40; i++) block(128);
    double hz = measureHz(2);
    std::printf("pitch: A4, one sine cycle a period, plays at %.3f Hz\n", hz);
    check(std::fabs(hz - 440) < 0.3, "A4 = 440 Hz");
    // off-harmonic power of that plain tone and of a sharp burst high up
    struct Case { int note; float cycles, formant; int wave, window; double limit; const char* what; };
    for (const Case& c : {Case{69, 1, 440, 1, 0, -60, "A4, one sine cycle filling the period"},
                          Case{60, 4, 2000, 0, 0, -38, "C4, four squared-sine pulses at 2 kHz"},
                          Case{84, 3, 5000, 4, 5, -30, "C6, three Buzz cycles at 5 kHz under Hann"}}) {
        bare();
        setp(kcycles, c.cycles); setp(kf1freq, c.formant); setp(kf1track, 0); setp(kwave, float(c.wave)); setp(kwindow, float(c.window));
        block(128, {E::noteOn(0, c.note, 100)});
        for (int i = 0; i < 80; i++) block(128);
        const int N = 16384;
        auto x = capture(N);
        double f0 = 440.0 * std::pow(2.0, (c.note - 69) / 12.0), on = 0, off = 0;
        for (int bin = 8; bin < N / 2; bin++) {
            double hz = bin * rate / N, nearest = std::round(hz / f0) * f0;
            bool harmonic = std::fabs(hz - nearest) < 8 * rate / N;
            if (!harmonic && (bin % 3)) continue;           // a third of the bins between harmonics is enough
            (harmonic ? on : off) += power(x, hz) * (harmonic ? 1 : 3);
        }
        double d = 10 * std::log10(off / on + 1e-30);
        std::printf("purity: %s: power between the harmonics %.1f dB\n", c.what, d);
        check(d < c.limit, "the train stays on its harmonics");
    }
}

// Where the strongest harmonic of a note is.
static double peakHz(int note) {
    block(128, {E::noteOn(0, note, 100)});
    for (int i = 0; i < 80; i++) block(128);
    auto x = capture(16384);
    double f0 = 440.0 * std::pow(2.0, (note - 69) / 12.0), best = 0, at = 0;
    for (int h = 1; h * f0 < 12000; h++) { double p = power(x, h * f0); if (p > best) { best = p; at = h * f0; } }
    return at;
}
static void formant() {
    // a fixed formant stays where it is while the keys move (constant formant) ...
    for (int note : {36, 48, 55}) {
        bare();
        setp(kf1freq, 1200); setp(kf1track, 0); setp(kcycles, 6); setp(kwindow, 1);
        double f0 = 440.0 * std::pow(2.0, (note - 69) / 12.0), at = peakHz(note);
        std::printf("formant: 1200 Hz fixed, note %d (%.1f Hz): strongest harmonic at %.0f Hz\n", note, f0, at);
        check(std::fabs(at - 1200) <= f0, "a fixed formant stays put");
    }
    // ... one that tracks the keys moves with them (constant wave): 1200 Hz at C4 is 4.587 x the pitch
    bare();
    setp(kf1freq, 1200); setp(kf1track, 100); setp(kcycles, 4); setp(kwindow, 1);
    double at = peakHz(48), f0 = 130.813;
    std::printf("formant: tracking the keys, C3: strongest harmonic at %.0f Hz (600 expected)\n", at);
    check(std::fabs(at - 600) <= f0, "a tracking formant follows the keys");
    // Formant Shift +12 doubles it; the vowel I pulls formant 1 to 270 Hz
    bare();
    setp(kf1freq, 600); setp(kf1track, 0); setp(kcycles, 6); setp(kwindow, 1); setp(kshift, 12);
    at = peakHz(36);
    std::printf("formant: 600 Hz shifted +12 st: %.0f Hz\n", at);
    check(std::fabs(at - 1200) <= 66, "Formant Shift moves the formant");
    bare();
    setp(kf1freq, 2000); setp(kf1track, 0); setp(kcycles, 6); setp(kwindow, 1); setp(kvowel, 50); setp(kvowelamt, 100);
    at = peakHz(36);
    std::printf("formant: Vowel I at full amount: formant 1 at %.0f Hz (270 expected)\n", at);
    check(std::fabs(at - 270) <= 66, "the vowel sets the formant");
}

// The classic pulse train: N squared-sine pulses, each a fixed factor quieter than the one before, then silence.
static void vosim() {
    bare();
    setp(kwave, 0); setp(kwindow, 0); setp(kcycles, 4); setp(kdecay, 30); setp(kf1freq, 1000); setp(kf1track, 0);
    block(128, {E::noteOn(0, 33, 100)});                 // A1 = 55 Hz: 802 samples a period, a pulse is 44.1
    for (int i = 0; i < 60; i++) block(128);
    auto x = capture(8192);
    // find a period: the first sample that moves after a long flat stretch (the output's DC blocker shifts the
    // silent part off zero, so levels are measured from where the flat stretch sits)
    int start = -1, quiet = 0;
    for (int i = 1; i < 4000 && start < 0; i++) { if (std::fabs(x[i] - x[i - 1]) < 2e-4) quiet++; else { if (quiet > 300) start = i; quiet = 0; } }
    check(start > 0, "the train has a silent part");
    double floor0 = x[start - 2];
    // a pulse's height over the line between the dips either side of it (the DC blocker tilts the floor a little)
    double peak[5] = {0};
    for (int k = 0; k < 5; k++) {
        double top = -1, a = x[start - 1 + int(std::lround(k * 44.1))], b = x[start - 1 + int(std::lround((k + 1) * 44.1))];
        for (int i = 0; i < 44; i++) top = std::max(top, x[start + int(k * 44.1) + i]);
        peak[k] = top - 0.5 * (a + b);
    }
    std::printf("vosim: pulse peaks %.4f %.4f %.4f %.4f, then %.5f; ratios %.3f %.3f %.3f (0.700 expected)\n", peak[0], peak[1], peak[2],
                peak[3], peak[4], peak[1] / peak[0], peak[2] / peak[1], peak[3] / peak[2]);
    for (int k = 1; k < 4; k++) check(std::fabs(peak[k] / peak[k - 1] - 0.7) < 0.03, "each pulse is the decay factor quieter");
    check(peak[4] < 0.03 * peak[0], "silence after the last pulse");
    double lowest = 1;
    for (int i = 0; i < 8192; i++) lowest = std::min(lowest, x[i] - floor0);
    check(lowest > -0.2 * peak[0], "squared-sine pulses stay on one side (but for the DC blocker's tilt)");
}

// Count the pulsars of a slow train in a stretch of time.
static int pulsars(double seconds) {
    int count = 0, quiet = 1000;
    for (int s = 0; s < int(seconds * rate); s += 64) {
        block(64);
        for (int i = 0; i < 64; i++) { if (std::fabs(L[i]) + std::fabs(R[i]) > 1e-4) { if (quiet > 400) count++; quiet = 0; } else quiet++; }
    }
    return count;
}
static void masks() {
    auto slow = [] {                                     // A1 five octaves down: 1.71875 pulsars a second
        bare();
        setp(koctave, -3); setp(kf1freq, 800); setp(kf1track, 0); setp(kcycles, 4); setp(karel, 5);
        block(64, {E::noteOn(0, 45, 100)});              // A2 = 110 Hz, three octaves down = 13.75 Hz
    };
    slow();
    int all = pulsars(8);
    slow(); setp(kburston, 2); setp(kburstoff, 3);
    int burst = pulsars(8);
    slow(); setp(kchance, 50);
    int half = pulsars(8);
    std::printf("masks: in 8 s at 13.75 Hz: %d pulsars; burst 2 on 3 off: %d (44 expected); chance 50 %%: %d\n", all, burst, half);
    check(std::abs(all - 110) <= 1, "one pulsar a period");
    check(std::abs(burst - 44) <= 2, "the burst mask keeps on / (on + off) of them");
    check(half > 35 && half < 75, "chance 50 % keeps about half");
    // scatter: pulsars land left and right in turn
    slow(); setp(kscatter, 100);
    double eL = 0, eR = 0, swing = 0;
    for (int s = 0; s < int(4 * rate); s += 64) {
        block(64);
        double a = 0, b = 0;
        for (int i = 0; i < 64; i++) { a += L[i] * L[i]; b += R[i] * R[i]; }
        eL += a; eR += b; swing += std::fabs(a - b);
    }
    std::printf("masks: scatter 100 %%: left / right balance %+.1f dB, %.0f %% of the energy on one side at a time\n",
                10 * std::log10(eL / eR), 100 * swing / (eL + eR));
    check(std::fabs(10 * std::log10(eL / eR)) < 1.5 && swing > 0.9 * (eL + eR), "scatter alternates the sides");
}

static void programs(bool wavs) {
    FILE* levels = std::fopen("build/levels.txt", "w");
    check(levels, "build/levels.txt");
    int count = plugin->numPrograms();
    for (int index = 0; index < count; index++) {
        fresh(index);
        std::string name = plugin->programName(index);
        bool mono = plugin->get(kvoices) < 1.5f;
        double eL = 0, eR = 0, tail = 0; float peak = 0;
        const int hold = int(3.0 * rate), total = int(5.0 * rate);
        record = wavs; tape.clear();
        for (int s = 0; s < total; s += 128) {
            if (s == 0 && mono) block(128, {E::noteOn(0, 36, 100)});
            else if (s == 0) block(128, {E::noteOn(0, 48, 100), E::noteOn(0, 55, 100), E::noteOn(0, 60, 100), E::noteOn(0, 64, 100)});
            else if (mono && s / 128 == hold / 256) block(128, {E::noteOn(0, 41, 100), E::noteOff(0, 36)});
            else if (s / 128 == hold / 128) block(128, {E::noteOff(0, 41), E::noteOff(0, 36), E::noteOff(0, 48), E::noteOff(0, 55), E::noteOff(0, 60), E::noteOff(0, 64)});
            else block(128);
            if (s < hold)
                for (int i = 0; i < 128; i++) {
                    eL += L[i] * L[i]; eR += R[i] * R[i];
                    peak = std::max(peak, std::max(std::fabs(L[i]), std::fabs(R[i])));
                }
        }
        if (wavs) { wav(("build/demo/" + name + ".wav").c_str()); }
        record = false;
        for (int s = 0; s < int(40 * rate); s += 512) block(512);
        for (int i = 0; i < 512; i++) tail = std::max(tail, double(std::fabs(L[i]) + std::fabs(R[i])));
        double rms = 10 * std::log10((eL + eR) / (2.0 * hold) + 1e-20), bal = 10 * std::log10((eL + 1e-20) / (eR + 1e-20));
        std::printf("%-18s RMS %6.1f dB  peak %5.2f  L-R %+4.1f dB  rest %.1e\n", name.c_str(), rms, peak, bal, tail);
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
        if (s / 128 == 600) { setp(kburston, 3); setp(kburstoff, 2); }
        snap(); block(128); int n = changed(); most = std::max(most, n); total += n;
        for (int j = klamp1; j < klamp1 + kLamps; j++) {
            float f = plugin->get(j) * 15;
            check(std::fabs(f - std::round(f)) < 1e-3f, "meter values sit on film-strip frames");
        }
    }
    std::printf("display: %d reports in 4 s of playing, at most %d in a block\n", total, most);
    check(total >= 4, "display moves while notes play");
    check(most <= 4 && total <= 4 * 50, "display stays inside its budget");
    check(std::fabs(plugin->get(kmask) * 71 - (2 * 9 + 2)) < 1e-3f, "the mask picture follows Burst On / Off");
    block(128, {E::noteOff(0, 60), E::noteOff(0, 67)});
    for (int s = 0; s < int(30 * rate); s += 512) block(512);
    for (int b = 0; b < kLamps; b++) check(plugin->get(klamp1 + b) == 0.0f, "meters are dark in silence");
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
            if (rnd() < 0.01f) { playing = !playing; ppq = rnd() * 64; }
            if (rnd() < 0.01f) bpm = 30 + rnd() * 300;
            int slot = int(rnd() * 8), note = 12 + int(rnd() * 108);
            if (rnd() < 0.5f) {
                if (held[slot]) block(n, {E::noteOff(0, held[slot])});
                else block(n, {E::noteOn(0, note, 1 + int(rnd() * 126), int(rnd() * n)), E::cc(0, 1, int(rnd() * 127)), E::cc(0, 64, rnd() < 0.3f ? 127 : 0)});
                held[slot] = held[slot] ? 0 : note;
            } else block(n);
            s += n;
        }
    }
    rate = 44100; bpm = 120; playing = false;
    std::printf("stress: random parameters, programs, resets, tempo, transport and notes at 44.1 / 48 / 96 kHz passed\n");
}

static void retrigger() {
    fresh(0);
    float worst = 0, prev = 0, peak = 0;
    for (int hit = 0; hit < 12; hit++) {
        block(128, {E::noteOn(0, 57, 120)});
        for (int k = 0; k < 20; k++) {
            if (k) block(128);
            for (int i = 0; i < 128; i++) { worst = std::max(worst, std::fabs(L[i] - prev)); peak = std::max(peak, std::fabs(L[i])); prev = L[i]; }
        }
    }
    std::printf("played again: largest step %.4f against a peak of %.3f\n", worst, peak);
    check(worst < 0.5f * peak + 0.02f, "notes played again do not pop");
}

static void speed() {
    struct Case { const char* what; int voices; bool all; };
    for (const Case& c : {Case{"4 voices, the first program", 3, false}, Case{"6 voices, 16 cycles, chirp, sub, air, all three formants", 4, true}}) {
        fresh(0);
        setp(kvoices, float(c.voices)); setp(kasus, 100);
        if (c.all) {
            setp(kcycles, 16); setp(kchirp, 60); setp(ksub, 50); setp(kair, 60); setp(kscatter, 50); setp(kjitter, 30);
            setp(kwindow, 1); setp(kf1level, 100); setp(kf2level, 100); setp(kf3level, 100); setp(klvowel, 50); setp(kvowelamt, 100);
        }
        block(128);
        std::vector<E> on;
        for (int i = 0; i < 6; i++) on.push_back(E::noteOn(0, 36 + 5 * i, 100));
        mpc::ProcessContext cx;
        cx.outputs = out; cx.numOutputs = 2; cx.numFrames = 128; cx.midi = on.data(); cx.numMidiEvents = 6; cx.sampleRate = rate;
        plugin->process(cx);
        spent = 0; rendered = 0;
        for (int s = 0; s < int(8 * rate); s += 128) block(128);
        std::printf("speed: %s: %.2f %% of one core of this computer (%.0f x real time)\n", c.what,
                    100 * spent / (rendered / rate), rendered / rate / spent);
    }
}

int main(int argc, char** argv) {
    bool wavs = argc > 1 && !std::strcmp(argv[1], "--wav");
    plugin = new Pulsarz();
    pitch();
    formant();
    vosim();
    masks();
    programs(wavs);
    display();
    retrigger();
    stress();
    speed();
    std::printf("probe: all checks passed\n");
    return 0;
}
