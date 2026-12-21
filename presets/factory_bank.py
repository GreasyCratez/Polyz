# Polyz factory bank 2 (1.6.0): Init + 100 sounds written for the reworked synth (oscillator colour, Russian filter).
# It replaces the 173 sounds of 1.5.1 and before.
#
# Each entry lists only what differs from the init patch (see engine/PolyzParams.h for units).
# Volume comes from presets/levels.json (tools/audit_bank.py --level measures it on the real plugin).
#
# House rules for this bank
#   * The MPC shows one flat list, so every name starts with its kind (BASS, LEAD, PAD ...). 24 characters at most.
#   * Written for a 4-voice pool (32-bit MPCs): no poly unison, and a colour machine goes on few oscillators.
#   * Mod wheel and pressure always do something useful (WHEEL / PRESS helpers).
#   * Nothing uses the matrix's pitch destinations: there 100 % is one semitone. Pitch moves use pmod_*, where
#     100 % is 24 semitones and the knob is squared (0.5 = 6 semitones, 0.05 = 6 cents).
#
# Handy unit reminders
#   vcf_cut  0.3=160Hz 0.4=320Hz 0.5=630Hz 0.6=1.3k 0.7=2.5k 0.8=5k 0.9=10k
#   env time 0.3=12ms 0.4=35ms 0.5=100ms 0.6=290ms 0.7=830ms 0.75=1.4s 0.8=2.4s 0.85=4s
#   lfo rate 0.3=0.2Hz 0.4=0.46Hz 0.5=1Hz 0.6=2.2Hz 0.65=3.2Hz 0.7=4.8Hz
#   glide    0.3=30ms 0.4=60ms 0.5=120ms 0.6=250ms;   vcf_env / vcf_m*_amt: 1.0 = 8 octaves

PRESETS = [{"name": "Init", "category": "Init", "params": {}}]

TRI, TSAW, SAW, SQR, WIDE, NARROW = "Triangle", "Tri-Saw", "Saw", "Square", "Wide Pulse", "Narrow Pulse"
LAD, CAS, SVF, SK, RUS = "Ladder", "Cascade", "State Variable", "Sallen-Key", "Russian"


def add(category, name, *parts, **extra):
    p = {}
    for part in parts:
        p.update(part)
    p.update(extra)
    PRESETS.append({"name": name, "category": category, "params": p})


def trio(w1=SAW, o1=0, v1=1.0, w2=None, o2=0, t2=0.0, v2=0.8, w3=None, o3=0, t3=0.0, v3=0.6):
    p = {"t1_wave": w1, "t1_oct": o1, "t_vol1": v1}
    if w2: p.update(t2_wave=w2, t2_oct=o2, t2_tune=t2, t_vol2=v2)
    if w3: p.update(t3_wave=w3, t3_oct=o3, t3_tune=t3, t_vol3=v3)
    return p


def duo(s1, o1=0, s2=0.333, o2=0, t2=0.0, mix=0.5, **kw):      # shape 0 tri, .333 saw, .667 square, 1 narrow pulse
    return dict({"osc_model": "Duo VCO", "d1_shape": s1, "d1_oct": o1, "d2_shape": s2, "d2_oct": o2, "d2_tune": t2, "d_mix": mix}, **kw)


def dco(saw=1.0, pulse=0.0, pw=0.0, sub=0.0, sub2=False, o=0):
    return {"osc_model": "DCO", "c_saw": saw, "c_pulse": pulse, "c_pw": pw, "c_sub": sub, "c_oct": o,
            "c_subtype": "-2 Oct Square" if sub2 else "-1 Oct Square"}


def flt(model, cut, res=0.0, env=0.0, kbd=0.35, vel=0.2, drive=0.0, mode="Low 1"):
    return {"vcf_model": model, "vcf_cut": cut, "vcf_res": res, "vcf_env": env, "vcf_kbd": kbd, "vcf_vel": vel,
            "vcf_drive": drive, "vcf_mode": mode}


def amp(a, d, s, r): return {"e1_a": a, "e1_d": d, "e1_s": s, "e1_r": r}
def env(a, d, s, r=0.4): return {"e2_a": a, "e2_d": d, "e2_s": s, "e2_r": r}
def color(machine, **kw): return dict({"col_machine": machine}, **{"col_" + k: v for k, v in kw.items()})
def ru(over=False, scream=False, starve=0.0, growl=0.0):
    return {"ru_overload": over, "ru_scream": scream, "ru_starve": starve, "ru_growl": growl}
def pwm(amt, rate): return {"smod_src": "LFO 1", "smod_amt": amt, "l1_rate": rate}
def lfocut(amt, rate=None, div=None, wave="Triangle", key=True):
    p = {"vcf_m1_src": "LFO 1", "vcf_m1_amt": amt, "l1_wave": wave, "l1_restart": "Key" if key else "Free"}
    p.update({"l1_rate": rate} if rate is not None else {"l1_sync": True, "l1_div": div})
    return p
def vib(amt=0.07, delay=0.4, rate=0.72): return {"pmod_src": "LFO 2", "pmod_amt": amt, "l2_delay": delay, "l2_rate": rate}
def cho(mode="I", mix=0.4): return {"cho_on": True, "cho_mode": mode, "cho_mix": mix}
def pha(rate=0.3, mix=0.45, depth=0.7, fb=0.4): return {"pha_on": True, "pha_rate": rate, "pha_mix": mix, "pha_depth": depth, "pha_fb": fb}
def echo(div="1/8D", mix=0.2, fb=0.35, tone=-0.3): return {"dly_on": True, "dly_div": div, "dly_mix": mix, "dly_fb": fb, "dly_tone": tone}
def plate(mix=0.2, decay=0.5, damp=0.4): return {"rev_on": True, "rev_mix": mix, "rev_decay": decay, "rev_damp": damp}
def mx(n, src, dst, amt, via=None):
    p = {"mx%d_src" % n: src, "mx%d_dst" % n: dst, "mx%d_amt" % n: amt}
    if via: p["mx%d_via" % n] = via
    return p


MONO = {"voice_mode": "Mono", "osc_reset": True, "analog": 0.2}
def legato(glide=0.3): return {"voice_mode": "Legato", "glide": glide, "glide_mode": "Legato"}
def solo(glide=0.3): return {"voice_mode": "Mono", "glide": glide}

WHEEL = {"vcf_m2_src": "Mod Wheel", "vcf_m2_amt": 0.2}           # wheel opens the filter
WVIB = {"vibrato": 0.55}                                        # wheel adds vibrato
PRESS = mx(8, "Aftertouch", "Cutoff", 0.15)                     # pressure opens the filter
PVIB = mx(8, "Aftertouch", "Vibrato Depth", 0.6)                # pressure adds vibrato

# ============================================================================== BASS (18)
def bass(name, *p, **k): add("Bass", "BASS " + name, WHEEL, PRESS, MONO, *p, **k)

bass("Slow Creep", trio(SAW, 0, 1.0, SQR, -1, 0.05, 0.75), flt(LAD, 0.31, 0.28, 0.4, 0.3, 0.35, 0.15), env(0, 0.57, 0.1), amp(0, 0.65, 0.8, 0.3))
bass("Basement Sub", trio(TRI, -1, 1.0, TRI, 0, 0, 0.25), flt(LAD, 0.42, 0, 0.1, 0.3, 0.2, 0.3), env(0, 0.45, 0), amp(0.05, 0.7, 0.9, 0.36), amp_vel=0.3)
bass("Iron Works", trio(SAW, 0, 1.0, SAW, 0, 0.07, 0.7), flt(RUS, 0.34, 0.7, 0.5, 0.35, 0.5), ru(True), env(0, 0.47, 0.0), amp(0, 0.62, 0.55, 0.28))
bass("Back Alley Acid", legato(0.36), trio(SAW), flt(RUS, 0.27, 0.82, 0.5, 0.3, 0.6, 0.2, "Low 2"), ru(starve=0.35), env(0, 0.5, 0.0), amp(0, 0.6, 0.65, 0.25), echo("1/8D", 0.13, 0.3, -0.4))
bass("Silver Box", legato(0.38), duo(0.667, mix=0.0), flt(CAS, 0.29, 0.78, 0.48, 0.3, 0.6, 0.3), env(0, 0.52, 0.0), amp(0, 0.6, 0.7, 0.25))
bass("Dusty Crate", trio(TRI, 0, 1.0, SQR, 0, 0, 0.35), color("Dozen 87", drive=0.45, rate=-0.35), flt(LAD, 0.62, 0.1, 0.1, 0.3, 0.3), env(0, 0.52, 0.0), amp(0, 0.68, 0.45, 0.3))
bass("Two Speed Reese", duo(0.333, 0, 0.333, 0, 0.16, 0.5), {"osc_reset": False}, flt(LAD, 0.42, 0.12, 0, 0.25, 0.1, 0.3), lfocut(0.07, 0.28), amp(0.05, 0.6, 1.0, 0.36), hpf_cut=0.12)
bass("Hydraulic", trio(SAW, 0, 1.0, SQR, -1, 0, 0.7), flt(CAS, 0.31, 0.45, 0, 0.2, 0.1, 0.35), lfocut(0.3, div="1/8"), amp(0, 0.6, 1.0, 0.3))
bass("Knuckle Pluck", duo(0.45, 0, 0.667, -1, 0, 0.4), flt(SK, 0.33, 0.4, 0.55, 0.35, 0.5), env(0, 0.5, 0.0), amp(0, 0.64, 0.0, 0.35))
bass("Rubber Sole", legato(0.33), dco(0.0, 1.0, 0.25, 0.7), flt(CAS, 0.3, 0.35, 0.4, 0.35, 0.4), env(0, 0.5, 0.05), amp(0, 0.62, 0.7, 0.28))
bass("Glass Elevator", trio(TRI, 0, 1.0, w3=TRI, o3=1, v3=0.0), {"t_fm": 0.06}, mx(1, "Env 2", "Cross Mod", 0.3, "Velocity"), color("Glass 83"), flt(SVF, 0.75, 0, 0, 0.3), env(0, 0.5, 0.0), amp(0, 0.7, 0.35, 0.3))
bass("Organ Grinder", trio(TRI, -1, 1.0, TRI, 0, 0, 0.7, TRI, 1, 0.0, 0.35), flt(SVF, 0.62, 0.1, 0.15, 0.3, 0.2), color("Valve 58", drive=0.15), env(0, 0.42, 0.0), amp(0.02, 0.6, 0.95, 0.26))
bass("Tube Throat", trio(SAW, 0, 1.0, SAW, 0, 0.09, 0.8), flt(LAD, 0.34, 0.3, 0.3, 0.3, 0.3, 0.45), {"feedback": 0.35}, env(0.2, 0.62, 0.25), amp(0.05, 0.6, 1.0, 0.3))
bass("Tractor Pull", duo(0.333, 0, 0.8, -1, 0, 0.5), flt(RUS, 0.32, 0.6, 0, 0.25, 0.3), ru(True, False, 0.35, 0.6), lfocut(0.14, 0.72, wave="Saw Down"), amp(0, 0.6, 0.95, 0.3))
bass("Cartridge", trio(NARROW, 0, 1.0, SQR, -1, 0, 0.6), color("Handheld 89"), flt(SVF, 0.7, 0, 0, 0.3), amp(0, 0.6, 0.75, 0.2), analog=0.0)
bass("Slap Back Alley", duo(0.333, 0, 0.9, 0, 0, 0.5), flt(SK, 0.33, 0.35, 0.6, 0.4, 0.6, 0.2, "Low 2"), env(0, 0.42, 0.08), amp(0, 0.62, 0.35, 0.28))
bass("Long Coat Boom", trio(TRI, -1, 1.0), flt(LAD, 0.5, 0, 0, 0.2, 0.1, 0.45), {"pmod_src": "Env 2", "pmod_amt": 0.75}, env(0, 0.36, 0.0), amp(0, 0.82, 0.0, 0.6), amp_vel=0.3)
bass("Wide Load", trio(SAW, 0, 1.0, SQR, -1, 0, 0.6), {"unison": 3, "uni_detune": 0.34, "uni_spread": 0.3, "osc_reset": False}, flt(LAD, 0.34, 0.2, 0.32, 0.25, 0.3), env(0, 0.6, 0.15), amp(0, 0.6, 0.9, 0.32))

# ============================================================================== LEAD (14)
def lead(name, *p, **k): add("Lead", "LEAD " + name, WVIB, PRESS, *p, **k)

lead("Velvet Hammer", legato(0.36), trio(SAW, 0, 1.0, SAW, 0, 0.1, 0.8, SQR, -1, 0, 0.35), flt(LAD, 0.52, 0.3, 0.28, 0.5), env(0.1, 0.64, 0.4), amp(0.1, 0.6, 0.9, 0.42), echo(mix=0.18))
lead("Whistle Stop", legato(0.4), trio(TRI, 1), vib(0.07, 0.45), flt(SVF, 0.7, 0.1, 0, 0.5, mode="Low 2"), amp(0.35, 0.6, 0.95, 0.45), plate(0.2), echo("1/4", 0.14))
lead("Red Siren", solo(0.4), trio(SAW, 0, 1.0, SQR, 0, 0.08, 0.6), flt(RUS, 0.5, 0.75, 0.3, 0.7, 0.3, 0, "Low 2"), ru(False, True, 0.15, 0.2), env(0.2, 0.64, 0.35), amp(0.05, 0.6, 0.9, 0.36), echo(mix=0.16))
lead("Hard Sync", solo(0.28), {"t_sync": True}, trio(SAW, 0, 0.15, SAW, 0, 7.0, 1.0), flt(SK, 0.55, 0.3, 0.4, 0.5, 0.3), env(0, 0.66, 0.35), amp(0, 0.6, 0.85, 0.36), echo(mix=0.16), hpf_cut=0.3)
lead("Corner Store Chip", solo(0.2), trio(WIDE), pwm(0.4, 0.62), color("Arcade 83"), flt(SVF, 0.85, 0, 0, 0.3), vib(0.06, 0.4), amp(0, 0.6, 0.85, 0.26), echo("1/8", 0.2, 0.3), analog=0.05)
lead("Duct Tape Solo", legato(0.34), trio(SAW, 0, 1.0, SAW, 1, 0.06, 0.4), color("Sixty 88", drive=0.5, o2=False), flt(LAD, 0.58, 0.25, 0.2, 0.5), env(0, 0.64, 0.4), amp(0.1, 0.6, 0.9, 0.4), echo(mix=0.2))
lead("Candle Wax", legato(0.42), duo(0.55, 0, 0.2, 0, 0.07, 0.4), flt(CAS, 0.5, 0.25, 0.22, 0.6), vib(0.06, 0.5), env(0.35, 0.66, 0.45), amp(0.3, 0.6, 0.95, 0.48), plate(0.22))
lead("Seven Strings", solo(0.25), trio(SAW, 0, 1.0, SAW, 0, 0.14, 0.9), {"unison": 4, "uni_detune": 0.5, "uni_spread": 0.85}, flt(SVF, 0.78, 0.05, 0, 0.3, mode="Low 2"), amp(0.05, 0.6, 1.0, 0.42), plate(0.16), echo("1/8D", 0.15), hpf_cut=0.3)
lead("Fifth Floor", solo(0.3), trio(SQR, 0, 0.9, SAW, 0, 7.0, 0.7), flt(LAD, 0.55, 0.25, 0.25, 0.5, 0.3, 0.2), env(0, 0.62, 0.4), amp(0.05, 0.6, 0.9, 0.38), cho("II", 0.35), echo(mix=0.15))
lead("Night Nurse", legato(0.45), duo(0.0, 0, 0.0, 1, 0, 0.25, d_ring=0.2), flt(SVF, 0.68, 0.15, 0, 0.5), vib(0.08, 0.35), amp(0.4, 0.6, 1.0, 0.5), echo("1/4D", 0.2, 0.4), plate(0.2))
lead("Bent Antenna", solo(0.3), duo(0.333, 0, 0.1, 1, 5.0, 0.0, d_xmod=0.22), flt(SK, 0.58, 0.35, 0.22, 0.5), env(0, 0.62, 0.3), amp(0, 0.6, 0.85, 0.36), echo(mix=0.2))
lead("Breadline Growl", solo(0.33), duo(0.667, 0, 0.333, -1, 0, 0.45), flt(RUS, 0.48, 0.5, 0.25, 0.5, 0.4), ru(True, False, 0.2, 0.55), env(0.15, 0.62, 0.4), amp(0.05, 0.6, 0.9, 0.35), echo(mix=0.12))
lead("Reed Section", legato(0.22), trio(NARROW, 0, 1.0, SAW, 0, 0.05, 0.3), flt(SVF, 0.6, 0.35, 0.12, 0.5, 0.3), vib(0.05, 0.45), env(0.3, 0.6, 0.6), amp(0.28, 0.6, 0.9, 0.36), color("Valve 58"), plate(0.15), hpf_cut=0.5)
lead("Tape Flute", legato(0.3), trio(TRI, 0, 1.0, TRI, 1, 0.03, 0.3), {"noise": 0.05, "noise_type": "Pink"}, color("Tape Keys 72", age=0.15), flt(SVF, 0.72, 0, 0, 0.4), vib(0.06, 0.4, 0.7), amp(0.33, 0.6, 0.9, 0.42), plate(0.24))

# ============================================================================== PAD (14)
def pad(name, *p, **k): add("Pad", "PAD " + name, WHEEL, PRESS, *p, **k)

pad("Silk Robe Hour", duo(0.333, 0, 0.6, 0, 0.09, 0.5), flt(LAD, 0.54, 0.08, 0.15, 0.4), lfocut(0.05, 0.35, key=False), env(0.68, 0.78, 0.5, 0.7), amp(0.64, 0.7, 0.95, 0.72), cho("I+II", 0.45), plate(0.25, 0.6))
pad("Bathhouse Steam", trio(SAW, 0, 0.8, SAW, 0, 0.11, 0.8), {"noise": 0.1, "noise_type": "Pink"}, flt(SVF, 0.55, 0.15, 0.1, 0.4, mode="Low 2"), env(0.72, 0.8, 0.4, 0.7), amp(0.7, 0.7, 1.0, 0.76), plate(0.35, 0.7))
pad("Old Sampler Choir", trio(SAW, 0, 0.8, TRI, 1, 0.04, 0.5), {"noise": 0.07, "noise_type": "Pink"}, color("Skylight 79", o2=False), flt(SVF, 0.6, 0.35, 0, 0.3, mode="Band"), vib(0.05, 0.5, 0.68), amp(0.58, 0.7, 1.0, 0.68), plate(0.3))
pad("Cold Harbour", trio(SAW, 0, 0.9, SQR, 1, 0.08, 0.35), flt(RUS, 0.5, 0.7, 0, 0.5), ru(growl=0.2), lfocut(0.12, 0.3, key=False), amp(0.64, 0.7, 1.0, 0.72), cho("I+II", 0.4), plate(0.28, 0.6), hpf_cut=0.3)
pad("Wide PWM", dco(0.0, 1.0, 0.25, 0.3), pwm(0.4, 0.42), flt(CAS, 0.62, 0.05, 0, 0.4), amp(0.6, 0.7, 1.0, 0.68), cho("II", 0.5), plate(0.18), hpf_cut=0.2)
pad("Sunday Organ Loft", trio(TRI, 0, 0.9, TRI, 1, 0.02, 0.6, TRI, 1, 7.0, 0.35), flt(SVF, 0.75, 0, 0, 0.2), amp(0.5, 0.6, 1.0, 0.62), cho("I+II", 0.45), plate(0.24, 0.7))
pad("Wavetable Fog", duo(0.5, 0, 0.8, 1, 0.05, 0.35), pwm(0.45, 0.3), color("Wavescan 82", o2=False), flt(CAS, 0.55, 0.2, 0.1, 0.4), env(0.7, 0.8, 0.4, 0.7), amp(0.62, 0.7, 1.0, 0.72), echo("1/4D", 0.18, 0.4), plate(0.25))
pad("Swamp Phase", trio(SAW, 0, 0.9, SAW, -1, 0.08, 0.6), flt(LAD, 0.56, 0.1, 0, 0.3), amp(0.62, 0.7, 1.0, 0.7), pha(0.22, 0.5, 0.8, 0.55), plate(0.2))
pad("Glass Table", duo(0.0, 0, 0.0, 2, 0.0, 0.2, d_ring=0.3), flt(SVF, 0.78, 0, 0, 0.3), amp(0.55, 0.75, 0.8, 0.76), cho("Wide", 0.4), plate(0.35, 0.7))
pad("Closing Filter", trio(SAW, 0, 0.9, SAW, 0, 0.12, 0.8), flt(CAS, 0.32, 0.4, 0.45, 0.3), env(0.3, 0.87, 0.0, 0.8), amp(0.4, 0.7, 1.0, 0.72), cho("I", 0.4), plate(0.25))
pad("Rising Damp", dco(0.8, 0.6, 0.3, 0.4), flt(LAD, 0.3, 0.35, 0.4, 0.3), env(0.82, 0.8, 0.7, 0.75), amp(0.5, 0.7, 1.0, 0.74), cho("II", 0.4), plate(0.25, 0.6))
pad("Worn Cassette", trio(TSAW, 0, 0.9, TRI, 0, 0.1, 0.8), color("Tape Keys 72", age=0.35, filter=0.2), {"analog": 0.9}, vib(0.05, 0.0, 0.5), flt(SVF, 0.68, 0.05, 0, 0.3), amp(0.5, 0.7, 1.0, 0.66), plate(0.22))
pad("Suspended Fourth", trio(SAW, 0, 0.8, SAW, 0, 5.0, 0.55), flt(LAD, 0.5, 0.15, 0.12, 0.4), env(0.7, 0.8, 0.5, 0.7), amp(0.62, 0.7, 1.0, 0.72), lfocut(0.06, 0.4, key=False), cho("I+II", 0.45), plate(0.2, 0.65))
pad("Deep Freeze", duo(0.2, -1, 0.0, 1, 0.06, 0.35), flt(CAS, 0.58, 0.45, 0, 0.6), lfocut(0.08, 0.25, wave="Smooth Rnd", key=False), amp(0.72, 0.8, 1.0, 0.8), cho("I", 0.35), echo("1/4D", 0.2, 0.45), plate(0.28, 0.75))

# ============================================================================== KEYS (11)
def keys(name, *p, **k): add("Keys", "KEYS " + name, WVIB, PRESS, *p, **k)

keys("Suitcase Tines", trio(TRI, 0, 1.0, TRI, 2, 0, 0.1, TRI, 1, 0, 0.0), {"t_fm": 0.02}, mx(1, "Env 2", "Cross Mod", 0.14, "Velocity"), flt(SVF, 0.7, 0, 0.1, 0.35, 0.3), env(0, 0.55, 0), amp(0, 0.79, 0.0, 0.45), {"amp_mod_src": "LFO 1", "amp_mod_amt": 0.12, "l1_wave": "Sine", "l1_rate": 0.69}, cho("I", 0.3))
keys("Reed Bite", duo(0.45, 0, 0.0, 0, 0, 0.4), flt(LAD, 0.44, 0.1, 0.3, 0.4, 0.6, 0.35), env(0, 0.58, 0.0), amp(0, 0.77, 0.0, 0.42), plate(0.1))
keys("Digital Ballad", trio(TRI, 0, 1.0, TRI, 0, 0.05, 0.6, TRI, 2, 0, 0.0), {"t_fm": 0.015}, mx(1, "Env 2", "Cross Mod", 0.2, "Velocity"), color("Glass 83", o2=False), flt(SVF, 0.85, 0, 0, 0.3), env(0, 0.5, 0), amp(0, 0.8, 0.0, 0.52), cho("I+II", 0.45), plate(0.2))
keys("Chapel Drawbars", trio(TRI, -1, 0.8, TRI, 0, 0, 0.9, TRI, 1, 7.0, 0.35), {"noise": 0.0}, color("Valve 58", drive=0.2, o3=False), flt(SVF, 0.85, 0, 0, 0.2, 0), amp(0.02, 0.5, 1.0, 0.2), cho("I+II", 0.5), plate(0.12), amp_vel=0.05)
keys("Click Organ", duo(0.0, 0, 0.667, 1, 0, 0.25), flt(SVF, 0.62, 0.1, 0.3, 0.3, 0.1), env(0, 0.36, 0.0), amp(0, 0.5, 0.95, 0.18), {"amp_vel": 0.1}, pha(0.45, 0.35, 0.6, 0.2))
keys("Funk Clav", trio(NARROW, 0, 1.0, WIDE, 0, 0, 0.4), flt(CAS, 0.5, 0.3, 0.35, 0.6, 0.6), env(0, 0.5, 0.0), amp(0, 0.66, 0.0, 0.26), hpf_cut=0.4)
keys("Rusty Harpsichord", trio(NARROW, 0, 0.9, NARROW, 1, 0, 0.6), flt(RUS, 0.72, 0.3, 0.2, 0.5, 0.3), ru(True, starve=0.3), env(0, 0.55, 0), amp(0, 0.72, 0.0, 0.36), hpf_cut=0.35, amp_vel=0.25)
keys("Toy Piano Room", trio(SQR, 1, 0.7, TRI, 2, 0, 0.6), color("Toy 85", o2=False), flt(SVF, 0.8, 0, 0, 0.3), amp(0, 0.7, 0.0, 0.45), plate(0.22, 0.4))
keys("Vibes At Dusk", duo(0.0, 0, 0.0, 2, 0, 0.18), flt(SVF, 0.72, 0, 0.1, 0.4, 0.4), env(0, 0.45, 0), amp(0, 0.81, 0.0, 0.6), {"amp_mod_src": "LFO 1", "amp_mod_amt": 0.3, "l1_wave": "Sine", "l1_rate": 0.7}, plate(0.2))
keys("Felt Upright", trio(TSAW, 0, 1.0, TRI, 0, 0.04, 0.6), {"noise": 0.03, "noise_type": "Red"}, flt(LAD, 0.38, 0.05, 0.3, 0.5, 0.6), env(0, 0.62, 0.0), amp(0, 0.78, 0.0, 0.42), color("Compand 84", o2=False), plate(0.16))
keys("Church Bells", duo(0.0, 0, 0.0, 1, 5.35, 0.3, d_ring=0.55), flt(SVF, 0.85, 0, 0, 0.3), amp(0, 0.84, 0.0, 0.72), plate(0.3, 0.65))

# ============================================================================== POLY AND STABS (10)
def poly(name, *p, **k): add("Poly", "POLY " + name, WHEEL, PRESS, *p, **k)

poly("Saturday Chords", trio(SAW, 0, 0.9, SAW, 0, 0.1, 0.8), flt(LAD, 0.44, 0.2, 0.35, 0.4, 0.4), env(0.05, 0.64, 0.25), amp(0.05, 0.68, 0.7, 0.5), cho("I", 0.4))
poly("House Minor", trio(SAW, 0, 0.9, SAW, 0, 3.0, 0.6, SAW, 0, 7.0, 0.6), flt(SVF, 0.5, 0.2, 0.35, 0.4, 0.4, mode="Low 2"), env(0, 0.55, 0), amp(0, 0.62, 0.0, 0.42), echo("1/8D", 0.2), plate(0.12))
poly("Deep House Organ", duo(0.0, 0, 0.6, 1, 0, 0.35), flt(CAS, 0.5, 0.25, 0.35, 0.4, 0.4), env(0, 0.5, 0), amp(0, 0.6, 0.15, 0.36), plate(0.14))
poly("Orchestra Hit", trio(SAW, 0, 0.9, SAW, -1, 0.1, 0.9), {"noise": 0.12}, color("Skylight 79", drive=0.2), flt(SVF, 0.66, 0, 0.2, 0.3, 0.3, mode="Low 2"), env(0, 0.58, 0), amp(0, 0.68, 0.0, 0.5), plate(0.2, 0.4))
poly("Factory Stab", trio(SAW, 0, 0.9, SQR, 0, 7.0, 0.6), flt(RUS, 0.42, 0.5, 0.42, 0.4, 0.5), ru(True), env(0, 0.54, 0), amp(0, 0.6, 0.0, 0.4), plate(0.15))
poly("Rave Siren Chord", duo(0.45, 0, 0.6, -1, 0.1, 0.5), pwm(0.35, 0.7), {"pmod_src": "Env 2", "pmod_amt": -0.3}, flt(SK, 0.68, 0.15, 0, 0.3), env(0, 0.5, 0), amp(0.05, 0.6, 0.85, 0.4), cho("I+II", 0.5))
poly("Dub Chord", duo(0.333, 0, 0.333, 0, 0.1, 0.5), flt(LAD, 0.46, 0.35, 0.28, 0.3, 0.4), env(0, 0.54, 0), amp(0, 0.64, 0.0, 0.48), echo("1/8D", 0.35, 0.55, -0.4), plate(0.2, 0.6), hpf_cut=0.25)
poly("Sample Pack Jazz", trio(TRI, 0, 1.0, SQR, 0, 0.06, 0.3), color("Sixty 88", rate=-0.2, drive=0.2), flt(LAD, 0.55, 0.1, 0.1, 0.4, 0.4), env(0, 0.6, 0), amp(0, 0.74, 0.1, 0.45), hpf_cut=0.15)
poly("Neon Pulse", dco(0.3, 1.0, 0.5, 0.5), flt(CAS, 0.46, 0.3, 0.35, 0.4, 0.3), env(0, 0.58, 0.2), amp(0, 0.65, 0.6, 0.48), cho("II", 0.45))
poly("Octave Strut", dco(0.8, 0.0, 0.0, 0.8, True), flt(SK, 0.46, 0.3, 0.35, 0.4, 0.5), env(0, 0.54, 0.1), amp(0, 0.64, 0.5, 0.42), cho("I", 0.35))

# ============================================================================== PLUCK (9)
def pluck(name, *p, **k): add("Pluck", "PLUCK " + name, WHEEL, PRESS, *p, **k)

pluck("Wet Pavement", duo(0.1, 0, 0.0, 1, 0.05, 0.3), flt(LAD, 0.5, 0.45, 0.3, 0.6, 0.5), env(0, 0.46, 0), amp(0, 0.68, 0.0, 0.58), echo("1/8D", 0.28, 0.45), plate(0.2))
pluck("Kalimba Tin", duo(0.0, 0, 0.0, 2, 4.0, 0.2, d_ring=0.15), flt(SVF, 0.68, 0, 0.2, 0.5, 0.5), env(0, 0.4, 0), amp(0, 0.67, 0.0, 0.5), plate(0.18))
pluck("Nylon Corner", trio(TSAW, 0, 1.0, NARROW, 0, 0, 0.25), flt(SK, 0.42, 0.2, 0.35, 0.6, 0.6), env(0, 0.52, 0), amp(0, 0.74, 0.0, 0.42), plate(0.14))
pluck("Koto Wire", trio(NARROW, 0, 0.9, SAW, 1, 0, 0.3), {"pmod_src": "Env 2", "pmod_amt": 0.14}, flt(CAS, 0.55, 0.25, 0.3, 0.5, 0.5), env(0, 0.44, 0), amp(0, 0.7, 0.0, 0.46), plate(0.2), hpf_cut=0.3)
pluck("Arcade Coin", trio(SQR, 1, 0.8, SQR, 2, 0, 0.4), color("Arcade 83"), flt(SVF, 0.85, 0, 0, 0.3), amp(0, 0.6, 0.0, 0.4), echo("1/8", 0.25, 0.4), analog=0.0)
pluck("Marimba Mile", trio(TRI, 0, 1.0, TRI, 2, 0, 0.25), flt(SVF, 0.6, 0, 0.25, 0.5, 0.5), env(0, 0.38, 0), amp(0, 0.63, 0.0, 0.45), plate(0.15))
pluck("Rubber Glove", duo(0.4, 0, 0.5, 0, 0.04, 0.4), flt(RUS, 0.38, 0.7, 0.42, 0.5, 0.5), ru(scream=False, growl=0.2), env(0, 0.46, 0), amp(0, 0.62, 0.0, 0.42), echo("1/16D", 0.18, 0.35))
pluck("Trance Ticket", trio(SAW, 0, 0.9, SAW, 1, 0.08, 0.6), flt(LAD, 0.48, 0.15, 0.4, 0.4, 0.4), env(0, 0.54, 0), amp(0, 0.64, 0.0, 0.5), echo("1/8D", 0.25, 0.45), plate(0.18), hpf_cut=0.3)
pluck("Harp Ladder", dco(0.5, 0.5, 0.4, 0.0), flt(CAS, 0.5, 0.1, 0.3, 0.6, 0.5), env(0, 0.6, 0), amp(0, 0.78, 0.0, 0.66), cho("I", 0.3), plate(0.28))

# ============================================================================== BRASS (5)
def brass(name, *p, **k): add("Brass", "BRASS " + name, WVIB, PRESS, *p, **k)

brass("Parade Float", trio(SAW, 0, 0.9, SAW, 0, 0.1, 0.8), flt(LAD, 0.38, 0.12, 0.4, 0.4, 0.4), env(0.42, 0.68, 0.5), amp(0.3, 0.6, 0.95, 0.46), cho("I", 0.3), plate(0.12))
brass("Muted Corner", legato(0.2), duo(0.75, 0, 0.333, 0, 0.04, 0.3), flt(SVF, 0.5, 0.35, 0.3, 0.5, 0.4, mode="Band"), vib(0.06, 0.5), env(0.36, 0.62, 0.5), amp(0.26, 0.6, 0.9, 0.36), plate(0.18))
brass("Compressed Horns", trio(SAW, 0, 0.9, SAW, 0, 0.12, 0.8), color("Compand 84"), flt(SVF, 0.42, 0.1, 0.38, 0.4, 0.4, mode="Low 2"), env(0.38, 0.62, 0.45), amp(0.28, 0.62, 0.85, 0.42), plate(0.15))
brass("Cold War Fanfare", trio(SAW, 0, 0.9, SQR, 0, 7.0, 0.45), flt(RUS, 0.4, 0.3, 0.38, 0.4, 0.4), ru(True, growl=0.1), env(0.4, 0.68, 0.5), amp(0.28, 0.6, 0.95, 0.46), plate(0.18))
brass("Slow French", dco(1.0, 0.0, 0.0, 0.2), flt(CAS, 0.36, 0.1, 0.28, 0.5, 0.3), env(0.55, 0.74, 0.6, 0.5), amp(0.46, 0.6, 0.95, 0.55), vib(0.04, 0.55), plate(0.24))

# ============================================================================== STRINGS (5)
def strs(name, *p, **k): add("Strings", "STRING " + name, WHEEL, PRESS, *p, **k)

strs("Machine Room", dco(1.0, 0.6, 0.3, 0.0), pwm(0.25, 0.55), flt(CAS, 0.68, 0.02, 0, 0.4), amp(0.54, 0.6, 1.0, 0.64), cho("I+II", 0.55), plate(0.1), hpf_cut=0.36)
strs("Rack Quartet", trio(NARROW, 0, 0.8, SAW, 0, 0.05, 0.6), color("Rack 86", o2=False), flt(LAD, 0.58, 0.12, 0.12, 0.4, 0.3), vib(0.06, 0.4), env(0.34, 0.62, 0.35), amp(0.34, 0.6, 0.85, 0.46), plate(0.18), hpf_cut=0.3)
strs("Solo Cello", legato(0.34), duo(0.36, 0, 0.5, 0, 0.03, 0.3), flt(SK, 0.5, 0.2, 0.12, 0.4, 0.3), vib(0.08, 0.5, 0.7), env(0.4, 0.66, 0.6), amp(0.42, 0.6, 0.95, 0.46), plate(0.1))
strs("Tape Ensemble", trio(SAW, 0, 0.8, SAW, 0, 0.14, 0.8), color("Tape Keys 72", age=0.1, filter=0.25), {"analog": 0.8}, flt(SVF, 0.72, 0, 0, 0.3), amp(0.44, 0.6, 1.0, 0.5), plate(0.18), hpf_cut=0.36)
strs("Pizz Section", trio(SAW, 0, 0.9, TSAW, 0, 0.12, 0.7), flt(SVF, 0.5, 0.12, 0.33, 0.5, 0.5), env(0, 0.46, 0), amp(0, 0.61, 0.0, 0.45), plate(0.26), hpf_cut=0.25)

# ============================================================================== SEQ: synced to the MPC's tempo, hold a chord (6)
def seq(name, *p, **k): add("Sequence", "SEQ " + name, WHEEL, PRESS, *p, **k)

seq("Eighth Gate", duo(0.333, 0, 0.6, 0, 0.1, 0.5), flt(LAD, 0.56, 0.15, 0, 0.4), {"amp_mod_src": "LFO 1", "amp_mod_amt": 0.95, "l1_wave": "Square", "l1_sync": True, "l1_div": "1/8"}, amp(0.05, 0.6, 1.0, 0.45), echo("1/8D", 0.2), plate(0.15))
seq("Dice Roll", trio(SAW, 0, 1.0, SQR, -1, 0.04, 0.5), flt(LAD, 0.46, 0.55, 0, 0.3, 0.2), lfocut(0.2, div="1/16", wave="S&H", key=False), amp(0, 0.6, 1.0, 0.42), echo("1/8D", 0.22, 0.4))
seq("Saw Tooth Pump", dco(0.8, 0.5, 0.3, 0.3), flt(CAS, 0.56, 0.15, 0, 0.4), {"amp_mod_src": "LFO 1", "amp_mod_amt": 0.85, "l1_wave": "Saw Up", "l1_sync": True, "l1_div": "1/4"}, amp(0.2, 0.6, 1.0, 0.5), cho("II", 0.4), plate(0.15))
seq("Vowel Machine", trio(SAW, 0, 0.9, SQR, 0, 0.06, 0.5), flt(RUS, 0.5, 0.6, 0, 0.3, mode="Band"), ru(growl=0.25), lfocut(0.15, div="1/8T"), amp(0.02, 0.6, 1.0, 0.42), echo("1/4", 0.18))
seq("Wave Stepper", duo(0.2, 0, 0.7, 1, 0, 0.3), {"smod_src": "LFO 2", "smod_amt": 0.5, "l2_wave": "S&H", "l2_sync": True, "l2_div": "1/8"}, color("Wavescan 82", o2=False), flt(CAS, 0.62, 0.25, 0, 0.3), amp(0.02, 0.6, 1.0, 0.45), echo("1/8D", 0.25, 0.4))
seq("Ratchet Bass", MONO, trio(SAW, 0, 1.0, SQR, -1, 0, 0.6), flt(SK, 0.36, 0.45, 0, 0.25, 0.2, 0.2), lfocut(0.22, div="1/16", wave="Saw Down"), amp(0, 0.6, 1.0, 0.3))

# ============================================================================== DRUMS (4)
def drum(name, *p, **k): add("Drums", "DRUM " + name, WHEEL, PRESS, {"osc_reset": True, "analog": 0.1, "vcf_kbd": 0.2}, *p, **k)

drum("Trunk Kick", trio(TRI, -1), {"pmod_src": "Env 2", "pmod_amt": 0.95}, flt(LAD, 0.6, 0, 0, 0.2, 0.1, 0.4), env(0, 0.4, 0), amp(0, 0.66, 0.0, 0.5))
drum("Crate Snare", trio(TRI, 0, 0.7), {"noise": 0.7, "pmod_src": "Env 2", "pmod_amt": 0.6}, color("Dozen 87", drive=0.2, level=0.4), flt(SVF, 0.82, 0.05, 0, 0.1), env(0, 0.36, 0), amp(0, 0.58, 0.0, 0.5))
drum("Tin Hat", duo(0.667, 2, 0.667, 2, 6.3, 0.4, d_ring=0.6), {"noise": 0.9}, flt(SVF, 1.0, 0, 0, 0.0), amp(0, 0.54, 0.0, 0.44), hpf_cut=0.88, vcf_drive=0.8)
drum("Synth Tom", trio(TRI, 0, 1.0), {"noise": 0.08, "noise_type": "Pink", "pmod_src": "Env 2", "pmod_amt": 0.65}, flt(LAD, 0.62, 0.1, 0.1, 0.3, 0.3, 0.2), env(0, 0.56, 0), amp(0, 0.68, 0.0, 0.6), plate(0.1, 0.35))

# ============================================================================== FX (4)
def fx(name, *p, **k): add("FX", "FX " + name, WHEEL, PRESS, *p, **k)

fx("Launch Riser", trio(SAW, 0, 0.8, SAW, 0, 0.2, 0.8), {"noise": 0.25, "pmod_src": "Env 2", "pmod_amt": 0.71}, flt(SK, 0.3, 0.4, 0.5, 0.2), env(0.86, 0.8, 1.0, 0.6), amp(0.6, 0.6, 1.0, 0.6), plate(0.25))
fx("Laser Parking", trio(SQR, 1), {"pmod_src": "Env 2", "pmod_amt": 0.9}, flt(LAD, 0.75, 0.4, 0, 0.2), env(0, 0.56, 0), amp(0, 0.64, 0.0, 0.5), echo("1/8", 0.3, 0.5), plate(0.15))
fx("Dying Battery", trio(SAW, 0, 0.9, SQR, 0, 0.1, 0.6), color("Custom", bits=-0.65, rate=-0.6, msrc="Env 2", mamt=0.9), {"pmod_src": "Env 2", "pmod_amt": 0.6}, flt(SVF, 0.9, 0, 0, 0.2), env(0, 0.8, 0, 0.8), amp(0, 0.82, 0.0, 0.7), echo("1/8D", 0.2))
fx("Night Wind", trio(TRI, 0, 0.0), {"noise": 0.8, "noise_type": "Pink"}, flt(CAS, 0.55, 0.72, 0, 1.0 / 1.5), lfocut(0.12, 0.32, wave="Smooth Rnd", key=False), amp(0.72, 0.7, 1.0, 0.78), plate(0.35, 0.8))
