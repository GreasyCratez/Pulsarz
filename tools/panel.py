"""One ordered contract for Pulsarz: the parameter list (order and ids are permanent once released), which page and
Q-Link column each parameter is on, and src/pz_params.h for the engine. tools/make_skin.py imports it to draw the skin.

    python tools/panel.py        writes src/pz_params.h and refreshes plugin.json
"""
import json, pathlib

VERSION = "0.1.0"
UID = "Plsz"
DESCRIPTION = ("Pulsar and VOSIM formant synthesizer. Every period of a note is one short burst of sound, a pulsaret, "
               "and then silence: the length of the period is the pitch, the tone inside the burst is the formant. "
               "Three formants a voice, each with its own frequency, level and place in the stereo picture; a vowel "
               "control that morphs them through A E I O U; five pulsaret waves and six envelopes, the classic "
               "squared-sine pulse train with decaying pulses among them; burst and chance masks that drop pulses "
               "for undertones and rhythms; a sub oscillator, drive, chorus, delay and reverb.")
root = pathlib.Path(__file__).resolve().parents[1]

WAVES = ["Sine Sq", "Sine", "Triangle", "Double", "Buzz"]
WINDOWS = ["Flat", "Gauss", "Expodec", "Rexpodec", "Ramp", "Hann"]
LSHAPES = ["Sine", "Triangle", "Saw", "Square", "Steps", "Drift"]
SYNC = ["Free", "8 Bars", "4 Bars", "2 Bars", "1 Bar", "1/2", "1/4", "1/8", "1/16"]
DIVS = ["1/16", "1/8 T", "1/8", "1/8 D", "1/4", "1/4 D", "1/2"]
VOICES = ["Mono", "Legato", "2", "4", "6"]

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


def whole(id, name, val, lo, hi, unit=""):
    add(id, name, val, lo, hi, unit, "int")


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

page("PULSAR")
col("PULSARET")             # the burst itself
choice("wave", "Wave", WAVES, 0)
choice("window", "Envelope", WINDOWS, 0)
whole("cycles", "Cycles", 3, 1, 16)
add("decay", "Pulse Decay", 30)
col("TRAIN")                # which pulsars of the train sound
whole("burston", "Burst On", 1, 1, 8)
whole("burstoff", "Burst Off", 0, 0, 8)
add("chance", "Chance", 100)
add("jitter", "Jitter", 0)
col("BODY")
add("chirp", "Chirp", 0, -100, 100)
add("scatter", "Scatter", 0)
add("sub", "Sub", 0)
add("air", "Air", 15)

page("FORMANT")
for n, (freq, level, pan) in enumerate(((700, 100, 0), (1150, 60, -45), (2600, 35, 45)), 1):
    col("FORMANT %d" % n)
    add("f%dfreq" % n, "F%d Freq" % n, freq, 60, 9000, "Hz", "log")
    add("f%dlevel" % n, "F%d Level" % n, level)
    add("f%dpan" % n, "F%d Pan" % n, pan, -100, 100)
    add("f%dtrack" % n, "F%d Track" % n, 0)
col("VOWEL")
add("vowel", "Vowel", 0)
add("vowelamt", "Vowel Amount", 0)
add("shift", "Formant Shift", 0, -24, 24, "st", dec=1)

page("MOVE")
col("ENVELOPE TO")
add("eformant", "Env Formant", 0, -100, 100)
add("evowel", "Env Vowel", 0, -100, 100)
add("edecay", "Env Decay", 0, -100, 100)
add("echirp", "Env Chirp", 0, -100, 100)
col("LFO TO")
add("vib", "Vibrato", 0)
add("lformant", "LFO Formant", 0, -100, 100)
add("lvowel", "LFO Vowel", 0, -100, 100)
add("trem", "Tremolo", 0)
col("TOUCH TO")
add("vformant", "Vel Formant", 0)
add("pformant", "Press Formant", 0)
add("pvowel", "Press Vowel", 0)
add("wvowel", "Wheel Vowel", 0)

page("ENV")
col("LOUDNESS")
adsr("a", "Amp", 8, 600, 85, 350)
col("MOD ENVELOPE")
adsr("m", "Mod", 4, 500, 20, 400)
col("LFO")
add("lrate", "LFO Rate", 5.5, 0.02, 30, "Hz", "log", dec=2)
choice("lshape", "LFO Shape", LSHAPES, 0)
choice("lsync", "LFO Sync", SYNC, 0)
add("lfade", "LFO Fade", 300, 0, 5000, "ms")
col("PITCH")
whole("octave", "Octave", 0, -5, 2)
add("glide", "Glide", 0, 0, 2000, "ms")
whole("bend", "Bend", 2, 1, 24, "st")
add("tune", "Fine Tune", 0, -100, 100, "ct")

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
add("rmix", "Reverb", 22)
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
choice("voices", "Voices", VOICES, 3)
add("vellevel", "Vel Level", 40)
add("presslevel", "Pressure Level", 0)
add("wheelvib", "Wheel Vibrato", 40)

# Display parameters, appended after the sound: how loud each formant is (three meters), which picture of the
# burst mask to show and which picture of the burst (wave x envelope). Not on a Q-Link, not automatable, no value text. The engine sets them (Pulsarz.cpp, show()).
LAMPS = 3
page("LIVE")
col("LIVE")
for i in range(LAMPS):
    add("lamp%d" % (i + 1), "Meter %d" % (i + 1), 0, 0, 1, "")
add("mask", "Mask View", 0, 0, 1, "")
add("scope", "Scope View", 0, 0, 1, "")

ID = {p[0]: i for i, p in enumerate(params)}
SOUND = ID["lamp1"]      # number of sound parameters (programs set these)
TABS = [("PULSAR", 0, 0), ("FORMANT", 1, 0), ("MOVE", 2, 0), ("ENV", 3, 0), ("FX", 4, 0), ("PLAY", 5, 0)]


def generate():
    path = root / "plugin.json"
    p = json.loads(path.read_text())
    p.update(version=VERSION, uid=UID, url="https://greasy.wtf/cratez", description=DESCRIPTION)
    path.write_text(json.dumps(p, indent=2) + "\n")
    enum = ", ".join("k" + a[0] for a in params)
    counts = "constexpr int kSound = k%s, kLamps = %d;" % (params[SOUND][0], LAMPS)
    src = ["// Written by tools/panel.py: do not edit. The order and the ids are permanent.", "#pragma once",
           '#include "mpc_plugin.h"', "namespace pz {", "enum Param { " + enum + ", Count };", counts,
           "inline mpc::Param descriptor(int i) {", "    switch (i) {"]
    for i, (id, name, v, lo, hi, u, k, c, dec) in enumerate(params):
        a = '%s,%s,%s,"%s"' % (lo, hi, v, u)
        if k in ("float", "log"):
            a += ",%d" % dec
        if k == "choice":
            a = "{" + ",".join(json.dumps(t) for t in c) + "}," + str(v)
        src.append('    case %d: return mpc::%sParam("%s","%s",%s);' % (i, k, id, name, a))
    (root / "src/pz_params.h").write_text("\n".join(src + ["    default: return {};", "    }", "}", "}"]) + "\n")
    print("panel: %d parameters (%d sound + %d display), %d pages" % (len(params), SOUND, len(params) - SOUND, len(TABS)))


if __name__ == "__main__":
    generate()
