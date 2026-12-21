#!/usr/bin/env python3
"""Polyz's MPC touch-screen skin, 1.5.0: a real instrument panel (2026-12-19) on the 1.2.0 "Polyz on the MPC screen" layout.

One charcoal powder-coated panel between walnut end cheeks, sections outlined with a printed frame, fluted black
knobs with spun-aluminium caps, amber rocker switches, sliders for the envelope stages, an aluminium nameplate.

    python tools/make_skin.py      needs build/params.json (a native build writes it)

Writes skins/ (TUI.json, Q-Links.json, PNGs; the SDK copies it into the plugin folder) and
docs/skin-preview/*.png (offline renders of every page, with the MPC's own bars drawn grey).

The layout, from the design:
  * a signal-path strip on every page: OSC > MIX > HPF > VCF > AMP > FX, and MOD: ENV LFO MTX,
    the stages of the page you are on lit in its accent (a map; the F-keys change pages);
  * a header with the page name and its sub-tabs (on OSC: the oscillator model chips, which are
    real buttons on Osc Model);
  * four tiles of four controls, one Q-Link bank each (rows: tile 1 top row of Q-Links, tile 2
    the next, ...), knobs with value windows, LED switches, and list boxes for choices;
  * 11 pages on six F-keys: MAIN | OSC, COLOR | FILTER, AMP | ENV, LFO | MTX 1-4, MTX 5-8 | FX 1, FX 2.

OSC is one page whose controls change with Osc Model. Its Q-Links drive the 15 "Osc b.k" slot
parameters (src/Polyz.cpp keeps each equal to the parameter it stands for in the current model),
and the controls drawn for each model are shown with IndexedEnabling on Osc Model.
"""

import json
import math
import os
import random
import shutil
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))  # the plugin folder
SKINS = os.path.join(HERE, "skins")
PREVIEW = os.path.join(HERE, "docs", "skin-preview")
PARAMS_JSON = os.path.join(HERE, "build", "params.json")
FONTS = os.path.join(HERE, "tools", "fonts")
sys.path.insert(0, os.path.join(HERE, "tools"))
import gc_mark  # noqa: E402  (the Greasy.wtf mark)

W, H = 1280, 628
SS = 4  # supersampling for the art

# ---- colours: instrument panel (1.5.0) -------------------------------------------------------------
BG = (0x1d, 0x1e, 0x20)             # the panel's own charcoal (page colour behind the art)
PANEL_TOP, PANEL_BOT = (0x24, 0x25, 0x27), (0x19, 0x1a, 0x1c)
WOOD = (0x7c, 0x47, 0x23)           # walnut end cheeks
CHEEK = 12
FRAME = (0xb9, 0xb6, 0xaa)          # printed section outline
PLATE_TOP, PLATE_BOT = (0xd2, 0xd4, 0xd6), (0x9c, 0xa0, 0xa5)    # aluminium nameplate
PLATE_INK = (0x14, 0x15, 0x17)
TEXT = (0xf0, 0xec, 0xdf)           # cream panel print
MUTED = (0x9a, 0x9a, 0x96)
SOFT = (0xe2, 0xde, 0xd0)
CHIP_TEXT = (0xb4, 0xb3, 0xac)
WELL = (0x06, 0x06, 0x07)
WELL_LINE = (0x10, 0x10, 0x11)
WELL_HI = (0x4c, 0x4d, 0x4f)
VALUE = (0xff, 0xa9, 0x3c)          # every live value: amber display
LED_OFF = (0x3a, 0x1d, 0x12)
POINTER = (0xf6, 0xf3, 0xea)
ARROW = (0x8a, 0x89, 0x84)
SCREW = (0x8d, 0x8f, 0x92)
GOLD = (0xf2, 0xb2, 0x45)
ROCKER_ON, ROCKER_OFF = (0xff, 0x88, 0x2c), (0xb4, 0x50, 0x1e)   # the amber rocker, lit / dark
ACCENT = {"main": (0xe6, 0xe2, 0xd4), "osc": GOLD, "color": (0xf0, 0x86, 0xb8), "filter": (0xf0, 0x5a, 0x4a), "amp": (0xff, 0x8f, 0x3a),
          "env": (0x4f, 0xd6, 0xb4), "mod": (0x7d, 0xa7, 0xff), "fx": (0xb4, 0xdc, 0x50)}

# ---- geometry -------------------------------------------------------------------------------------
STRIP = (16, 12, 1248, 56)
HEAD_Y, HEAD_H = 80, 44
TILE_X, TILE_W = (16, 647), 617
TILE_Y, TILE_H = (136, 380), 232
PAD_X, PAD_TOP = 16, 12
CELL_W, CELL_GAP = 138, 11
CELL_Y, CELL_H = 42, 178            # inside the tile
KNOB = 92
VAL_Y, VAL_H = 132, 30              # value window, inside the cell
LABEL_Y = 104                       # control name, inside the cell
MENU_Y, MENU_H = 26, 52
SW_W, SW_H = 70, 60
KNOB_FRAMES = 101

# ---- pages ----------------------------------------------------------------------------------------
# Each control: (parameter name in params.json, label) or None. Widget from the parameter's kind:
# float -> knob, bool -> switch, choice / int -> list box; KNOBS forces a knob.
KNOBS = {"Transpose"}
BIPOLAR = {"Color Bits", "Color Rate", "Color Filter"}    # trims whose value text is bits / Hz, so it has no sign
# envelope stages are sliders, as on the old polysynths
FADERS = {"Env1 Attack", "Env1 Decay", "Env1 Sustain", "Env1 Release",
          "Env2 Attack", "Env2 Decay", "Env2 Sustain", "Env2 Release"}

PAGES = [
    # key, sub, tab name, accent, lit strip stages, sub-tab chips, banks
    (0, 0, "MAIN", "main", [], [], [
        ("VOICE", [("Voice Mode", "Voice Mode"), ("Voices", "Voices"), ("Unison", "Unison"), ("Uni Detune", "Detune")]),
        ("GLIDE", [("Glide", "Glide"), ("Glide Mode", "Glide Mode"), ("Uni Spread", "Spread"), ("Analog", "Analog")]),
        ("TUNE", [("Transpose", "Transpose"), ("Fine Tune", "Fine"), ("Bend Up", "Bend Up"), ("Bend Down", "Bend Down")]),
        ("OUTPUT", [("Vibrato", "Vibrato"), ("Vib Rate", "Vib Rate"), ("Osc Reset", "Key Reset"), ("Volume", "Volume")]),
    ]),
    (1, 0, "OSC", "osc", ["OSC"], "models", None),
    (1, 1, "COLOR", "color", ["COLOR"], ["OSC", "COLOR"], [
        ("MACHINE", [("Color Machine", "Machine"), ("Color Amount", "Amount"), ("Color Age", "Age"), ("Color Level", "Level")]),
        ("CONVERTER", [("Color Bits", "Bits"), ("Color Rate", "Sample Rate"), ("Color Clock", "Clock"), ("Color Filter", "Output Filter")]),
        ("DISTORTION & MOD", [("Color Dist", "Type"), ("Color Drive", "Distortion"), ("ColorMod Src", "Rate Mod"), ("ColorMod Amt", "Rate Depth")]),
        ("APPLY TO", [("Color Osc1", "Osc 1"), ("Color Osc2", "Osc 2"), ("Color Osc3", "Osc 3 / Ring"), ("Color Noise", "Noise")]),
    ]),
    (2, 0, "FILTER", "filter", ["HPF", "VCF"], ["FILTER", "AMP"], [
        ("MAIN", [("Cutoff", "Cutoff"), ("Resonance", "Resonance"), ("Env2>Cutoff", "Env 2"), ("Key Track", "Key Track")]),
        ("MODEL", [("Filter Model", "Model"), ("Filter Mode", "Mode"), ("Filt Morph", "LP-N-HP"), ("Drive", "Drive")]),
        ("RUSSIAN FILTER", [("RU Overload", "Overload"), ("RU Scream", "Scream"), ("RU Starve", "Starve"), ("RU Growl", "Growl")]),
        ("HPF", [("HPF Cutoff", "HPF Cutoff"), ("HPF Peak", "HPF Peak"), ("Filter FM", "Filter FM"), ("Vel>Cutoff", "Velocity")]),
    ]),
    (2, 1, "AMP", "amp", ["MIX", "AMP"], ["FILTER", "AMP"], [
        ("MIXER", [("Noise", "Noise"), ("Noise Color", "Noise Colour"), ("Feedback", "Feedback"), ("Drive", "Drive")]),
        ("PITCH & SHAPE", [("PitchMod Src", "Pitch Mod"), ("PitchMod Amt", "Pitch Depth"),
                           ("ShapeMod Src", "Shape Mod"), ("ShapeMod Amt", "Shape Depth")]),
        ("AMP", [("Amp Velocity", "Velocity"), ("Pan", "Pan"), ("AmpMod Src", "Amp Mod"), ("AmpMod Amt", "Amp Depth")]),
        ("FILTER MOD", [("FiltMod1 Src", "Mod 1 Source"), ("FiltMod1 Amt", "Mod 1 Depth"),
                        ("FiltMod2 Src", "Mod 2 Source"), ("FiltMod2 Amt", "Mod 2 Depth")]),
    ]),
    (3, 0, "ENV", "env", ["ENV"], ["ENV", "LFO"], [
        ("ENV 1 · AMP", [("Env1 Attack", "Attack"), ("Env1 Decay", "Decay"), ("Env1 Sustain", "Sustain"), ("Env1 Release", "Release")]),
        ("ENV 2 · FILTER", [("Env2 Attack", "Attack"), ("Env2 Decay", "Decay"), ("Env2 Sustain", "Sustain"), ("Env2 Release", "Release")]),
        ("ENV 1 FEEL", [("Env1 Vel", "Velocity"), ("Env1 KeyFol", "Key Follow"), ("Env1 Model", "Model"), None]),
        ("ENV 2 FEEL", [("Env2 Vel", "Velocity"), ("Env2 KeyFol", "Key Follow"), ("Env2 Model", "Model"), None]),
    ]),
    (3, 1, "LFO", "mod", ["LFO"], ["ENV", "LFO"], [
        ("LFO 1", [("LFO1 Wave", "Waveform"), ("LFO1 Rate", "Rate"), ("LFO1 Div", "Sync Rate"), None]),
        ("LFO 2", [("LFO2 Wave", "Waveform"), ("LFO2 Rate", "Rate"), ("LFO2 Div", "Sync Rate"), None]),
        ("LFO 1 TIMING", [("LFO1 Sync", "Tempo Sync"), ("LFO1 Restart", "Restart"), ("LFO1 Phase", "Phase"), ("LFO1 Delay", "Fade In")]),
        ("LFO 2 TIMING", [("LFO2 Sync", "Tempo Sync"), ("LFO2 Restart", "Restart"), ("LFO2 Phase", "Phase"), ("LFO2 Delay", "Fade In")]),
    ]),
    (4, 0, "MTX 1-4", "mod", ["MTX"], ["MTX 1-4", "MTX 5-8"], "mtx1"),
    (4, 1, "MTX 5-8", "mod", ["MTX"], ["MTX 1-4", "MTX 5-8"], "mtx5"),
    (5, 0, "FX 1", "fx", ["FX"], ["FX 1", "FX 2"], [
        ("CHORUS", [("Chorus", "On"), ("Chorus Rate", "Rate"), ("Chorus Depth", "Depth"), ("Chorus Mix", "Mix")]),
        ("PHASER", [("Phaser", "On"), ("Phaser Rate", "Rate"), ("Phaser Depth", "Depth"), ("Phaser Fdbk", "Feedback")]),
        ("OPTIONS", [("Chorus Mode", "Chorus Mode"), ("Phaser Mix", "Phaser Mix"), None, None]),
    ]),
    (5, 1, "FX 2", "fx", ["FX"], ["FX 1", "FX 2"], [
        ("DELAY", [("Delay", "On"), ("Delay Time", "Time"), ("Delay Fdbk", "Feedback"), ("Delay Mix", "Mix")]),
        ("PLATE", [("Plate", "On"), ("Plate Decay", "Decay"), ("Plate Size", "Size"), ("Plate Mix", "Mix")]),
        ("DELAY OPTIONS", [("Delay Sync", "Tempo Sync"), ("Delay Div", "Sync Time"), ("Delay Tone", "Tone"), ("Delay Ping", "Ping-Pong")]),
        ("PLATE OPTIONS", [("Plate Damp", "Damping"), ("Plate PreDly", "Pre-delay"), None, None]),
    ]),
]


def matrix(first):
    return [("SLOT %d" % s, [("M%d Source" % s, "Source"), ("M%d Via" % s, "Via"),
                             ("M%d Dest" % s, "Destination"), ("M%d Amount" % s, "Amount")]) for s in range(first, first + 4)]


# OSC: what each slot is in each model (must match kSlotIds in src/Polyz.cpp). Slot 13 is Osc Model.
OSC_MODELS = [
    ("TRIPLE VCO", [
        ("OSC 1", [("Osc1 Wave", "Waveform"), ("Osc1 Range", "Range"), ("Sync 2>1", "Sync 2>1"), ("Osc1 Level", "Level")]),
        ("OSC 2", [("Osc2 Wave", "Waveform"), ("Osc2 Range", "Range"), ("Osc2 Tune", "Tune"), ("Osc2 Level", "Level")]),
        ("OSC 3", [("Osc3 Wave", "Waveform"), ("Osc3 Range", "Range"), ("Osc3 Tune", "Tune"), ("Osc3 Level", "Level")]),
        ("MODEL", [("Osc Model", "Osc Model"), ("FM 3>1", "FM 3>1"), ("Osc3 KeyTrk", "Osc 3 Track"), ("Noise", "Noise")]),
    ]),
    ("DUAL VCO", [
        ("OSC 1", [("Duo1 Shape", "Shape"), ("Duo1 Range", "Range"), ("Duo X-Mod", "X-Mod 2>1"), ("Duo Sync", "Sync 2>1")]),
        ("OSC 2", [("Duo2 Shape", "Shape"), ("Duo2 Range", "Range"), ("Duo2 Tune", "Tune"), ("Duo Ring", "Ring Mod")]),
        ("MIX", [("Duo Mix", "Osc 1<>2"), ("Noise", "Noise"), ("Noise Color", "Noise Colour"), ("Feedback", "Feedback")]),
        ("MODEL", [("Osc Model", "Osc Model"), ("ShapeMod Src", "Shape Mod"), ("ShapeMod Amt", "Shape Depth"), ("Osc Reset", "Key Reset")]),
    ]),
    ("DCO", [
        ("WAVES", [("DCO Saw", "Saw"), ("DCO Pulse", "Pulse"), ("DCO PW", "Pulse Width"), ("DCO Sub", "Sub")]),
        ("SUB & NOISE", [("DCO SubType", "Sub Type"), ("DCO Range", "Range"), ("Noise", "Noise"), ("Noise Color", "Noise Colour")]),
        ("MODULATION", [("ShapeMod Src", "PWM Source"), ("ShapeMod Amt", "PWM Depth"), ("PitchMod Src", "Pitch Mod"), ("PitchMod Amt", "Pitch Depth")]),
        ("MODEL", [("Osc Model", "Osc Model"), ("Feedback", "Feedback"), ("Drive", "Drive"), ("Analog", "Analog")]),
    ]),
]
MODEL_CHIPS = ["Triple VCO", "Dual VCO", "DCO"]
SLOT_NAMES = ["Osc 1.1", "Osc 1.2", "Osc 1.3", "Osc 1.4", "Osc 2.1", "Osc 2.2", "Osc 2.3", "Osc 2.4",
              "Osc 3.1", "Osc 3.2", "Osc 3.3", "Osc 3.4", None, "Osc 4.2", "Osc 4.3", "Osc 4.4"]

FLOW = ["OSC", "COLOR", "MIX", "HPF", "VCF", "AMP", "FX"]
MOD_FLOW = ["ENV", "LFO", "MTX"]
FKEY_LABELS = ["MAIN", "OSC", "FLT/AMP", "ENV/LFO", "MATRIX", "FX"]

# Program-mode Q-Links (knobs banked to the plugin rather than the screen); 1 is bottom-left. Unchanged from 1.0.
PROGRAM_QLINKS = [
    "Glide", "Vibrato", "LFO1 Rate", "Volume",
    "Env2 Attack", "Env2 Decay", "Env2 Sustain", "Env2 Release",
    "Env1 Attack", "Env1 Decay", "Env1 Sustain", "Env1 Release",
    "Cutoff", "Resonance", "Env2>Cutoff", "Drive",
]


# ==================================================================================================
# JSON helpers (the TUI format; same shapes as the SDK's reference)
# ==================================================================================================

class Pairs(list):
    """An object written from (key, value) pairs, so a key can appear twice."""


def emit(obj, indent=0):
    pad, pad2 = " " * indent, " " * (indent + 1)
    if isinstance(obj, Pairs):
        items = list(obj)
    elif isinstance(obj, dict):
        items = list(obj.items())
    elif isinstance(obj, (list, tuple)):
        if not obj:
            return "[]"
        return "[\n" + ",\n".join(pad2 + emit(v, indent + 1) for v in obj) + "\n" + pad + "]"
    elif isinstance(obj, bool):
        return "true" if obj else "false"
    elif isinstance(obj, (int, float)):
        return repr(obj)
    else:
        return json.dumps(obj, ensure_ascii=False)
    if not items:
        return "{}"
    return "{\n" + ",\n".join(pad2 + json.dumps(k) + ": " + emit(v, indent + 1) for k, v in items) + "\n" + pad + "}"


def rect_str(r):
    return " ".join("%g" % round(v, 1) for v in r)


def hexc(rgb, a=255):
    return "%02x%02x%02x%02x" % ((a,) + tuple(rgb))


def bounds(r, focus="No", invalid="Show", when="Always", conditions=()):
    b = {"version": 2 if conditions else 1, "acceptsHWFocus": focus, "showWhenDataModelInvalid": invalid,
         "whenVisible": when, "boundsType": "Absolute", "bounds": rect_str(r)}
    if conditions:
        b["additionalInvalidatingHandles"] = list(conditions)
    return b


def entry(name, kind, data, r, remap=(), **kw):
    return {"version": 2,
            "componentData": {"version": 1, "name": name, "type": kind, "data": data},
            "handle remapping": {"version": 1, "map": [{"key": k, "value": v} for k, v in remap]},
            "bounds": bounds(r, **kw)}


def component(actions, children, colour="00000000"):
    side = {"version": 1, "colour": colour, "image": ""}
    return {"version": 2, "actions": actions,
            "backgroundData": {"version": 1, "focussed": dict(side), "unfocussed": dict(side)},
            "ignoreMousePresses": False, "disableCoarseDataWheel": False, "componentsData": children}


def action(on, handler, extra=""):
    return {"version": 1, "onAction": on, "handler": handler, "handleName": "Data", "additionalData": extra}


def touch_actions(overlay_name):
    acts = [action("Mouse Down", "Q-Link")]
    if overlay_name:
        acts.append(action("Double Click", "Show Overlay", overlay_name))
        acts.append(action("Enter Pressed", "Show Overlay", overlay_name))
    return acts


def overlay(kind, data_pairs):
    lost = {"version": 1, "onAction": "Focus Lost", "handler": "Focus Lost", "handleName": "Focus Lost", "additionalData": ""}
    data = Pairs([("version", data_pairs[0]), ("version", 1), ("actions", [lost])] + data_pairs[1:])
    comp = component([], [entry("overlay", kind, data, (0, 0, 1280, 800))], "e6120e15")
    comp["ignoreMousePresses"] = True
    return comp


def text_style(size, colour, just="horizontallyCentred verticallyCentred", style="SemiBold"):
    return {"version": 1, "font": {"version": 1, "name": "Titillium Web", "style": style, "height": float(size)},
            "colour": colour, "justification": just, "case": "Original"}


def value_label(size, colour, just="horizontallyCentred verticallyCentred"):
    return {"version": 1, "textStyle": text_style(size, colour, just), "type": "Value", "handleName": "Data"}


def slug(text):
    return "".join(ch if ch.isalnum() else "_" for ch in text.lower()).strip("_") or "x"


# ==================================================================================================
# Drawing
# ==================================================================================================

_fonts = {}


def font(size, weight="SemiBold"):
    key = (size, weight)
    if key not in _fonts:
        _fonts[key] = ImageFont.truetype(os.path.join(FONTS, "TitilliumWeb-%s.ttf" % weight), size)
    return _fonts[key]


def text_w(t, f, track=0.0):
    if not track:
        return f.getlength(t)
    return sum(f.getlength(ch) for ch in t) + track * f.size * max(0, len(t) - 1)


def draw_text(d, xy, t, f, fill, track=0.0, anchor="l"):
    """Text with letter spacing (track = em). anchor l / c / r on x; y is the vertical centre."""
    x, y = xy
    w = text_w(t, f, track)
    if anchor == "c":
        x -= w / 2
    elif anchor == "r":
        x -= w
    if not track:
        d.text((x, y), t, font=f, fill=fill, anchor="lm")
        return w
    for ch in t:
        d.text((x, y), ch, font=f, fill=fill, anchor="lm")
        x += f.getlength(ch) + track * f.size
    return w


def fit_text(t, f, w):
    if f.getlength(t) <= w:
        return t
    while t and f.getlength(t + "…") > w:
        t = t[:-1]
    return t + "…"


def rrect(d, r, radius, fill=None, outline=None, width=1):
    x, y, w, h = r
    d.rounded_rectangle((x, y, x + w - 1, y + h - 1), radius=radius, fill=fill, outline=outline, width=width)


def big_canvas(w, h, colour=(0, 0, 0, 0)):
    return Image.new("RGBA", (w * SS, h * SS), colour)


def shrink(img, w, h):
    return img.resize((w, h), Image.LANCZOS)


def metal(w, h, bands, seed=7, grain=2.2):
    """A brushed-metal plate, w x h at SS scale: vertical gradient per band [(rows, top, bottom)], fine
    horizontal brushing, one light edge on top and a dark one below. Cached by the caller."""
    rnd = random.Random(seed)
    col = Image.new("RGB", (1, h))
    px = col.load()
    y = 0
    for rows, top, bot in bands:
        for i in range(rows):
            if y >= h:
                break
            t = i / max(1, rows - 1)
            n = rnd.uniform(-grain, grain)
            px[0, y] = tuple(max(0, min(255, int(a + (b - a) * t + n))) for a, b in zip(top, bot))
            y += 1
    return col.resize((w * SS, h * SS), Image.BICUBIC)


_plates = {}


def plate(d, r, radius, bands, key):
    """Paste a metal plate with rounded corners into the canvas behind ImageDraw d (rect in screen px)."""
    x, y, w, h = [int(v) for v in r]
    if key not in _plates:
        mask = Image.new("L", (w * SS, h * SS), 0)
        ImageDraw.Draw(mask).rounded_rectangle((0, 0, w * SS - 1, h * SS - 1), radius=radius * SS, fill=255)
        _plates[key] = (metal(w, h, bands), mask)
    tex, mask = _plates[key]
    d.canvas.paste(tex, (x * SS, y * SS), mask)


def led(d, cx, cy, r, colour, on):
    """A panel lamp in a chrome bezel (coordinates already at SS scale)."""
    if on:
        for k, a in ((2.6, 0.14), (1.9, 0.30)):
            g = tuple(int(c * a + b * (1 - a)) for c, b in zip(colour, BG))
            d.ellipse((cx - r * k, cy - r * k, cx + r * k, cy + r * k), fill=g)
    d.ellipse((cx - r * 1.4, cy - r * 1.4, cx + r * 1.4, cy + r * 1.4), fill=(0x70, 0x72, 0x75), outline=(0x06, 0x06, 0x07), width=max(1, SS // 2))
    d.ellipse((cx - r * 1.08, cy - r * 1.08, cx + r * 1.08, cy + r * 1.08), fill=(0x08, 0x08, 0x09))
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=colour if on else LED_OFF)
    hi = tuple(min(255, int(c + (255 - c) * 0.7)) for c in (colour if on else LED_OFF))
    d.ellipse((cx - r * 0.55, cy - r * 0.6, cx - r * 0.05, cy - r * 0.1), fill=hi if on else (0x5a, 0x34, 0x26))


def screw(d, cx, cy):
    """A black-oxide cross-head panel screw."""
    r = 4.6 * SS
    d.ellipse((cx - r, cy - r + SS * 0.8, cx + r, cy + r + SS * 0.8), fill=(0x08, 0x08, 0x09))
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=SCREW, outline=(0x10, 0x10, 0x11), width=SS)
    d.ellipse((cx - r * 0.74, cy - r * 0.74, cx + r * 0.74, cy + r * 0.74), fill=(0x62, 0x64, 0x67))
    d.arc((cx - r * 0.74, cy - r * 0.74, cx + r * 0.74, cy + r * 0.74), 190, 290, fill=(0xb6, 0xb8, 0xbb), width=SS)
    a = random.Random(int(cx * 7 + cy)).uniform(0, math.pi)
    for off in (0.0, math.pi / 2):
        dx, dy = r * 0.62 * math.cos(a + off), r * 0.62 * math.sin(a + off)
        d.line((cx - dx, cy - dy, cx + dx, cy + dy), fill=(0x17, 0x18, 0x1a), width=int(1.4 * SS))


LIGHT = math.radians(-122)          # the lamp: up and a little left (image angles, y down)


def knob_strip(accent, bipolar):
    """101 frames, KNOB x KNOB each: a printed tick scale and a real control knob seen from above: black fluted
    grip on a plain flange, a spun-aluminium cap with its two lathe highlights, a white index line on the grip and an
    engraved one on the cap. The lamp stays put while the knob turns, so only the flutes and the lines rotate."""
    s = KNOB
    n = s * SS
    c = (n - 1) / 2.0
    base = big_canvas(s, s)
    d = ImageDraw.Draw(base)
    for k in range(11):          # scale: 11 ticks over 270 degrees, the ends (and the centre when bipolar) longer
        ang = math.radians(135 + 27 * k)
        major = k in (0, 10) or (bipolar and k == 5)
        r0, r1 = (0.425 if major else 0.448) * n, 0.496 * n
        d.line((c + r0 * math.cos(ang), c + r0 * math.sin(ang), c + r1 * math.cos(ang), c + r1 * math.sin(ang)),
               fill=TEXT if major else (0xc8, 0xc5, 0xba), width=int((2.0 if major else 1.4) * SS))
    R = 0.385 * n
    # the knob's shadow on the panel, thrown down and a little right
    sh = Image.new("L", (n, n), 0)
    ImageDraw.Draw(sh).ellipse((c - R * 1.02 + 2.2 * SS, c - R * 1.02 + 4.6 * SS, c + R * 1.02 + 2.2 * SS, c + R * 1.02 + 4.6 * SS), fill=215)
    sh = sh.filter(ImageFilter.GaussianBlur(3.4 * SS))
    base.alpha_composite(Image.merge("RGBA", (Image.new("L", (n, n), 0),) * 3 + (sh,)))
    base_a = np.asarray(base).astype(np.float32) / 255.0

    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    dx, dy = xx - c, yy - c
    r = np.hypot(dx, dy)
    th = np.arctan2(dy, dx)
    L = np.cos(th - LIGHT)                       # 1 facing the lamp, -1 away
    up = np.clip(L, 0, 1)
    rn = r / R
    rings = np.random.default_rng(5).normal(0, 1, n)[np.clip(r, 0, n - 1).astype(int)]      # lathe marks on the cap
    flange = rn > 0.88
    grip = (rn > 0.60) & ~flange
    gap = (rn > 0.57) & (rn <= 0.60)
    chamfer = (rn > 0.515) & (rn <= 0.57)
    cap = rn <= 0.515
    alpha = np.clip((R - r) / 1.5 + 0.5, 0, 1)
    an = np.abs(np.cos(th - LIGHT))              # spun metal: one bright lobe towards the lamp, one opposite
    v_cap = 0.40 + 0.50 * an ** 5 + 0.03 * rings - 0.05 * (1 - an) * rn
    v_chamfer = 0.56 + 0.36 * L
    v_flange = 0.06 + 0.17 * up ** 2 * np.clip((1.0 - rn) / 0.12 * 1.6, 0.25, 1) + 0.07 * up * (rn > 0.965)
    wall = np.clip((rn - 0.60) / 0.28, 0, 1)   # 0 at the top of the grip, 1 at its foot
    frames = Image.new("RGBA", (s, s * KNOB_FRAMES), (0, 0, 0, 0))
    for i in range(KNOB_FRAMES):
        rot = math.radians(135 + 270 * i / (KNOB_FRAMES - 1))
        fl = np.cos(22 * (th - rot))             # 22 flutes
        v_grip = 0.10 + 0.05 * wall + (0.065 + 0.17 * up) * np.clip(fl, -0.5, 1) * (0.5 + 0.5 * wall) + 0.13 * up ** 3
        v = np.where(cap, v_cap, np.where(chamfer, v_chamfer, np.where(gap, 0.02, np.where(grip, v_grip, v_flange))))
        rgb = np.stack([v * 0.985, v * 0.995, v * 1.02], -1)
        rgb[~(cap | chamfer)] *= np.array([1.0, 1.0, 1.03], np.float32)
        u = dx * math.cos(rot) + dy * math.sin(rot)          # along the index line
        w = np.abs(-dx * math.sin(rot) + dy * math.cos(rot))  # across it
        white = (w < 0.058 * R) & (u > 0.61 * R) & (u < 0.985 * R)
        rgb[white] = np.array(POINTER, np.float32) / 255.0 * (0.86 + 0.14 * up[white, None])
        engr = (w < 0.036 * R) & (u > 0.12 * R) & (u < 0.48 * R)
        rgb[engr] = 0.07
        rgb = np.clip(rgb, 0, 1)
        out = base_a.copy()
        out[..., :3] = out[..., :3] * (1 - alpha[..., None]) + rgb * alpha[..., None]
        out[..., 3] = out[..., 3] * (1 - alpha) + alpha
        im = Image.fromarray((out * 255 + 0.5).astype(np.uint8), "RGBA")
        frames.paste(shrink(im, s, s), (0, i * s))
    return frames


def fader_strip():
    """101 frames, KNOB x KNOB each: a slider in a slot with a printed scale (the envelope stages). The cap is
    black ribbed plastic with a white index line."""
    s = KNOB
    c = s * SS / 2
    top, bot = 11 * SS, 76 * SS
    base = big_canvas(s, s)
    d = ImageDraw.Draw(base)
    for k in range(11):
        y = bot - (bot - top) * k / 10
        major = k % 5 == 0
        ln = (12 if major else 7) * SS
        for sgn in (-1, 1):
            d.line((c + sgn * 14 * SS, y, c + sgn * (14 * SS + ln), y), fill=TEXT if major else (0xc8, 0xc5, 0xba),
                   width=int((2.0 if major else 1.4) * SS))
    d.rounded_rectangle((c - 5.5 * SS, top - 6 * SS, c + 5.5 * SS, bot + 6 * SS), radius=5 * SS, fill=(0x3c, 0x3d, 0x3f))
    d.rounded_rectangle((c - 4.5 * SS, top - 5.5 * SS, c + 4.5 * SS, bot + 4.5 * SS), radius=4 * SS, fill=(0x03, 0x03, 0x04))
    d.line((c + 3.2 * SS, top - 2 * SS, c + 3.2 * SS, bot + 2 * SS), fill=(0x1d, 0x1e, 0x20), width=SS)
    frames = Image.new("RGBA", (s, s * KNOB_FRAMES), (0, 0, 0, 0))
    cw, ch = 18 * SS, 10 * SS
    for i in range(KNOB_FRAMES):
        v = i / (KNOB_FRAMES - 1)
        im = base.copy()
        y = bot - (bot - top) * v
        sh = Image.new("L", im.size, 0)
        ImageDraw.Draw(sh).rounded_rectangle((c - cw + 2 * SS, y - ch + 4 * SS, c + cw + 2 * SS, y + ch + 5 * SS), radius=3 * SS, fill=190)
        sh = sh.filter(ImageFilter.GaussianBlur(2.4 * SS))
        im.alpha_composite(Image.merge("RGBA", (Image.new("L", im.size, 0),) * 3 + (sh,)))
        d = ImageDraw.Draw(im)
        d.rounded_rectangle((c - cw, y - ch, c + cw, y + ch), radius=3 * SS, fill=(0x0c, 0x0c, 0x0d), outline=(0x02, 0x02, 0x03), width=SS)
        for k in range(5):           # ribs: each catches the light on its upper edge
            ry = y - ch + (2.0 + 4.0 * k) * SS
            if k == 2:
                continue
            d.rectangle((c - cw + 2 * SS, ry, c + cw - 2 * SS, ry + 1.0 * SS), fill=(0x4e, 0x50, 0x53) if k < 2 else (0x33, 0x34, 0x36))
            d.rectangle((c - cw + 2 * SS, ry + 1.0 * SS, c + cw - 2 * SS, ry + 2.6 * SS), fill=(0x1b, 0x1c, 0x1d))
        d.rectangle((c - cw + 2 * SS, y - 1.3 * SS, c + cw - 2 * SS, y + 1.3 * SS), fill=POINTER)
        frames.paste(shrink(im, s, s), (0, i * s))
    return frames


def switch_image(accent, on):
    """An amber rocker switch in a black bezel: the "I" half down and the lens lit = on."""
    im = big_canvas(SW_W, SW_H)
    w, h = 62 * SS, 34 * SS
    x0, y0 = (SW_W * SS - w) / 2, 15 * SS
    if on:                       # the lit lens glows onto the panel
        glow = Image.new("L", im.size, 0)
        ImageDraw.Draw(glow).rounded_rectangle((x0 - 2 * SS, y0 - 2 * SS, x0 + w + 2 * SS, y0 + h + 2 * SS), radius=7 * SS, fill=120)
        glow = glow.filter(ImageFilter.GaussianBlur(5 * SS))
        im.alpha_composite(Image.merge("RGBA", tuple(Image.new("L", im.size, c) for c in ROCKER_ON) + (glow,)))
    else:
        sh = Image.new("L", im.size, 0)
        ImageDraw.Draw(sh).rounded_rectangle((x0 + SS, y0 + 3 * SS, x0 + w + SS, y0 + h + 3 * SS), radius=5 * SS, fill=150)
        sh = sh.filter(ImageFilter.GaussianBlur(2 * SS))
        im.alpha_composite(Image.merge("RGBA", (Image.new("L", im.size, 0),) * 3 + (sh,)))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((x0, y0, x0 + w, y0 + h), radius=5 * SS, fill=(0x0a, 0x0a, 0x0b), outline=(0x02, 0x02, 0x03), width=SS)
    d.line((x0 + 5 * SS, y0 + 1.5 * SS, x0 + w - 5 * SS, y0 + 1.5 * SS), fill=(0x46, 0x47, 0x49), width=SS)
    ix0, iy0, ix1, iy1 = x0 + 4 * SS, y0 + 4 * SS, x0 + w - 4 * SS, y0 + h - 4 * SS
    mid = (ix0 + ix1) / 2
    col = ROCKER_ON if on else ROCKER_OFF

    def shade(k):
        return tuple(max(0, min(255, int(c * k))) for c in col)

    # the rocker in ten vertical slices: the pressed half falls away into the bezel, the other stands proud
    n = 20
    for k in range(n):
        t = (k + 0.5) / n                        # 0 left edge .. 1 right edge
        tt = t if on else 1 - t                  # 0 = raised end, 1 = pressed end
        b = 1.16 - 0.62 * tt if tt > 0.5 else 1.16 - 0.16 * tt
        if on:
            b = 0.92 + (b - 0.92) * 0.55 + 0.1   # lit from inside: flatter, brighter
        xa, xb = ix0 + (ix1 - ix0) * k / n, ix0 + (ix1 - ix0) * (k + 1) / n + 1
        d.rectangle((xa, iy0, xb, iy1), fill=shade(b))
    d.line((mid, iy0, mid, iy1), fill=shade(0.55), width=SS)
    hx0, hx1 = (ix0, mid) if on else (mid, ix1)  # the raised half: a highlight along its top edge
    d.line((hx0 + 2 * SS, iy0 + 1.2 * SS, hx1 - 2 * SS, iy0 + 1.2 * SS), fill=shade(1.5) if not on else (0xff, 0xd9, 0xa8), width=int(1.4 * SS))
    d.rounded_rectangle((ix0, iy0, ix1, iy1), radius=2 * SS, outline=(0x05, 0x05, 0x06), width=SS)
    ink = (0x3a, 0x16, 0x06) if on else (0x2a, 0x10, 0x05)
    ox, oy = (ix0 + mid) / 2, (iy0 + iy1) / 2
    d.ellipse((ox - 4 * SS, oy - 4 * SS, ox + 4 * SS, oy + 4 * SS), outline=ink, width=int(1.5 * SS))    # O
    lx = (mid + ix1) / 2
    d.line((lx, oy - 4.5 * SS, lx, oy + 4.5 * SS), fill=ink, width=int(1.8 * SS))                         # I
    return shrink(im, SW_W, SW_H)


def key_face(d, r, on, accent, label, size, track=0.06):
    """A panel push key with a lamp and a legend (rect at SS scale), for chips and sub-tabs."""
    x, y, w, h = r
    d.rounded_rectangle((x, y + 2.5 * SS, x + w - 1, y + h - 1 + 2.5 * SS), radius=5 * SS, fill=(0x05, 0x05, 0x06))
    d.rounded_rectangle((x, y, x + w - 1, y + h - 1), radius=5 * SS, fill=(0x3a, 0x3b, 0x3d) if on else (0x2a, 0x2b, 0x2d),
                        outline=(0x06, 0x06, 0x07), width=int(1.5 * SS))
    d.rounded_rectangle((x + 2 * SS, y + h * 0.55, x + w - 1 - 2 * SS, y + h - 1 - 2 * SS), radius=4 * SS,
                        fill=(0x31, 0x32, 0x34) if on else (0x23, 0x24, 0x26))
    d.line((x + 6 * SS, y + 2.5 * SS, x + w - 6 * SS, y + 2.5 * SS), fill=(0x70, 0x71, 0x73) if on else (0x50, 0x51, 0x53),
           width=SS)
    led(d, x + 16 * SS, y + h / 2, 3.4 * SS, accent, on)
    f = font(int(size * SS), "SemiBold")
    draw_text(d, (x + (w + 18 * SS) / 2, y + h / 2 - SS), label, f, TEXT if on else CHIP_TEXT, track=track, anchor="c")


def chip_image(w, h, label, accent, on, size=15, radius=8):
    im = big_canvas(w, h)
    d = ImageDraw.Draw(im)
    key_face(d, (0, 0, w * SS, (h - 2) * SS), on, accent, label, size)
    return shrink(im, w, h)


# ==================================================================================================
# Skin model
# ==================================================================================================

class Skin:
    def __init__(self, params):
        self.params = params["params"]
        self.index = {p["name"]: p["index"] for p in self.params}
        self.defs = {}
        self.images = {}       # file -> PIL image
        self.strips = {}

    def p(self, name):
        if name not in self.index:
            raise SystemExit("no parameter named '%s' (see build/params.json)" % name)
        return self.params[self.index[name]]

    def kind(self, name):
        par = self.p(name)
        if name in FADERS:
            return "fader"
        if name in KNOBS or par["kind"] == "float":
            return "knob"
        if par["kind"] == "bool":
            return "switch"
        return "menu"

    def bipolar(self, name):
        par = self.p(name)
        if name in BIPOLAR:
            return True
        disp = par.get("display", "")
        return abs(par["default"] - 0.5) < 1e-3 and (disp.startswith("+0") or disp.startswith("-0")
                                                     or disp == "Centre" or disp.startswith("0.00"))

    def image(self, file, make):
        if file not in self.images:
            self.images[file] = make()
        return file

    def define(self, name, build):
        if name not in self.defs:
            self.defs[name] = build()
        return name

    def definitions(self):
        defs = [{"key": k, "value": v} for k, v in self.defs.items()]
        for key, polarity in (("knob overlay", "Unipolar"), ("knob overlay bipolar", "Bipolar")):
            defs.append({"key": key, "value": overlay("KnobOverlay", [
                2, ("overlayType", "Knob With Header"), ("scaleType", "Linear"), ("polarityType", polarity),
                ("showMinusSign", True), ("handleName", "Data")])})
        return defs


class Page:
    def __init__(self, skin, key, sub, tab, accent_key, lit, chips):
        self.skin, self.key, self.sub, self.tab = skin, key, sub, tab
        self.accent_key = accent_key
        self.accent = ACCENT[accent_key]
        self.lit, self.chips = lit, chips
        self.entries = []        # widgets (the background entry goes first, added in finish())
        self.banks = []          # [names x4] for Q-Links (parameter names)
        self.bank_rects = []
        self.art = []            # (frame or None, draw callable) baked into the background
        self.frames = 1          # background frames (OSC: 3, one per model)
        self.mock = []           # (frame or None, callable(img, values)) for the preview

    # ---- static art ----------------------------------------------------------------------------
    def bake(self, fn, frame=None):
        self.art.append((frame, fn))

    def cond(self, frame):
        if frame is None:
            return ()
        return ("IndexedEnabling/%d/3/Parameter %d" % (frame, self.skin.index["Osc Model"]),)

    # ---- one control cell ------------------------------------------------------------------------
    def control(self, cell, bind, shown, label, frame=None):
        """cell: absolute rect; bind: parameter the widget writes; shown: parameter whose kind / value it shows."""
        sk = self.skin
        x, y, w, h = cell
        kind = sk.kind(shown)
        acc, ak = self.accent, self.accent_key
        handle = "Parameter %d" % sk.index[bind]
        conds = self.cond(frame)

        def lab(d, x=x, y=y):
            f = font(13 * SS, "SemiBold")
            t = fit_text(label.upper(), f, (w - 4) * SS)
            draw_text(d, ((x + w / 2) * SS, (y + LABEL_Y) * SS), t, f, SOFT, track=0.06, anchor="c")

        def window(d, r):
            """A display window let into the panel: light lower lip, black glass."""
            wx, wy, ww, wh = r
            rrect(d, (wx * SS, (wy + 1.2) * SS, ww * SS, wh * SS), 4 * SS, fill=WELL_HI)
            rrect(d, (wx * SS, wy * SS, ww * SS, wh * SS), 4 * SS, fill=WELL, outline=WELL_LINE, width=int(1.5 * SS))
            d.line(((wx + 4) * SS, (wy + 2.2) * SS, (wx + ww - 4) * SS, (wy + 2.2) * SS), fill=(0x16, 0x16, 0x18), width=SS)

        def well(d, x=x, y=y):
            window(d, (x + 14, y + VAL_Y, w - 28, VAL_H))

        focus = entry("focus", "Focus", {"version": 1, "backgroundColour": hexc(acc, 0x14), "outlineColour": hexc(acc),
                                         "backgroundInset": 2.0, "outlineThickness": 2.0}, (0, 0, w, h), when="WhenFocussed")
        if kind in ("knob", "fader"):
            bip = sk.bipolar(shown) and kind == "knob"
            if kind == "fader":
                strip = sk.image("fader.png", fader_strip)
            else:
                strip = sk.image("knob_%s.png" % ("bi" if bip else "uni"), lambda: knob_strip(acc, bip))
            kr = ((w - KNOB) / 2, 6, KNOB, KNOB)
            vr = (14, VAL_Y, w - 28, VAL_H)
            overlay_name = "knob overlay bipolar" if bip else "knob overlay"

            def build():
                knob = {"version": 2, "knobType": "FilmStrip", "filmStrip": strip, "numFrames": KNOB_FRAMES,
                        "invert": False, "handleName": "Data"}
                return component(touch_actions(overlay_name), [
                    focus, entry("knob", "Knob", knob, kr), entry("value", "Label", value_label(22.0, hexc(VALUE)), vr)])

            defname = sk.define("%s_%s_%s_%dx%d" % (kind, ak, "bi" if bip else "uni", w, h), build)
            self.bake(lab, frame)
            self.bake(well, frame)

            def mock(img, values, x=x, y=y, strip=strip, shown=shown):
                v = values[shown]
                fr = int(round(v * (KNOB_FRAMES - 1)))
                tile = sk.images[strip].crop((0, fr * KNOB, KNOB, (fr + 1) * KNOB))
                img.alpha_composite(tile, (int(x + kr[0]), int(y + kr[1])))
                d = ImageDraw.Draw(img)
                f = font(22, "SemiBold")
                draw_text(d, (x + w / 2, y + VAL_Y + VAL_H / 2 - 2), fit_text(values["@" + shown], f, w - 34), f, VALUE, anchor="c")
        elif kind == "switch":
            on = sk.image("switch_on.png", lambda: switch_image(acc, True))
            off = sk.image("switch_off.png", lambda: switch_image(acc, False))
            br = ((w - SW_W) / 2, 22, SW_W, SW_H)
            vr = (14, VAL_Y, w - 28, VAL_H)

            def build():
                b = {"version": 2, "onImage": on, "offImage": off, "buttonId": 1, "numButtonsInGroup": 1,
                     "handleName": "Data", "gestureBehaviour": "Instant"}
                return component(touch_actions(None), [
                    focus, entry("button", "Button", b, br), entry("value", "Label", value_label(22.0, hexc(VALUE)), vr)])

            defname = sk.define("switch_%s_%dx%d" % (ak, w, h), build)
            self.bake(lab, frame)
            self.bake(well, frame)

            def mock(img, values, x=x, y=y, shown=shown):
                lit = values[shown] >= 0.5
                img.alpha_composite(sk.images[on if lit else off], (int(x + br[0]), int(y + br[1])))
                d = ImageDraw.Draw(img)
                f = font(22, "SemiBold")
                draw_text(d, (x + w / 2, y + VAL_Y + VAL_H / 2 - 2), "ON" if lit else "OFF", f, VALUE, anchor="c")
        else:  # menu: a list box; drag or turn the Q-Link to step, double-tap for the big editor
            mr = (4, MENU_Y, w - 8, MENU_H)
            blank = sk.image("blank_%dx%d.png" % (int(mr[2]), MENU_H),
                             lambda: Image.new("RGBA", (int(mr[2]), MENU_H * 2), (0, 0, 0, 0)))
            tr = (14, MENU_Y, w - 8 - 34, MENU_H)

            def build():
                knob = {"version": 2, "knobType": "FilmStrip", "filmStrip": blank, "numFrames": 2,
                        "invert": False, "handleName": "Data"}
                return component(touch_actions("knob overlay"), [
                    focus, entry("drag", "Knob", knob, mr),
                    entry("value", "Label", value_label(16.0, hexc(VALUE), "left verticallyCentred"), tr)])

            defname = sk.define("menu_%s_%dx%d" % (ak, w, h), build)

            def box(d, x=x, y=y):
                window(d, (x + mr[0], y + mr[1], mr[2], mr[3]))
                cx, cy = (x + w - 4 - 16) * SS, (y + MENU_Y + MENU_H / 2) * SS
                for sgn in (-1, 1):      # up / down: it is a stepped selector
                    d.polygon((cx - 5 * SS, cy + sgn * 4 * SS, cx + 5 * SS, cy + sgn * 4 * SS, cx, cy + sgn * 10 * SS),
                              fill=(0x9a, 0x99, 0x93))

            self.bake(box, frame)
            self.bake(lab, frame)

            def mock(img, values, x=x, y=y, shown=shown):
                d = ImageDraw.Draw(img)
                f = font(16, "SemiBold")
                draw_text(d, (x + tr[0], y + MENU_Y + MENU_H / 2 - 1), fit_text(values["@" + shown], f, tr[2]), f, VALUE)

        self.entries.append(entry(bind if frame is None else "%s m%d" % (bind, frame), defname,
                                  {"version": 1, "handleName": "Data"}, cell, [("Data", handle)],
                                  focus="Yes", invalid="Hide", conditions=conds))
        self.mock.append((frame, mock))


# ==================================================================================================
# Page builders
# ==================================================================================================

def tile_rect(b):
    return (TILE_X[b % 2], TILE_Y[b // 2], TILE_W, TILE_H)


def cell_rect(b, i):
    tx, ty, _, _ = tile_rect(b)
    return (tx + PAD_X + i * (CELL_W + CELL_GAP), ty + CELL_Y, CELL_W, CELL_H)


def qlink_rect(b, n):
    """The MPC's Q-Link highlight: the bank's n controls, 8 px all round (inside the tile, under its title)."""
    x0, y0, _, h = cell_rect(b, 0)
    x1 = cell_rect(b, max(0, n - 1))
    return (x0 - 8, y0 - 8, x1[0] + x1[2] - x0 + 16, h + 16)


def draw_tile(page, b, title, frame=None):
    """One section of the panel: a printed outline with its name inside the top left corner (and its Q-Link bank
    top right), as on the hardware this honours."""
    def fn(d):
        x, y, w, h = tile_rect(b)
        fx, fy, fw, fh = x + 3, y + 8, w - 6, h - 10
        rrect(d, ((fx + 0.9) * SS, (fy + 1.0) * SS, fw * SS, fh * SS), 10 * SS, outline=(0x09, 0x09, 0x0a), width=int(1.5 * SS))
        rrect(d, (fx * SS, fy * SS, fw * SS, fh * SS), 10 * SS, outline=FRAME, width=int(1.3 * SS))
        draw_text(d, ((x + 22) * SS, (y + 25) * SS), title, font(15 * SS, "Bold"), TEXT, track=0.16)
        draw_text(d, ((x + w - 22) * SS, (y + 25) * SS), "Q-LINKS %d" % (b + 1), font(11 * SS, "SemiBold"),
                  MUTED, track=0.14, anchor="r")
    page.bake(fn, frame)


def draw_chrome(page):
    """The top of the panel (aluminium nameplate with the maker's mark, the signal path printed beside it) and the
    page header, baked into every page."""
    acc = page.accent

    def fn(d):
        x, y, w, h = STRIP
        # nameplate: brushed aluminium, engraved and filled black, two rivets
        px, py, pw, ph = x + 8, y + 3, 264, h - 6
        rrect(d, ((px + 1) * SS, (py + 2.5) * SS, pw * SS, ph * SS), 4 * SS, fill=(0x06, 0x06, 0x07))
        plate(d, (px, py, pw, ph), 3, [(ph, PLATE_TOP, PLATE_BOT)], ("nameplate", pw, ph))
        d.line(((px + 3) * SS, (py + 0.6) * SS, (px + pw - 3) * SS, (py + 0.6) * SS), fill=(0xf4, 0xf5, 0xf6), width=SS)
        d.line(((px + 3) * SS, (py + ph - 0.8) * SS, (px + pw - 3) * SS, (py + ph - 0.8) * SS), fill=(0x5c, 0x5f, 0x63), width=SS)
        for rx in (px + 9, px + pw - 9):
            cx, cy, rr = rx * SS, (py + ph / 2) * SS, 2.6 * SS
            d.ellipse((cx - rr, cy - rr + 0.6 * SS, cx + rr, cy + rr + 0.6 * SS), fill=(0x55, 0x58, 0x5c))
            d.ellipse((cx - rr, cy - rr, cx + rr, cy + rr), fill=(0xe4, 0xe5, 0xe7), outline=(0x70, 0x73, 0x77), width=max(1, SS // 2))
        tw = draw_text(d, ((px + 22) * SS, (py + ph / 2 - 2) * SS), "POLYZ", font(30 * SS, "Bold"), PLATE_INK, track=0.24) / SS
        mx0 = int(px + 22 + tw + 16)
        mw = 104
        gc_mark.stamp(d.canvas, mx0 * SS, int((py + (ph - mw / gc_mark.ASPECT) / 2) * SS), mw * SS, PLATE_INK)
        cx = px + pw + 22
        fchip = font(15 * SS, "Bold")

        def node(cx, k):
            on = k in page.lit
            cw = int(text_w(k, font(15, "Bold"), 0.1)) + 30
            led(d, (cx + 8) * SS, (y + h / 2) * SS, 3.4 * SS, acc, on)
            draw_text(d, ((cx + 21) * SS, (y + h / 2 - 1) * SS), k, fchip, TEXT if on else CHIP_TEXT, track=0.1)
            return cw

        for i, k in enumerate(FLOW):
            cx += node(cx, k)
            if i < len(FLOW) - 1:
                ax, ay = (cx + 4) * SS, (y + h / 2) * SS
                d.line((ax, ay, ax + 16 * SS, ay), fill=ARROW, width=int(1.6 * SS))
                d.polygon((ax + 16 * SS, ay - 4 * SS, ax + 23 * SS, ay, ax + 16 * SS, ay + 4 * SS), fill=ARROW)
                cx += 36
        widths = [int(text_w(k, font(15, "Bold"), 0.1)) + 30 for k in MOD_FLOW]
        mx = x + w - 14 - sum(widths) - 10 * (len(widths) - 1)
        d.line(((mx - 62) * SS, (y + 14) * SS, (mx - 62) * SS, (y + h - 14) * SS), fill=(0x5a, 0x5a, 0x58), width=SS)
        draw_text(d, ((mx - 14) * SS, (y + h / 2 - 1) * SS), "MOD", font(12 * SS, "SemiBold"), MUTED, track=0.16, anchor="r")
        for k, cw in zip(MOD_FLOW, widths):
            node(mx, k)
            mx += cw + 10
        # a printed rule under the top row
        d.line(((x + 3) * SS, (y + h + 8.8) * SS, (x + w - 3) * SS, (y + h + 8.8) * SS), fill=(0x09, 0x09, 0x0a), width=SS)
        d.line(((x + 3) * SS, (y + h + 8) * SS, (x + w - 3) * SS, (y + h + 8) * SS), fill=(0x62, 0x61, 0x5c), width=SS)
        # header: page name, sub-tabs (panel keys with lamps; the F-key steps them), where the F-key goes next
        hy = HEAD_Y + HEAD_H / 2 + 3
        tw = draw_text(d, (20 * SS, hy * SS), page.tab, font(28 * SS, "Bold"), TEXT, track=0.12)
        page.title_end = 20 + max(128, tw / SS + 18)
        if isinstance(page.chips, list) and page.chips:
            cx = page.title_end
            for c in page.chips:
                cw = int(text_w(c, font(15, "SemiBold"), 0.06)) + 54
                key_face(d, (cx * SS, (HEAD_Y + 5) * SS, cw * SS, 38 * SS), c == page.tab, acc, c, 15)
                cx += cw + 8
            nxt = page.chips[(page.chips.index(page.tab) + 1) % len(page.chips)]
            hint = "F%d again: %s" % (page.key + 1, nxt)
        elif page.chips == "models":
            hint = "Model keys swap the page · F2 again: COLOR"
        else:
            hint = ""
        if hint:
            draw_text(d, (1258 * SS, hy * SS), hint, font(14 * SS, "SemiBold"), MUTED, anchor="r")
    page.bake(fn)


def grid_page(skin, key, sub, tab, accent, lit, chips, banks):
    pg = Page(skin, key, sub, tab, accent, lit, chips)
    draw_chrome(pg)
    for b, (title, controls) in enumerate(banks):
        draw_tile(pg, b, title)
        names = []
        for i, c in enumerate(controls):
            if c is None:
                names.append(None)
                continue
            pg.control(cell_rect(b, i), c[0], c[0], c[1])
            names.append(c[0])
        pg.banks.append(names)
        last = max(i for i, n in enumerate(names) if n) + 1
        pg.bank_rects.append(qlink_rect(b, last))
    return pg


def osc_page(skin):
    pg = Page(skin, 1, 0, "OSC", "osc", ["OSC"], "models")
    pg.frames = 3
    draw_chrome(pg)
    model = skin.index["Osc Model"]
    # the model chips: real buttons on Osc Model (one radio group of three)
    chip_w, chip_h = 132, 48
    cx = None
    for m, label in enumerate(MODEL_CHIPS):
        on = skin.image("chip_osc_%s_on.png" % slug(label), lambda l=label: chip_image(chip_w, chip_h, l, ACCENT["osc"], True))
        off = skin.image("chip_osc_%s_off.png" % slug(label), lambda l=label: chip_image(chip_w, chip_h, l, ACCENT["osc"], False))
        pg.model_chip = (on, off)
        x0 = 146 + m * (chip_w + 8)
        b = {"version": 2, "onImage": on, "offImage": off, "buttonId": m, "numButtonsInGroup": 3,
             "handleName": "Data", "gestureBehaviour": "Instant"}
        defname = skin.define("model_chip_%d" % m, lambda b=b: component([], [entry("button", "Button", b, (0, 0, chip_w, chip_h))]))
        pg.entries.append(entry("model chip %d" % m, defname, {"version": 1, "handleName": "Data"},
                                (x0, HEAD_Y - 1, chip_w, chip_h), [("Data", "Parameter %d" % model)], focus="No", invalid="Hide"))

        def mock(img, values, x0=x0, m=m, on=on, off=off):
            cur = int(round(values["Osc Model"] * 2))
            img.alpha_composite(skin.images[on if cur == m else off], (x0, HEAD_Y - 1))
        pg.mock.append((None, mock))

    pg.banks = [[], [], [], []]
    for m, (_, banks) in enumerate(OSC_MODELS):
        for b, (title, controls) in enumerate(banks):
            draw_tile(pg, b, title, frame=m)
            for i, (name, label) in enumerate(controls):
                s = b * 4 + i
                bind = "Osc Model" if s == 12 else SLOT_NAMES[s]
                pg.control(cell_rect(b, i), bind, name, label, frame=m)
                if m == 0:
                    pg.banks[b].append(bind)
    pg.bank_rects = [qlink_rect(b, 4) for b in range(4)]
    return pg


def build_pages(skin):
    pages = []
    for key, sub, tab, accent, lit, chips, banks in PAGES:
        if tab == "OSC":
            pages.append(osc_page(skin))
            continue
        if banks == "mtx1":
            banks = matrix(1)
        elif banks == "mtx5":
            banks = matrix(5)
        pages.append(grid_page(skin, key, sub, tab, accent, lit, chips, banks))
    return pages


# ==================================================================================================
# Output
# ==================================================================================================

_panel = []


def panel_base():
    """The bare instrument at SS scale: charcoal powder coat (fine speckle, lit a little from above) between two
    walnut end cheeks."""
    if _panel:
        return _panel[0].copy()
    rnd = np.random.default_rng(11)
    t = np.linspace(0, 1, H, dtype=np.float32)[:, None, None]
    img = np.asarray(PANEL_TOP, np.float32) * (1 - t) + np.asarray(PANEL_BOT, np.float32) * t
    img = np.repeat(img, W, axis=1)
    img += rnd.normal(0, 2.4, (H, W, 1)).astype(np.float32)                 # powder coat
    img += (rnd.random((H, W, 1)) > 0.9965) * 16.0                          # the odd bright grain
    # walnut: long grain running down the cheek, a few darker figure lines, rounded over towards its edges
    yy = np.arange(H, dtype=np.float32)[:, None]
    for side in (0, 1):
        xx = np.arange(CHEEK, dtype=np.float32)[None, :]
        wander = 2.2 * np.sin(yy / 95.0 + 1.7 * side) + 1.1 * np.sin(yy / 31.0 + 0.6)
        grain = 0.5 + 0.5 * np.sin((xx + wander) * 1.9 + 4.0 * side)
        fine = rnd.normal(0, 1, (1, CHEEK * 3)).astype(np.float32)[:, np.clip((xx * 3 + wander * 3).astype(int) % (CHEEK * 3), 0, CHEEK * 3 - 1)][0]
        streak = np.clip(np.sin(yy / 53.0 + xx * 0.7 + 2.0 * side) - 0.82, 0, 1) * 2.2
        v = 0.80 + 0.22 * grain + 0.07 * fine - 0.35 * streak + rnd.normal(0, 0.02, (H, CHEEK))
        edge = xx if side == 0 else CHEEK - 1 - xx                           # 0 at the outside of the instrument
        v *= 0.62 + 0.38 * np.clip(np.minimum(edge + 1.5, CHEEK - edge + 0.5) / 4.0, 0, 1)
        wood = np.clip(v[..., None] * np.asarray(WOOD, np.float32), 0, 255)
        x0 = 0 if side == 0 else W - CHEEK
        img[:, x0:x0 + CHEEK] = wood
        # the cheek stands proud of the panel: a dark joint, and on the left its shadow falls on the panel
        j = CHEEK if side == 0 else W - CHEEK - 1
        img[:, j] *= 0.25
        for k in range(1, 6):
            img[:, (CHEEK + k) if side == 0 else (W - CHEEK - 1 - k)] *= 1.0 - (0.42 if side == 0 else 0.2) * (1 - k / 6.0)
    im = Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGB").resize((W * SS, H * SS), Image.NEAREST).convert("RGBA")
    _panel.append(im)
    return im.copy()


def render_background(page):
    """One frame per model (OSC) or one frame: the baked art."""
    frames = []
    for f in range(page.frames):
        im = panel_base()
        d = ImageDraw.Draw(im)
        d.canvas = im
        for frame, fn in page.art:
            if frame is None or frame == f:
                fn(d)
        frames.append(shrink(im, W, H).convert("RGB"))
    if len(frames) == 1:
        return frames[0]
    strip = Image.new("RGB", (W, H * len(frames)))
    for i, fr in enumerate(frames):
        strip.paste(fr, (0, i * H))
    return strip


def qlink_rows(skin, banks):
    """Bank g = Q-Link row g from the top (RowTopDown): Q-Links 13..16, 9..12, 5..8, 1..4."""
    out = {}
    for g in range(4):
        for i in range(4):
            name = banks[g][i] if g < len(banks) and i < len(banks[g]) else None
            out[13 - 4 * g + i] = skin.index[name] if name else -1
    return {"Q-Link %d" % q: out[q] for q in range(1, 17)}


def preview_values(skin, model):
    """Default normalised values and display strings by parameter name, with Osc Model set."""
    vals = {}
    for p in skin.params:
        vals[p["name"]] = p["default"]
        vals["@" + p["name"]] = p.get("display", "")
    vals["Osc Model"] = model / 2.0
    vals["@Osc Model"] = ["Trio VCO", "Duo VCO", "DCO"][model]
    return vals


def mpc_bars(img, page):
    """The MPC's own header and F-key bar, grey, for the preview only."""
    full = Image.new("RGB", (W, 800), (0x2b, 0x2b, 0x2b))
    full.paste(img.convert("RGB"), (0, 52))
    d = ImageDraw.Draw(full)
    d.line((0, 51, W, 51), fill=(0x3c, 0x3c, 0x3c))
    d.text((20, 26), "TRACK 1 · Polyz", font=font(14), fill=(0xa8, 0xa8, 0xa8), anchor="lm")
    d.text((1260, 26), "MPC header (drawn by the MPC)", font=font(14), fill=(0xa8, 0xa8, 0xa8), anchor="rm")
    d.line((0, 680, W, 680), fill=(0x3c, 0x3c, 0x3c))
    kw = (W - 32 - 5 * 8) / 6
    subs = {0: " ", 1: "OSC · COLOR", 2: "FILTER · AMP", 3: "ENV · LFO", 4: "MTX 1-4 · MTX 5-8", 5: "FX 1 · FX 2"}
    for k in range(6):
        x = 16 + k * (kw + 8)
        on = k == page.key
        d.rounded_rectangle((x, 694, x + kw, 786), 8, fill=(0x45, 0x45, 0x45) if on else (0x33, 0x33, 0x33),
                            outline=GOLD if on else (0x4a, 0x4a, 0x4a), width=2)
        d.text((x + kw / 2, 712), "F%d" % (k + 1), font=font(12), fill=(0xa8, 0xa8, 0xa8), anchor="mm")
        d.text((x + kw / 2, 738), FKEY_LABELS[k], font=font(18, "Bold"), fill=(0xec, 0xec, 0xec), anchor="mm")
        d.text((x + kw / 2, 764), subs[k], font=font(12), fill=(0xb8, 0xb8, 0xb8), anchor="mm")
    return full


def main():
    if not os.path.isfile(PARAMS_JSON):
        raise SystemExit("build/params.json is missing: build the plugin first (native).")
    with open(PARAMS_JSON, encoding="utf-8") as fh:
        skin = Skin(json.load(fh))
    for n in SLOT_NAMES:
        if n:
            skin.p(n)   # the 1.2.0 slot parameters must be in this build

    pages = build_pages(skin)

    tabs, backgrounds = [], {}
    for pg in pages:
        bg_file = "bg_%s.png" % slug(pg.tab)
        backgrounds[bg_file] = render_background(pg)
        if pg.frames == 1:
            bg = entry("background", "Image", {"version": 2, "imageType": "Regular", "colour": "0", "image": bg_file},
                       (0, 0, W, H))
        else:
            bg = entry("background", "Image", {"version": 2, "imageType": "FilmStrip", "colour": "0", "image": bg_file,
                                               "numFrames": pg.frames, "handleName": "Data"},
                       (0, 0, W, H), [("Data", "Parameter %d" % skin.index["Osc Model"])], invalid="Show")
        tabs.append({"version": 1, "tabName": pg.tab, "fnKeyIndex": pg.key, "fnKeySubIndex": pg.sub,
                     "componentDefinition": component([], [bg] + pg.entries, hexc(BG)),
                     "qlinkBoundsData": [rect_str(r) for r in pg.bank_rects]})

    replacements = []
    for p in skin.params:
        if p["kind"] == "bool":
            replacements.append({"key": "Parameter %d" % p["index"], "value": ["Off", "On"]})
        elif p["kind"] == "choice":
            replacements.append({"key": "Parameter %d" % p["index"], "value": list(p["choices"])})

    tui = {"pageData": {"version": 1,
                        "componentDefinitions": {"version": 2, "importFiles": [], "localComponentDefinitions": skin.definitions()},
                        "replacementStrings": replacements,
                        "info": {"version": 1, "type": "CompleteDescription"},
                        "tabs": tabs}}
    program = {"Q-Link %d" % (k + 1): skin.index[name] for k, name in enumerate(PROGRAM_QLINKS)}
    qlinks = {"version": 4, "info": {"version": 1, "type": "CompleteDescription"},
              "Screen Mode Q-Links": {"version": 4, "map": [
                  {"Tab": pg.key + 1, "SubTab": pg.sub + 1, "Bank Direction": "RowTopDown", "Q-Links": qlink_rows(skin, pg.banks)}
                  for pg in pages]},
              "Program Mode Q-Links": program}

    if os.path.isdir(SKINS):
        shutil.rmtree(SKINS)
    os.makedirs(SKINS)
    with open(os.path.join(SKINS, "TUI.json"), "w", encoding="utf-8", newline="\n") as fh:
        fh.write(emit(tui) + "\n")
    with open(os.path.join(SKINS, "Q-Links.json"), "w", encoding="utf-8", newline="\n") as fh:
        fh.write(emit(qlinks) + "\n")
    for f, im in backgrounds.items():
        im.save(os.path.join(SKINS, f), optimize=True)
    for f, im in skin.images.items():
        im.save(os.path.join(SKINS, f), optimize=True)

    # previews
    os.makedirs(PREVIEW, exist_ok=True)
    for f in os.listdir(PREVIEW):
        if f.endswith(".png"):
            os.remove(os.path.join(PREVIEW, f))
    shots = []
    for pg in pages:
        bg = backgrounds["bg_%s.png" % slug(pg.tab)]
        for m in range(pg.frames):
            model = m if pg.frames > 1 else 0
            img = bg.crop((0, m * H, W, (m + 1) * H)).convert("RGBA")
            vals = preview_values(skin, model)
            for frame, fn in pg.mock:
                if frame is None or frame == m:
                    fn(img, vals)
            name = "%02d_%s%s.png" % (len(shots) + 1, slug(pg.tab), ("_" + slug(OSC_MODELS[m][0])) if pg.frames > 1 else "")
            mpc_bars(img, pg).save(os.path.join(PREVIEW, name), optimize=True)
            shots.append(name)
    controls = sum(len(t["componentDefinition"]["componentsData"]) - 1 for t in tabs)
    print("skin: %d pages, %d controls, %d images -> skins/; %d previews -> docs/skin-preview/"
          % (len(tabs), controls, len(backgrounds) + len(skin.images), len(shots)))


if __name__ == "__main__":
    main()
