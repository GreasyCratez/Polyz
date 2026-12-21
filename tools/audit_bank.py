#!/usr/bin/env python3
"""Renders every factory program on the native build (VST2 ABI, as the MPC loads it), levels and checks the bank.

    python tools/audit_bank.py build/native/polyz.dll                 check; exit 1 on a fault
    python tools/audit_bank.py build/native/polyz.dll --level FILE    also write presets/levels.json (then rebuild)
    python tools/audit_bank.py build/native/polyz.dll --wav DIR       also write one WAV per program and a tour

Each program plays a phrase for its kind at 120 BPM. Loudness: K-weighted, loudest 400 ms, target -17; peaks kept
under -3 dBFS before the output protection. Checks: audible, finite, released voices end, no DC, left / right even,
pitch of the tonal kinds, velocity / wheel / pressure safe, no two programs alike.
"""
import ctypes as C
import json
import os
import sys
import wave

import numpy as np
from scipy.signal import lfilter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from test_osc_slots import AEffect, Callback  # noqa: E402

SR, BLOCK, BPM = 44100, 128, 120.0
TARGET, CEIL = -17.0, 10 ** (-3 / 20)


class TimeInfo(C.Structure):
    _fields_ = [("samplePos", C.c_double), ("sampleRate", C.c_double), ("nanoSeconds", C.c_double), ("ppqPos", C.c_double),
                ("tempo", C.c_double), ("barStartPos", C.c_double), ("cycleStartPos", C.c_double), ("cycleEndPos", C.c_double),
                ("num", C.c_int32), ("den", C.c_int32), ("smpteOffset", C.c_int32), ("smpteFrameRate", C.c_int32),
                ("samplesToNextClock", C.c_int32), ("flags", C.c_int32)]


class MidiEvent(C.Structure):
    _fields_ = [("type", C.c_int32), ("byteSize", C.c_int32), ("deltaFrames", C.c_int32), ("flags", C.c_int32),
                ("noteLength", C.c_int32), ("noteOffset", C.c_int32), ("midi", C.c_ubyte * 4), ("detune", C.c_byte),
                ("off", C.c_ubyte), ("r1", C.c_byte), ("r2", C.c_byte)]


class Events(C.Structure):
    _fields_ = [("num", C.c_int32), ("reserved", C.c_void_p), ("events", C.c_void_p * 64)]


ti = TimeInfo(sampleRate=SR, tempo=BPM, num=4, den=4, flags=(1 << 1) | (1 << 9) | (1 << 10) | (1 << 13))


@Callback
def host(effect, opcode, index, value, ptr, opt):
    if opcode == 1: return 2400
    if opcode == 7: return C.addressof(ti)
    return 0


class Plug:
    def __init__(self, path):
        self.dll = C.CDLL(os.path.abspath(path))
        self.dll.VSTPluginMain.restype = C.POINTER(AEffect)
        self.dll.VSTPluginMain.argtypes = [Callback]
        self.e = self.dll.VSTPluginMain(host)
        self.fx = self.e.contents
        self.d(0); self.d(10, opt=float(SR)); self.d(11, val=BLOCK); self.d(12, val=1)
        self.l, self.r = np.zeros(BLOCK, np.float32), np.zeros(BLOCK, np.float32)
        fp = C.POINTER(C.c_float)
        self.outs = (fp * 2)(self.l.ctypes.data_as(fp), self.r.ctypes.data_as(fp))

    def d(self, op, idx=0, val=0, ptr=None, opt=0.0): return self.fx.dispatcher(self.e, op, idx, val, ptr, opt)

    def name(self, i):
        b = C.create_string_buffer(64)
        self.d(29, i, 0, C.cast(b, C.c_void_p))
        return b.value.decode()

    def render(self, prog, events, seconds, master=None):
        """events: (seconds, status, d1, d2). Returns float array [2, n]."""
        self.d(12, val=0); self.d(2, val=prog)
        if master is not None: self.fx.setParameter(self.e, 0, master)
        self.d(12, val=1)
        for _ in range(100): self.fx.processReplacing(self.e, None, self.outs, BLOCK)   # the volume glides to its value
        events = [(0, 0xB0, 1, 0), (0, 0xD0, 0, 0)] + events      # the engine keeps wheel and pressure across a reset
        ev = sorted((int(t * SR), k, (s, a, b)) for k, (t, s, a, b) in enumerate(events))
        n = int(seconds * SR) // BLOCK
        out, k = np.zeros((2, n * BLOCK), np.float32), 0
        for b in range(n):
            ti.samplePos = b * BLOCK; ti.ppqPos = b * BLOCK / SR * BPM / 60
            batch = []
            while k < len(ev) and ev[k][0] < (b + 1) * BLOCK:
                at, _, m = ev[k]; k += 1
                batch.append(MidiEvent(1, C.sizeof(MidiEvent), at - b * BLOCK, 0, 0, 0, (C.c_ubyte * 4)(*m, 0)))
            if batch:
                evs = Events(len(batch), None)
                for i, m in enumerate(batch): evs.events[i] = C.addressof(m)
                self.d(25, ptr=C.cast(C.byref(evs), C.c_void_p))
            self.fx.processReplacing(self.e, None, self.outs, BLOCK)
            out[0, b * BLOCK:(b + 1) * BLOCK] = self.l; out[1, b * BLOCK:(b + 1) * BLOCK] = self.r
        return out


def notes(seq, vel=100):
    ev = []
    for t, dur, chord in seq:
        for n in chord: ev += [(t, 0x90, n, vel), (t + dur, 0x80, n, 0)]
    return ev


def phrase(kind):
    """(events, when the last key is up)"""
    if kind == "BASS": s = [(0, .45, [36]), (.5, .2, [36]), (.75, .2, [48]), (1, .45, [39]), (1.5, .45, [43]), (2, .9, [34])]
    elif kind == "LEAD": s = [(0, .48, [60]), (.5, .48, [63]), (1, .98, [67]), (2, .48, [70]), (2.5, 1.2, [72])]
    elif kind in ("PAD", "STRING"): s = [(0, 3.6, [48, 55, 60, 64]), (4, 3.2, [45, 52, 60, 64])]
    elif kind == "SEQ": s = [(0, 1.95, [48, 55, 60, 63]), (2, 1.9, [44, 56, 60, 63])]
    elif kind == "BRASS": s = [(0, .4, [48, 55, 60, 64]), (.5, .4, [50, 57, 62, 65]), (1, 1.6, [48, 55, 60, 67])]
    elif kind == "DRUM": s = [(0, .2, [48]), (.5, .2, [48]), (1, .2, [52]), (1.5, .2, [43])]
    elif kind == "FX": s = [(0, 3.5, [60])]
    else: s = [(0, .45, [48, 55, 60, 63]), (.75, .2, [48, 55, 60, 63]), (1.25, .7, [46, 53, 58, 62]), (2.25, .3, [60]), (2.5, .3, [63]), (2.75, .9, [67])]
    return s, max(t + d for t, d, _ in s)


def kweight(x):   # BS.1770 at 48 kHz, close enough at 44.1
    x = lfilter([1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, 0.73248077421585], x)
    return lfilter([1, -2, 1], [1, -1.99004745483398, 0.99007225036621], x)


def loudness(x):
    p = (kweight(x.astype(np.float64)) ** 2).sum(0)
    w = int(.4 * SR); c = np.concatenate([[0], np.cumsum(p)])
    m = ((c[w:] - c[:-w]) / w).max()
    return -0.691 + 10 * np.log10(m + 1e-12)


def spectrum(x):
    """shape of the sound: band levels over six slices of the phrase"""
    m = x.sum(0); seg = len(m) // 6; out = []
    edges = np.geomspace(40, 16000, 25)
    for i in range(6):
        s = np.abs(np.fft.rfft(m[i * seg:(i + 1) * seg] * np.hanning(seg))) ** 2
        f = np.fft.rfftfreq(seg, 1 / SR)
        out.append([10 * np.log10(s[(f >= a) & (f < b)].sum() + 1e-3) for a, b in zip(edges, edges[1:])])
    return np.array(out)


def has_pitch(x, note):
    """True when the spectrum's energy sits on the harmonics of the note or an octave below (median of the peaks)."""
    m = x.sum(0); s = np.abs(np.fft.rfft(m * np.hanning(len(m)), 4 * len(m))); f = np.fft.rfftfreq(4 * len(m), 1 / SR)
    f0 = 440 * 2 ** ((note - 69) / 12)
    best, res = 0.0, 999.0
    for k in (.5, 1, 2, 3, 4):
        a = (f > f0 * k * .96) & (f < f0 * k * 1.04)
        i = np.argmax(s * a); cents = 1200 * np.log2(f[i] / (f0 * k))
        if s[i] > best and abs(cents) < 60: best, res = s[i], cents
    return res, 20 * np.log10(best / s.max())


def wav(path, x):
    with wave.open(path, "wb") as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((np.clip(x, -1, 1).T * 32767).astype("<i2").tobytes())


def main():
    p = Plug(sys.argv[1])
    arg = lambda k: sys.argv[sys.argv.index(k) + 1] if k in sys.argv else None
    levels, faults, shapes, tour = {}, 0, {}, []
    wavdir = arg("--wav")
    if wavdir: os.makedirs(wavdir, exist_ok=True)
    print("%-26s %6s %6s %6s %6s  %5s %6s  notes" % ("program", "LUFS", "peak", "L-R", "master", "cents", "tail s"))
    for i in range(p.fx.numPrograms):
        name = p.name(i); kind = name.split()[0]; bad, info = [], []
        s, up = phrase(kind)
        tail = 14.0 if kind in ("PAD", "FX") else 9.0
        if arg("--level"):
            # measured quiet (well under the output protection's knee), then the master is worked out
            # (three times: the oscillators run free, so a short sound differs from strike to strike)
            q = [p.render(i, notes(s), up + 1.5, master=0.2) for _ in range(3)]
            g0 = 4 * .2 ** 2
            gain = min(10 ** ((TARGET - np.mean([loudness(a) for a in q])) / 20), CEIL / max(np.abs(a).max() for a in q)) * g0
            levels[name] = round(float(np.clip(np.sqrt(gain / 4), .05, 1.0)), 3)
            x = p.render(i, notes(s), up + tail, master=levels[name])
        else:
            x = p.render(i, notes(s), up + tail)
        lufs, peak = loudness(x), np.abs(x).max()
        lr = 10 * np.log10((x[0] ** 2).mean() / (x[1] ** 2).mean())
        if not np.isfinite(x).all(): bad.append("NOT FINITE")
        if i and lufs < -24 and kind != "DRUM": bad.append("QUIET")
        if i and lufs > -15.5: bad.append("LOUD")
        if peak > .86: bad.append("PEAK")
        if abs(lr) > 1.2: bad.append("LEANS")
        if abs(x.mean()) > .01: bad.append("DC")
        loud = np.nonzero(np.abs(x).max(0) > 10 ** (-60 / 20))[0]
        t60 = loud[-1] / SR - up
        if t60 > tail - .3: bad.append("NEVER ENDS")
        cents = float("nan")
        if i and kind not in ("DRUM", "FX"):
            one = p.render(i, notes([(0, 3.0, [60 if kind != "BASS" else 36])]), 2.6)[:, int(.15 * SR):]
            cents, rel = has_pitch(one, 60 if kind != "BASS" else 36)
            if abs(cents) > 25: bad.append("PITCH")
            if rel < -30: info.append("weak fundamental %.0f dB" % rel)
            lo = loudness(p.render(i, notes(s, 40), up + 1)) - lufs
            if lo < -22 or lo > 0: bad.append("VELOCITY %.0f" % lo)
        hard = notes(s, 127) + [(0.1, 0xB0, 1, 127), (0.1, 0xD0, 127, 0)]
        y = p.render(i, hard, up + 1)
        if not np.isfinite(y).all() or loudness(y) > lufs + 9: bad.append("WHEEL/PRESSURE +%.0f" % (loudness(y) - lufs))
        if i: shapes[name] = spectrum(x[:, :int((up + .6) * SR)])
        faults += bool(bad)
        print("%-26s %6.1f %6.2f %+6.2f %6.3f  %5.0f %6.1f  %s" % (name, lufs, peak, lr, p.fx.getParameter(p.e, 0), cents, t60, ", ".join(bad + info)))
        if wavdir and i:
            cut = x[:, :int((up + min(max(t60, .3), 2.5)) * SR)].copy(); f = int(.2 * SR); cut[:, -f:] *= np.linspace(1, 0, f)
            wav(os.path.join(wavdir, "%03d %s.wav" % (i + 1, name)), cut); tour.append(cut)
    names = list(shapes); pairs = []
    for a in range(len(names)):
        for b in range(a + 1, len(names)):
            if names[a].split()[0] != names[b].split()[0]: continue
            A, B = shapes[names[a]], shapes[names[b]]
            keep = np.maximum(A - A.max(), B - B.max()) > -50
            D = (A - A.max()) - (B - B.max()); pairs.append((np.abs(D[keep]).mean(), names[a], names[b]))
    print("\nclosest pairs (mean dB difference over time and frequency):")
    for d, a, b in sorted(pairs)[:10]: print("  %4.1f  %s / %s" % (d, a, b))
    if arg("--level"): json.dump(levels, open(arg("--level"), "w"), indent=0); print("levels written")
    if wavdir: wav(os.path.join(wavdir, "_tour.wav"), np.concatenate(tour, 1))
    print("\n%d programs, %d with faults" % (p.fx.numPrograms, faults))
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
