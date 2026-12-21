#!/usr/bin/env python3
"""Checks Polyz 1.2.0's OSC page slots on the native build (Windows .dll), through the VST2 ABI.

    python tools/test_osc_slots.py build/native/polyz.dll

What it proves: a slot moved by the host drives its parameter and is reported; a parameter moved elsewhere
pulls its slot; a model change reloads every slot; a slot on a choice steps through every choice when turned
slowly (no sticking); a program pick leaves every slot equal to its parameter; nothing is reported in the
first 2 s after start-up, and the host's echo of a report causes no further reports.
"""

import ctypes as C
import sys

effOpen, effSetProgram, effGetParamDisplay, effSetSampleRate, effSetBlockSize, effMainsChanged = 0, 2, 7, 10, 11, 12
audioMasterAutomate, audioMasterVersion = 0, 1
SR, BLOCK = 44100.0, 128

Callback = C.CFUNCTYPE(C.c_ssize_t, C.c_void_p, C.c_int32, C.c_int32, C.c_ssize_t, C.c_void_p, C.c_float)


class AEffect(C.Structure):
    pass


Dispatcher = C.CFUNCTYPE(C.c_ssize_t, C.POINTER(AEffect), C.c_int32, C.c_int32, C.c_ssize_t, C.c_void_p, C.c_float)
Process = C.CFUNCTYPE(None, C.POINTER(AEffect), C.POINTER(C.POINTER(C.c_float)), C.POINTER(C.POINTER(C.c_float)), C.c_int32)
SetParam = C.CFUNCTYPE(None, C.POINTER(AEffect), C.c_int32, C.c_float)
GetParam = C.CFUNCTYPE(C.c_float, C.POINTER(AEffect), C.c_int32)
AEffect._fields_ = [
    ("magic", C.c_int32), ("dispatcher", Dispatcher), ("process", C.c_void_p), ("setParameter", SetParam),
    ("getParameter", GetParam), ("numPrograms", C.c_int32), ("numParams", C.c_int32), ("numInputs", C.c_int32),
    ("numOutputs", C.c_int32), ("flags", C.c_int32), ("resvd1", C.c_void_p), ("resvd2", C.c_void_p),
    ("initialDelay", C.c_int32), ("realQualities", C.c_int32), ("offQualities", C.c_int32), ("ioRatio", C.c_float),
    ("object", C.c_void_p), ("user", C.c_void_p), ("uniqueID", C.c_int32), ("version", C.c_int32),
    ("processReplacing", Process), ("processDoubleReplacing", C.c_void_p), ("future", C.c_char * 56)]

reports = []


@Callback
def host(effect, opcode, index, value, ptr, opt):
    if opcode == audioMasterVersion:
        return 2400
    if opcode == audioMasterAutomate:
        reports.append((index, opt))
    return 0


failures = 0


def check(ok, what):
    global failures
    print(("PASS  " if ok else "FAIL  ") + what)
    failures += 0 if ok else 1


def main():
    dll = C.CDLL(sys.argv[1])
    dll.VSTPluginMain.restype = C.POINTER(AEffect)
    dll.VSTPluginMain.argtypes = [Callback]
    e = dll.VSTPluginMain(host)
    fx = e.contents
    d = lambda op, idx=0, val=0, ptr=None, opt=0.0: fx.dispatcher(e, op, idx, val, ptr, opt)
    d(effOpen)
    d(effSetSampleRate, opt=SR)
    d(effSetBlockSize, val=BLOCK)
    d(effMainsChanged, val=1)
    outL, outR = (C.c_float * BLOCK)(), (C.c_float * BLOCK)()
    outs = (C.POINTER(C.c_float) * 2)(C.cast(outL, C.POINTER(C.c_float)), C.cast(outR, C.POINTER(C.c_float)))

    def run(blocks=1):
        for _ in range(blocks):
            fx.processReplacing(e, None, outs, BLOCK)

    get = lambda i: fx.getParameter(e, i)
    setp = lambda i, v: fx.setParameter(e, i, v)

    def disp(i):
        buf = C.create_string_buffer(64)
        d(effGetParamDisplay, i, 0, C.cast(buf, C.c_void_p))
        return buf.value.decode()

    MODEL, T_VOL1, T1_WAVE, D1_SHAPE, D_SYNC, D_XMOD = 16, 28, 17, 31, 36, 37
    S11, S13, S14 = 158, 160, 161
    check(fx.numParams == 193, "193 parameters (158 engine + 15 slots + 16 colour + 4 Russian filter), got %d" % fx.numParams)

    run(5)
    setp(S14, 0.3)
    run(1)
    check(abs(get(T_VOL1) - 0.3) < 1e-6, "slot Osc 1.4 moved -> Osc1 Level follows (%.3f)" % get(T_VOL1))
    check(not reports, "no reports in the quiet time after start-up")
    run(int(2.1 * SR / BLOCK))
    check((T_VOL1, C.c_float(0.3).value) in [(i, C.c_float(v).value) for i, v in reports],
          "Osc1 Level reported once the quiet time is over")
    for i, v in list(reports):   # the MPC writes every report straight back
        setp(i, v)
    reports.clear()
    run(3)
    check(not reports, "the host's echo of a report causes no further report")

    setp(T_VOL1, 0.7)
    run(1)
    check(abs(get(S14) - 0.7) < 1e-6 and (S14, get(S14)) in reports, "Osc1 Level moved elsewhere -> slot follows and is reported")
    reports.clear()

    setp(MODEL, 0.5)   # Duo VCO
    run(1)
    check(abs(get(S11) - get(D1_SHAPE)) < 1e-6, "model -> Duo: slot 1.1 = Duo1 Shape")
    check(abs(get(S14) - get(D_SYNC)) < 1e-6, "model -> Duo: slot 1.4 = Duo Sync")
    check(disp(S13) == disp(D_XMOD), "slot 1.3 shows Duo X-Mod's value text ('%s' vs '%s')" % (disp(S13), disp(D_XMOD)))
    setp(S11, 0.8)
    run(1)
    check(abs(get(D1_SHAPE) - 0.8) < 1e-6, "Duo: slot 1.1 drives Duo1 Shape")
    check(abs(get(T1_WAVE) - 0.4) < 1e-6, "Duo: Osc1 Wave (a Trio parameter) is untouched")

    setp(MODEL, 0.0)   # Trio
    run(1)
    check(abs(get(S11) - get(T1_WAVE)) < 1e-6, "model -> Trio: slot 1.1 = Osc1 Wave again")
    seen = set()
    v = 0.0
    setp(S11, 0.0)
    run(1)
    while v <= 1.0001:   # turn the Q-Link slowly from 0 to 1
        setp(S11, min(v, 1.0))
        run(1)
        seen.add(disp(T1_WAVE))   # the plugin's own rounding (float32 lround), as the MPC shows it
        v += 0.004
    check(len(seen) == 6, "a slow turn of slot 1.1 steps Osc1 Wave through all 6 waves (%s)" % sorted(seen))
    check(disp(S11) == disp(T1_WAVE) == "Narrow Pulse", "slot 1.1 shows '%s'" % disp(S11))

    bad = []
    for prog in range(fx.numPrograms):
        d(effSetProgram, val=prog)
        run(2)
        model = int(get(MODEL) * 2 + 0.5)
        table = {0: [17, 18, 26, 28, 19, 20, 21, 29, 22, 23, 24, 30, None, 27, 25, 46],
                 1: [31, 33, 37, 36, 32, 34, 35, 38, 39, 46, 47, 48, None, 51, 52, 157],
                 2: [40, 41, 42, 43, 44, 45, 46, 47, 51, 52, 49, 50, None, 48, 63, 12]}[model]
        slots = [158 + k for k in range(15)]
        targets = [t for t in table if t is not None]
        for s, t in zip(slots, targets):
            if abs(get(s) - get(t)) > 1e-6:
                bad.append((prog, s, t))
    check(not bad, "after each of %d program picks every slot equals its parameter %s" % (fx.numPrograms, bad[:5]))

    # oscillator colour (1.4.0): parameters 173-188
    MACHINE, BITS, RATE, FILT = 173, 177, 178, 180
    def program(name):
        for i in range(fx.numPrograms):
            buf = C.create_string_buffer(64)
            d(29, i, 0, C.cast(buf, C.c_void_p))
            if buf.value.decode() == name:
                return i
        raise SystemExit("no program '%s'" % name)

    d(effSetProgram, val=0)
    run(5)
    first = [disp(MACHINE)]
    d(effSetProgram, val=program("PAD Old Sampler Choir"))
    run(8)
    check(first == ["Off"] and disp(MACHINE) == "Skylight 79", "program 1 has no colour, 'PAD Old Sampler Choir' loads Skylight 79 ('%s')" % disp(MACHINE))
    check((disp(BITS), disp(RATE), disp(FILT)) == ("8.0 bit", "24.0 kHz", "9.6 kHz"),
          "its trims show the machine's figures (%s, %s, %s)" % (disp(BITS), disp(RATE), disp(FILT)))
    run(int(2.1 * SR / BLOCK))   # a program pick restarts the 2 s without reports
    reports.clear()
    setp(MACHINE, 16 / 16.0)
    run(1)
    check({i for i, _ in reports} >= {BITS, RATE, FILT}, "a machine change reports Bits, Rate and Filter so their text refreshes")
    check(disp(BITS) == "4.0 bit" and abs(get(BITS) - 0.5) < 1e-6, "Handheld 89: '%s', and the knob itself did not move" % disp(BITS))
    setp(BITS, 0.0)
    check(disp(BITS) == "1.0 bit", "Bits fully left shows '%s'" % disp(BITS))
    # Russian filter section (1.5.1): moving an option selects the Russian model
    FMODEL = 55
    for opt, name in ((189, "Overload"), (190, "Scream"), (191, "Starve"), (192, "Growl")):
        for start in range(4):
            d(effSetProgram, val=0)
            run(int(2.1 * SR / BLOCK))
            setp(FMODEL, start / 4.0)
            run(1)
            reports.clear()
            setp(opt, 1.0)
            run(1)
            ok = disp(FMODEL) == "Russian" and reports == [(FMODEL, 1.0)]
            if not ok or start == 3:
                check(ok, "%s moved -> Filter Model Russian, reported once (from models 0-%d)" % (name, start))
    setp(FMODEL, 0.0)
    run(1)
    check(disp(FMODEL) == "Ladder", "another model can be picked again with the options still up")
    setp(192, 1.0)
    run(1)
    check(disp(FMODEL) == "Ladder", "the same value written again does not switch")
    setp(192, 0.0)
    run(1)
    check(disp(FMODEL) == "Ladder", "an option turned to zero does not switch")
    # a project saved with another model and an option up loads as saved
    setp(191, 0.5)
    run(1)
    setp(FMODEL, 0.0)
    run(1)
    chunk = C.c_void_p()
    size = d(23, 0, 0, C.cast(C.byref(chunk), C.c_void_p))
    state = C.create_string_buffer(C.string_at(chunk, size), size)
    d(effSetProgram, val=0)
    run(int(2.1 * SR / BLOCK))
    d(24, 0, size, C.cast(state, C.c_void_p))
    run(int(2.1 * SR / BLOCK))
    check(disp(FMODEL) == "Ladder" and abs(get(191) - 0.5) < 1e-6, "a saved Ladder with Starve at 50 % loads as saved")
    wrong = []
    for prog in range(fx.numPrograms):
        d(effSetProgram, val=prog)
        before = get(FMODEL)
        run(int(2.1 * SR / BLOCK) if prog % 6 == 0 or before == 1.0 else 2)
        if get(FMODEL) != before:
            wrong.append(prog)
    check(not wrong, "no program pick changes its own Filter Model %s" % wrong)

    d(effMainsChanged, val=0)
    print("\nResult: %s" % ("PASS" if failures == 0 else "%d FAILED" % failures))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
