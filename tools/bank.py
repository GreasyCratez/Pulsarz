"""Pulsarz factory programs: the source of truth. Writes src/pz_bank.h.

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
PEAK_MAX = 0.62         # ... but never a peak above this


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


def fm(n, freq=None, level=None, pan=None, track=None):
    v = {"f%dfreq" % n: freq, "f%dlevel" % n: level, "f%dpan" % n: pan, "f%dtrack" % n: track}
    return {k: x for k, x in v.items() if x is not None}


def formants(a, b, c, track=None):
    return {**fm(1, a, track=track), **fm(2, b, track=track), **fm(3, c, track=track)}


DRY = dict(chorus=0, rmix=0, dmix=0)
PAD = dict(aatk=450, arel=2200, asus=100)
PLUCK = dict(aatk=2, asus=0)

PROGRAMS = [
    # ---- the classic train and the voice ----
    prog("Pulse Train One"),
    prog("Talking Head", vowelamt=100, lvowel=70, lrate=0.35, lshape="Triangle", lfade=0, window="Hann", cycles=4,
         decay=15, chorus=20, rmix=25),
    prog("Choir Of Pulses", voices="6", vowelamt=100, wvowel=100, lvowel=20, lrate=0.2, **PAD, window="Gauss", cycles=5,
         decay=10, jitter=15, vib=8, lfade=800, chorus=45, rmix=45, scatter=30, width=140),
    prog("Wow Pluck", vowelamt=100, evowel=100, matk=2, mdec=700, msus=0, mrel=500, **PLUCK, adec=1400, arel=700,
         window="Hann", cycles=4, decay=10, air=30, dmix=18, rmix=20),
    prog("Vowel Pad", voices="6", **PAD, vowelamt=100, vowel=50, lvowel=40, lsync="2 Bars", lfade=0, window="Hann",
         cycles=4, decay=15, jitter=10, chorus=50, rmix=50, scatter=25, width=140),
    prog("Whisper", vowelamt=100, vowel=75, jitter=100, chance=80, window="Gauss", cycles=3, air=0, aatk=200,
         arel=900, asus=100, scatter=40, rmix=40, chorus=20, lvowel=25, lrate=0.4),
    prog("Robot Says", voices="Mono", vowelamt=100, lvowel=100, lshape="Steps", lsync="1/8", lfade=0, wave="Buzz",
         cycles=2, decay=0, air=40, dmix=15, rmix=12, chorus=0, sub=25),
    prog("Pressure Talk", voices="Legato", glide=50, vowelamt=100, pvowel=100, pformant=15, presslevel=30,
         window="Hann", cycles=3, decay=20, vib=6, lfade=600, wheelvib=60, rmix=25, dmix=12),
    prog("Throat Drone", octave=-1, vowelamt=100, lvowel=100, lshape="Drift", lrate=0.12, lfade=0, aatk=1500, arel=4000,
         asus=100, jitter=25, sub=35, rmix=55, rsize=85, cycles=6, window="Gauss", scatter=40, chorus=30),
    # ---- constant wave: the formants follow the keys ----
    prog("Soft Organ", wave="Sine", cycles=1, decay=0, **formants(262, 524, 1048, track=100), **fm(2, level=60, pan=-30),
         **fm(3, level=35, pan=30), air=5, chorus=30, rmix=25, arel=250),
    prog("Hollow Keys", wave="Triangle", window="Ramp", cycles=2, decay=0, **formants(524, 1570, 2620, track=100),
         aatk=2, adec=1500, arel=600, asus=20, eformant=20, mdec=500, vformant=40, chorus=25, rmix=22),
    prog("Glass Bursts", wave="Sine", window="Expodec", cycles=8, decay=0, **formants(1800, 2700, 4100, track=100),
         **PLUCK, adec=1300, arel=1300, rmix=40, dmix=20, chorus=15, air=0, scatter=20),
    prog("Brass Pulse", wave="Buzz", window="Rexpodec", cycles=2, decay=0, **formants(600, 1200, 2400), eformant=45,
         matk=60, mdec=600, msus=50, aatk=30, arel=300, air=40, chorus=15, rmix=25, **fm(1, track=40), **fm(2, track=40)),
    prog("Decay Pluck", cycles=8, decay=92, edecay=-92, matk=1, mdec=450, msus=0, **PLUCK, adec=1600, arel=800,
         **formants(900, 1800, 3100), window="Flat", dmix=20, rmix=28, chorus=20, vformant=30),
    # ---- bass and leads ----
    prog("Barrel Bass", voices="Mono", octave=-1, wave="Triangle", window="Ramp", cycles=1, **fm(1, 220, track=100),
         **fm(2, level=0), **fm(3, level=0), eformant=40, mdec=250, msus=10, sub=50, air=45, arel=160, **DRY),
    prog("Half Rate Bass", voices="Mono", octave=0, burston=1, burstoff=1, cycles=2, decay=20, **fm(1, 400), **fm(2, 800, 45),
         **fm(3, level=0), eformant=35, mdec=220, msus=0, sub=60, air=35, arel=150, **DRY),
    prog("Reed Voice", voices="Legato", glide=60, wave="Buzz", window="Hann", cycles=2, vowelamt=70, vowel=25,
         pformant=30, vib=6, lfade=500, wheelvib=60, air=25, rmix=22, chorus=10),
    prog("Formant Lead", voices="Legato", glide=40, wave="Double", window="Gauss", cycles=3, **fm(1, 900, track=50),
         **fm(2, 1800, track=50), eformant=35, mdec=400, dmix=22, dtime="1/8 D", air=35, rmix=20, vib=5, lfade=400),
    # ---- masks ----
    prog("Undertone Mask", octave=1, burston=2, burstoff=1, cycles=4, window="Hann", **formants(900, 1500, 2800),
         chorus=25, rmix=30, arel=600),
    prog("Scatter Field", octave=1, scatter=100, burston=1, burstoff=2, window="Gauss", cycles=5,
         **formants(1200, 2000, 3200), aatk=400, arel=2500, asus=100, rmix=55, chorus=30, width=160),
    prog("Coin Toss", chance=55, scatter=80, wave="Sine", window="Expodec", cycles=6, **formants(800, 1700, 3000),
         rmix=40, dmix=25, asus=100, arel=700),
    # ---- below hearing: the train is a rhythm, the key sets its speed ----
    prog("Geiger Rain", octave=-4, chance=40, scatter=100, wave="Sine", window="Expodec", cycles=12,
         **formants(1500, 2600, 4200), jitter=60, asus=100, aatk=1, arel=300, rmix=50, dmix=30, chorus=0, air=0),
    prog("Pulsar Clock", octave=-4, burston=3, burstoff=1, cycles=4, decay=40, **formants(500, 1200, 2400), scatter=60,
         asus=100, aatk=1, arel=200, dmix=25, dtime="1/8", rmix=30, chorus=0),
    # ---- chirps and odd ones ----
    prog("Chirp Birds", octave=1, chirp=80, echirp=-100, wave="Sine", window="Gauss", cycles=10,
         **formants(2400, 3600, 5200), lrate=9, lformant=20, lfade=0, matk=1, mdec=350, msus=0, adec=500, asus=30,
         arel=400, rmix=40, dmix=25, scatter=50),
    prog("Zap Kit", echirp=100, eformant=80, matk=1, mdec=120, msus=0, **PLUCK, adec=260, arel=160, wave="Sine",
         cycles=8, decay=0, **fm(1, 300), **fm(2, 600, 50), **fm(3, level=0), air=40, rmix=15, chorus=0, dmix=0),
    prog("Bare Train", wave="Sine", cycles=1, decay=0, **fm(1, 262, 100, 0, 100), **fm(2, level=0), **fm(3, level=0),
         air=0, arel=200, glide=0, **DRY),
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
    out = ["// Written by tools/bank.py: do not edit.", "#pragma once", '#include "pz_params.h"', "namespace pz {",
           "struct BankValue { int id; float value; };", "struct BankProgram { const char* name; int count; BankValue values[56]; };",
           "static const BankProgram factoryBank[] = {"]
    for name, v in PROGRAMS:
        v = dict(v)
        if name in levels:
            v["volume"] = levels[name]
        for k, x in v.items():
            _, _, _, lo, hi, _, _, _, _ = panel.params[panel.ID[k]]
            assert lo <= x <= hi, (name, k, x)
        assert len(v) <= 56 and len(name) <= 24, name
        items = ", ".join("{k%s, %gf}" % (k, x) if isinstance(x, float) and x != int(x) else "{k%s, %d}" % (k, x)
                          for k, x in v.items())
        out.append('    {"%s", %d, {%s}},' % (name, len(v), items))
    out += ["};", "}"]
    (root / "src/pz_bank.h").write_text("\n".join(out) + "\n")
    print("bank: %d programs%s" % (len(PROGRAMS), "" if levels else " (not levelled yet)"))


if __name__ == "__main__":
    main()
