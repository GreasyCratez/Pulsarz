"""panel_geom.py - where everything sits on Pulsarz's six pages, in final screen pixels (1280 x 628).

The print painter (panel_paint.py), the Blender bake (render_plates.py) and the skin (make_skin.py) all read this one
file, so the art, the hardware and the touch areas cannot drift apart. It needs only panel.py (the parameter contract).

The bake's camera is orthographic and tilted TILT degrees, so a rectangle on the panel stays a rectangle on the screen
and a point of the panel's top lands exactly where it is written here. Only things that stand up shift upwards, by
height * sin(TILT) * PPU pixels (a knob's cap: about 9 px).

The instrument: a warm anthracite steel panel between two dark oak cheeks, brass trim. Every Q-Link column is a
printed frame with an ivory header tab; in it up to four cells, each a knob on the left, its name in print and its
live value in a small glass read-out. MIXTUR adds the string window on the left (eight strings, one per oscillator)
and the two sequences' step lights under it.
"""
import math

import panel

W, H = 1280, 628
PPU = 100.0
TILT = 15.0
CT = math.cos(math.radians(TILT))    # a circle on the panel is this much flatter on the screen
PANEL_Z = 0.42                    # top of the panel over the chassis
CHEEK = 36                        # each wooden cheek, in screen pixels
KNOB = (0.33, 0.37)               # skirt radius and height, in units (1 unit = PPU pixels)
CAP = 0.56                        # the cap's radius, in skirt radii
SWEEP = 270.0                     # a knob's travel in degrees, centred on 12 o'clock

HEADER_Y = 32                     # centre line of the header print
COL_TOP, COL_BOT = 64, 620        # a column's printed frame
TAB_H = 26                        # its header tab
ROW0, PITCH, CELL_H = 98, 129, 124
WIN_H = 42                        # a read-out's glass


def columns_x(page):
    """(x of the first column, column width, gap)."""
    return (470, 250, 8) if page == "PULSAR" else (44, 292, 8)


def cell_rect(page, c, r):
    x0, w, gap = columns_x(page)
    x = x0 + (w + gap) * c
    return (x + 5, ROW0 + PITCH * r, x + w - 5, ROW0 + PITCH * r + CELL_H)


def parts(cell):
    """Where a cell's parts are: knob centre on the panel, the name's left-middle point, the read-out's glass."""
    x0, y0, x1, y1 = cell
    return dict(knob=(x0 + 50, y0 + 66), name=(x0 + 104, y0 + 36), window=(x0 + 100, y0 + 56, x1 - 5, y0 + 56 + WIN_H))


# ---- PULSAR's left side: the scope window ----------------------------------------------------------------------------
LAMP_FRAME = (44, COL_TOP, 462, COL_BOT)
LAMP_GLASS = (62, 104, 444, 500)          # the window's glass
SCOPE = (85, 130, 336, 88)                # the picture of the burst: x, y, width, height
MASK = (85, 256, 336, 24)                 # the row of sixteen pulses
METER_X, METER_W, METER_H = 116, 196, 22  # a formant's meter
METER_Y = (312, 358, 404)                 # centre lines of the three meters
METER_VALUE = (322, 116, 34)              # the formant's frequency beside its meter: x, width, height
VOWEL_Y = 462                             # centre line of the vowel read-out
CAPTIONS = [(74, 116, "ONE BURST"), (74, 242, "THE TRAIN"), (74, 432, "")]
LEGEND = (62, 530, ["Every period of a note is one burst", "of sound and then silence. The period", "is the pitch, the burst is the formant."])


# ---- what is on each page -------------------------------------------------------------------------------------------
SUBTITLE = {
    "PULSAR": "the burst, the train and its body",
    "FORMANT": "three formants and the vowel",
    "MOVE": "what the envelope, the LFO and touch move",
    "ENV": "envelopes, the LFO and pitch",
    "FX": "effects",
    "PLAY": "playing",
}
# Notes: (column, lines). A column the page does not have becomes a NOTES frame of its own (first line = its title);
# otherwise the lines go under that column's cells.
NOTES = {
    "FORMANT": [(3, ["Amount pulls the formants", "from their knobs to the", "vowel: A, E, I, O, U."])],
    "MOVE": [(3, ["NOTES", "Formant moves all three", "formants up or down", "together.", "",
                  "Vowel walks through", "A E I O U. It needs Vowel", "Amount (FORMANT page).", "",
                  "Decay and Chirp bend the", "burst itself: bright and", "sharp at the start of a", "note, soft after it.", "",
                  "Pressure = aftertouch."])],
    "PLAY": [(1, ["HOW IT WORKS", "A note is a train of short", "bursts. How often they", "come is the pitch.", "",
                  "A burst is a few cycles of", "a wave at the formant's", "frequency. That frequency", "stays where it is while", "you play: a vowel.", "",
                  "Track 100 % makes a", "formant follow the keys:", "an ordinary wave."]),
             (2, ["THE TRAIN", "Burst On / Off: so many", "bursts sound, so many are", "left out. 1 on 1 off plays", "an octave lower.", "",
                  "Chance tosses a coin for", "every burst. Scatter", "throws them left and", "right. Jitter loosens", "the timing: breath.", "",
                  "Cycles x Pulse Decay is", "the classic pulse train."]),
             (3, ["TRY THIS", "Octave -4 or -5: the", "bursts come so slowly", "that the train is a", "rhythm, and the key", "sets its speed.", "",
                  "Vowel Amount 100 %, then", "play the Vowel knob or", "let the wheel do it.", "",
                  "Envelope = Expodec and", "many Cycles: a struck", "glass."])],
}
PREFIX = ("F1 ", "F2 ", "F3 ", "Amp ", "Mod ", "LFO ", "Chorus ", "Delay ", "Reverb ", "Env ", "Formant ")
NAMES = {"vowelamt": "AMOUNT", "vellevel": "VELOCITY", "presslevel": "PRESSURE", "wheelvib": "WHEEL VIB", "decay": "DECAY",
         "lformant": "FORMANT", "lvowel": "VOWEL", "vformant": "VEL FORMANT", "pformant": "PRESS FORMANT",
         "pvowel": "PRESS VOWEL", "wvowel": "WHEEL VOWEL", "window": "ENVELOPE"}
ICONS = {"lshape": "lshape", "wave": "wave", "window": "window"}
PAGES = [t[0] for t in panel.TABS]


def short(i):
    """A cell's printed name drops the column's own word: 'Amp Attack' under LOUDNESS reads 'ATTACK'."""
    if panel.params[i][0] in NAMES:
        return NAMES[panel.params[i][0]]
    n = panel.params[i][1]
    for pre in PREFIX:
        if n.startswith(pre) and len(n) > len(pre):
            n = n[len(pre):]
            break
    return n.upper()


def columns(page):
    """[(caption, frame rectangle, [(parameter index, cell rectangle)])] for a page's Q-Link columns."""
    x0, w, gap = columns_x(page)
    out = []
    for c, (caption, ids) in enumerate(panel.pages[page]):
        x = x0 + (w + gap) * c
        out.append((caption, (x, COL_TOP, x + w, COL_BOT), [(i, cell_rect(page, c, r)) for r, i in enumerate(ids)]))
    return out


def cells(page):
    """Every knob cell of a page: (parameter index, cell rectangle)."""
    return [q for _, _, col in columns(page) for q in col]


def notes(page):
    """(frame rectangle or None, title or None, x, first baseline y, lines) for each block of notes."""
    x0, w, gap = columns_x(page)
    n = len(panel.pages[page])
    out = []
    for c, lines in NOTES.get(page, []):
        x = x0 + (w + gap) * c
        if c >= n:
            out.append(((x, COL_TOP, x + w, COL_BOT), lines[0], x + 16, COL_TOP + 58, lines[1:]))
        else:
            rows = len(panel.pages[page][c][1])
            out.append((None, None, x + 16, ROW0 + PITCH * rows + 22, lines))
    return out
