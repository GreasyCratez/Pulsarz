# GreasyCratez Pulsarz 0.1.0

![Pulsarz](docs/screenshots/pulsarz.png)

Standalone instrument • own skin • standard MIDI • 21 December 2026

A pulsar and VOSIM formant synthesizer for Akai MPC standalones. Every period of a note is one short **burst** of
sound (a pulsaret) followed by silence. How often the bursts come is the **pitch**; what is inside a burst is the
**formant**, a peak in the tone that stays where it is while you play, the way the shape of a mouth does. Each voice
makes three formants at once, each with its own frequency, level and place in the stereo picture, and a **Vowel**
control morphs them through A E I O U.

It is our own instrument, a child of several formant and pulsar designs: the 1970s squared-sine pulse-train voice
synthesis (VOSIM), pulsar synthesis with its pulsaret envelopes and masks, the two-formant digital oscillator models
of the 2010s Eurorack modules, and the analog formant oscillator with its constant-wave / constant-formant switch.
The engine, the programs and the panel are our own.

## Status (honest)

- **0.1.0, first release. Tested on an MPC Key 61** (MPC OS 3.11.0.12); not tested on other MPC models.
- **Built and tested on the PC** (2026-12-21): engine probe (A4 plays at 440.000 Hz; a formant set to 1200 Hz is the
  strongest harmonic within one harmonic of 1200 Hz at C2, C3 and G3; a tracking formant follows the keys; Formant
  Shift and the vowel land where they should; four squared-sine pulses with Pulse Decay 30 % measure 0.704 / 0.702 /
  0.700 from pulse to pulse; Burst 2 on 3 off keeps 44 of 110 pulsars; Scatter puts 99 % of the energy on one side
  at a time; every program finite, under full scale, balanced left / right and silent after release; display
  limits; played-again notes do not pop; a random stress run at 44.1 / 48 / 96 kHz), SDK validator 0 errors / 0
  warnings, host simulator 19 passed / 0 warnings / 0 failures, preset report PASS, logo check PASS, native + arm32 +
  arm64 builds, previews of all six pages looked at.
- Power between the harmonics (aliasing and noise): -93 dB for a plain sine train at A4, -75 dB for four squared-sine
  pulses at 2 kHz on C4, -42 dB for the harshest case tried (three Buzz cycles at 5 kHz on C6). High formants with
  the Buzz wave on high notes are the least clean.
- The 26 programs were levelled by measurement (-19 dB RMS for a held chord; plucked and sparse ones are held to the
  same peak instead). Demo renders: `python tools/build_all.py --wav` writes one
  WAV per program to `build/demo/`.
- Worth watching on other MPCs: the scope window (five pictures the plugin moves at most 12 times a second, and only when
  one changes), and the skin's film strips, which unpack to 8.3 MB.
- CPU on the PC: four voices of the first program use about 1.2 % of one core; the heaviest setting tried (six
  voices, 16 cycles, chirp, sub, air, three formants) 1.8 %. The MPC's processor is several times slower; no hardware
  figure is claimed. If the CPU meter climbs: lower **Voices** (PLAY).

## Pages

| Key | Page | What is on it |
|---|---|---|
| 1 | **PULSAR** | The scope window (a picture of the burst, the burst mask as sixteen pulses, a meter and the frequency of each formant, the vowel). PULSARET: Wave (Sine Sq, Sine, Triangle, Double, Buzz), Envelope (Flat, Gauss, Expodec, Rexpodec, Ramp, Hann), Cycles (1-16), Decay. TRAIN: Burst On, Burst Off, Chance, Jitter. BODY: Chirp, Scatter, Sub, Air |
| 2 | **FORMANT** | Formant 1-3: Freq, Level, Pan, Track. VOWEL: Vowel (A E I O U), Amount, Shift |
| 3 | **MOVE** | What the mod envelope moves (Formant, Vowel, Decay, Chirp), what the LFO moves (Vibrato, Formant, Vowel, Tremolo), what touch moves (velocity and pressure to Formant, pressure and wheel to Vowel) |
| 4 | **ENV** | Loudness envelope, mod envelope, LFO (Rate, Shape, Sync, Fade), PITCH (Octave -5..+2, Glide, Bend, Fine Tune) |
| 5 | **FX** | Chorus, delay (in time with the MPC), reverb, Drive, Low, High, Volume |
| 6 | **PLAY** | Voices (Mono, Legato, 2, 4, 6), Velocity, Pressure, Wheel Vib, and three short notes on how it works |

Every page is laid out in vertical columns of four for the Q-Links.

## Playing it

- **A voice**: turn **Vowel Amount** up (FORMANT) and play the **Vowel** knob, or let the mod wheel, pressure, the LFO
  or the envelope do it (MOVE).
- **The classic pulse train**: Wave = Sine Sq, Envelope = Flat, then **Cycles** and **Decay**: so many pulses, each a
  fixed factor quieter than the one before.
- **Track** (FORMANT) at 0 % keeps a formant at its frequency whatever you play (a vowel); at 100 % it follows the
  keys, so the wave keeps its shape (an ordinary oscillator). Formant 1 at 262 Hz, Track 100 %, Cycles 1 is a plain
  sine.
- **Masks**: Burst On / Off leaves bursts out in a pattern (1 on, 1 off sounds an octave lower), Chance tosses a coin
  for each, Scatter throws them left and right, Jitter loosens the timing into breath.
- **Below hearing**: with Octave at -4 or -5 the bursts come a few times a second. The train is then a rhythm and
  the key sets its speed (programs Geiger Rain and Pulsar Clock).
- A burst always ends on a whole cycle of its wave, so nothing clicks: when the period is too short for all the
  Cycles asked for, the burst has as many as fit, and a formant below the pitch of the note is raised to it.
  Everything that shapes a burst is fixed when its period starts, so at very low Octave settings the knobs of the
  PULSAR page act on the next burst, not the one sounding.

## Not in this version

No MPE (not asked for; per-note Vowel from slide would suit it), no overlapping bursts (a formant cannot go below the
pitch), no user pulsaret or envelope tables, no desktop (MPC software) layout (the desktop shows the touch pages side
by side), no BENT page, no hardware-controller CC map. Squared-sine pulses are one-sided; a 12 Hz filter at the
output removes the offset.

## Install

Copy the folder `GreasyCratez - VST - Pulsarz` into a `VST2 Plugins` folder on a drive of your MPC. The MPC needs
MPC OS 3.10.1 or later, and External plugins switched on: Preferences → Enhancements (Beta) → Enable Enhancements and
External Plugin Support. It is an instrument, so it does not run on the MPC Sample.

## Building

`python tools/build_all.py` from this folder (inside the MPC Plugin SDK at `plugins/Pulsarz`): parameter contract,
factory bank, engine probe, native build, skin, logo check, tile, arm32 + arm64, host simulator, preset report,
previews, zip. The panel plates in `tools/chassis/` are baked art: `python tools/panel_paint.py`, then
`blender -b -P tools/render_plates.py -- --page <PAGE>` for each page (Blender 5.x); the normal build never runs Blender.

All DSP is our own; no code, tables or samples from anyone else. The vowel frequencies are the published Peterson &
Barney (1952) averages.

## Changes

- **0.1.0**: first public release.

## Contact

Found a bug? Open an issue here with the plugin version, your MPC model and MPC OS version.
Anything else: [support@greasy.wtf](mailto:support@greasy.wtf). New releases and announcements:
[Discord](https://greasy.wtf/discord). Made something with it? We love being tagged:
[X @GreasyCratez](https://x.com/GreasyCratez) · [Instagram @greasy.wtf](https://instagram.com/greasy.wtf) ·
[Reddit u/GreasyCratez](https://www.reddit.com/user/GreasyCratez/),
or post it in #show-and-tell on [Discord](https://greasy.wtf/discord).
All GreasyCratez plugins: [greasy.wtf/cratez](https://greasy.wtf/cratez) and [mpcplug.com](https://mpcplug.com).
The plugins are free. [Leave a tip](https://ko-fi.com/greazy).

## Licence

MIT, Copyright (c) 2026 GreasyCratez. Fonts: Barlow Semi Condensed and Titillium Web (SIL Open Font License, see
`tools/fonts/`).
