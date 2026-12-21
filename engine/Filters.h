// Polyz — zero-delay-feedback filter models.
//
// All four voltage-controlled filters are solved without the unit delay in the feedback loop
// (topology-preserving transform). The non-linear elements are linearised around the previous
// state each sample (the "cheap non-linear ZDF" method), which keeps the exact resonance tuning of
// the linear solution while still saturating like the circuits they model:
//
//   Ladder         four transistor-ladder stages, tanh on every stage input and output, global
//                  feedback from stage 4 (classic 24 dB low-pass; bass thins as resonance rises)
//   Cascade        four OTA stages, saturation on the *difference* at each stage and a soft-clipped
//                  resonance loop, with small per-voice stage mismatch (brighter, squelchier)
//   State Variable two OTA integrators, 12 dB, amplitude-dependent damping so it never quite
//                  screams; LP > notch > HP morph plus band-pass
//   Sallen-Key     two one-poles in a positive-feedback loop with a high-pass in the return path,
//                  saturating summing node: aggressive, keeps its bass at high resonance
//   Russian        two op-amp integrators with no capacitors, in the manner of the early-80s Soviet
//                  12 dB filter: the op-amps' own slew limit sets the cutoff, so the integrators
//                  distort more the higher the cutoff and the louder the signal, the resonance pulls
//                  its own pitch down as it grows, and everything stops hard at the supply rails.
//                  Options (setRussian): Overload (input stage clips, asymmetric), Scream (the
//                  damping goes negative at full resonance: unstable, rail-to-rail oscillation),
//                  Starve (lower supply: earlier slew limit and lower rails), Growl (the band-pass
//                  output modulates the cutoff at audio rate).
//
// Modes per model (the "Mode" switch):  Low 1 / Low 2 / Band / High
//   Ladder, Cascade: LP 24 / LP 12 / BP 12 / HP 24 (pole mixing)
//   State Variable:  LP-N-HP morph / LP 12 / BP / HP 12
//   Sallen-Key:      LP 12 / LP 12 hot / BP / HP 12
//   Russian:         LP 12 / LP 12 bright (LP + BP) / BP / HP 12
#pragma once

#include "PolyzMath.h"

namespace polyz
{
enum VcfModel { VCF_LADDER = 0, VCF_CASCADE, VCF_SVF, VCF_SALLENKEY, VCF_RUSSIAN, VCF_COUNT };

struct VcfBlock
{
    float g0, g1;          // prewarped cutoff at block start / end
    float res0, res1;      // 0..1 resonance at block start / end
    int mode;
    float morph;
    float fm;              // audio-rate FM depth (octaves per unit of the fm signal)
    const float* fmSig;    // fm signal (osc 1), may be null
};

struct Vcf
{
    float s[4] {};
    float zi = 0.0f;            // previous input (half-sample estimate)
    float y3Prev = 0.0f;
    float bpPrev = 0.0f, hpPrev = 0.0f;
    OnePole k1, k2, k3, kpre;
    float mismatch[4] { 1.0f, 1.0f, 1.0f, 1.0f };

    // Eco mode (set by low-power hosts): the non-linear gains of the Ladder and Cascade are
    // refreshed every second sample instead of every sample, halving their divisions.
    bool eco = false;
    bool ecoHold = false;
    float ct[5] {}, cg[4] {}, cInv = 1.0f;

    // Russian model, set once per control block by setRussian()
    float ruIn = 1.0f, ruOut = 1.0f, ruSlew = 0.5f, ruRail = 1.6f, ruRmin = 0.03f, ruGrowl = 0.0f;
    bool ruHot = false;

    void setRussian (bool overload, bool scream, float starve, float growl) noexcept
    {
        starve = clampf (starve, 0.0f, 1.0f);
        ruHot  = overload;
        ruIn   = overload ? 3.2f : 1.0f;
        ruSlew = 0.5f + 3.0f * starve;
        ruRail = 1.6f * (1.0f - 0.8f * starve);
        ruRmin = scream ? -0.035f : 0.03f;
        ruGrowl = 1.6f * clampf (growl, 0.0f, 1.0f);
        ruOut  = overload ? 0.36f + 0.44f * starve : 1.0f + 0.1f * starve;   // keeps the options near one loudness
    }

    void reset() noexcept
    {
        for (float& v : s) v = 0.0f;
        zi = y3Prev = bpPrev = hpPrev = 0.0f;
        k1.reset(); k2.reset(); k3.reset(); kpre.reset();
        ecoHold = false;        // a new note must not start on gains held from the last one (a loud burst)
    }

    // Processes buf in place (n samples at the oversampled rate).
    void process (int model, float* buf, int n, const VcfBlock& b) noexcept
    {
        switch (model)
        {
            case VCF_CASCADE:   run<VCF_CASCADE> (buf, n, b); break;
            case VCF_SVF:       run<VCF_SVF> (buf, n, b); break;
            case VCF_SALLENKEY: run<VCF_SALLENKEY> (buf, n, b); break;
            case VCF_RUSSIAN:   run<VCF_RUSSIAN> (buf, n, b); break;
            default:            run<VCF_LADDER> (buf, n, b); break;
        }
        // flush tiny states (denormal guard on hosts without flush-to-zero)
        for (float& v : s) if (std::fabs (v) < 1.0e-15f) v = 0.0f;
    }

    // per-sample ticks are public so a voice can run its own loop (mixer feedback needs that)
    template <int M>
    inline float tick (float x, float g, float r, int mode, float morph) noexcept
    {
        x += 1.0e-18f;
        if constexpr (M == VCF_LADDER)         return ladder (x, g, r, mode);
        else if constexpr (M == VCF_CASCADE)   return cascade (x, g, r, mode);
        else if constexpr (M == VCF_SVF)       return svf (x, g, r, mode, morph);
        else if constexpr (M == VCF_SALLENKEY) return sallenKey (x, g, r, mode);
        else                                   return russian (x, g, r, mode);
    }

    void flush() noexcept
    {
        for (float& v : s) if (std::fabs (v) < 1.0e-15f) v = 0.0f;
        if (! std::isfinite (s[0] + s[1] + s[2] + s[3] + k1.s + k2.s + k3.s + kpre.s + bpPrev + hpPrev)) reset();
    }

    template <int M>
    void run (float* buf, int n, const VcfBlock& b) noexcept
    {
        const float inv = n > 0 ? 1.0f / (float) n : 0.0f;
        const float dg = (b.g1 - b.g0) * inv, dr = (b.res1 - b.res0) * inv;
        float g = b.g0, r = b.res0;
        for (int i = 0; i < n; ++i)
        {
            g += dg; r += dr;
            float gi = g;
            if (b.fmSig != nullptr && b.fm != 0.0f)
                gi = clampf (g * fastExp2 (b.fm * b.fmSig[i]), 1.0e-5f, 12.0f);
            const float x = buf[i] + 1.0e-18f;
            if constexpr (M == VCF_LADDER)         buf[i] = ladder (x, gi, r, b.mode);
            else if constexpr (M == VCF_CASCADE)   buf[i] = cascade (x, gi, r, b.mode);
            else if constexpr (M == VCF_SVF)       buf[i] = svf (x, gi, r, b.mode, b.morph);
            else if constexpr (M == VCF_SALLENKEY) buf[i] = sallenKey (x, gi, r, b.mode);
            else                                   buf[i] = russian (x, gi, r, b.mode);
        }
    }

    // ---------------------------------------------------------------- transistor ladder
    // resonance knob -> loop gain: self-oscillation starts near 0.9 and gets strong towards 1.0
    static inline float ladderFeedback (float res) noexcept
    {
        if (res < 0.9f) return 4.44f * res;
        const float e = res - 0.9f;
        return 4.0f + 4.44f * e + 250.0f * e * e;
    }

    inline float ladder (float x, float f, float res, int mode) noexcept
    {
        const float r = ladderFeedback (res);
        const float ih = 0.5f * (x + zi);
        zi = x;

        if (! (eco && ecoHold))
        {
            ct[0] = tanhXdX (ih - r * s[3]);
            ct[1] = tanhXdX (s[0]);
            ct[2] = tanhXdX (s[1]);
            ct[3] = tanhXdX (s[2]);
            ct[4] = tanhXdX (s[3]);
            cg[0] = 1.0f / (1.0f + f * ct[1]);
            cg[1] = 1.0f / (1.0f + f * ct[2]);
            cg[2] = 1.0f / (1.0f + f * ct[3]);
            cg[3] = 1.0f / (1.0f + f * ct[4]);
        }
        const float t0 = ct[0], t1 = ct[1], t2 = ct[2], t3 = ct[3], t4 = ct[4];
        const float g0 = cg[0], g1 = cg[1], g2 = cg[2], g3 = cg[3];

        const float f3 = f * t3 * g3;
        const float f2 = f * t2 * g2 * f3;
        const float f1 = f * t1 * g1 * f2;
        const float f0 = f * t0 * g0 * f1;
        if (! (eco && ecoHold)) cInv = 1.0f / (1.0f + r * f0);
        ecoHold = eco && ! ecoHold;

        const float y3 = (g3 * s[3] + f3 * g2 * s[2] + f2 * g1 * s[1] + f1 * g0 * s[0] + f0 * x) * cInv;
        const float xx = t0 * (x - r * y3);
        const float y0 = t1 * g0 * (s[0] + f * xx);
        const float y1 = t2 * g1 * (s[1] + f * y0);
        const float y2 = t3 * g2 * (s[2] + f * y1);

        s[0] += 2.0f * f * (xx - y0);
        s[1] += 2.0f * f * (y0 - y1);
        s[2] += 2.0f * f * (y1 - y2);
        s[3] += 2.0f * f * (y2 - t4 * y3);

        // passband make-up: the ladder loses ~1/(1+r) of its bass at high resonance; give some back
        const float comp = 1.0f + 0.42f * r;
        switch (mode)
        {
            case 1:  return y1 * comp;
            case 2:  return 3.2f * (y1 - 2.0f * y2 + y3) * comp;
            case 3:  return (xx - 4.0f * y0 + 6.0f * y1 - 4.0f * y2 + y3) * (1.0f + 0.25f * r);
            default: return y3 * comp;
        }
    }

    // ---------------------------------------------------------------- OTA cascade
    inline float cascade (float x, float f, float res, int mode) noexcept
    {
        const float r = ladderFeedback (res) * 0.97f;
        const float ih = 0.5f * (x + zi);
        zi = x;

        const float fa = f * mismatch[0], fb = f * mismatch[1], fc = f * mismatch[2], fd = f * mismatch[3];
        if (! (eco && ecoHold))
        {
            ct[4] = tanhXdX (1.4f * s[3]);                              // resonance loop clipper
            ct[0] = tanhXdX (1.1f * (ih - r * ct[4] * s[3] - s[0]));
            ct[1] = tanhXdX (1.1f * (s[0] - s[1]));
            ct[2] = tanhXdX (1.1f * (s[1] - s[2]));
            ct[3] = tanhXdX (1.1f * (s[2] - s[3]));
            cg[0] = 1.0f / (1.0f + fa * ct[0]);
            cg[1] = 1.0f / (1.0f + fb * ct[1]);
            cg[2] = 1.0f / (1.0f + fc * ct[2]);
            cg[3] = 1.0f / (1.0f + fd * ct[3]);
        }
        const float tf = ct[4];
        const float a0 = fa * ct[0], a1 = fb * ct[1], a2 = fc * ct[2], a3 = fd * ct[3];
        const float G0 = a0 * cg[0], G1 = a1 * cg[1], G2 = a2 * cg[2], G3 = a3 * cg[3];
        const float S0 = s[0] * cg[0], S1 = s[1] * cg[1], S2 = s[2] * cg[2], S3 = s[3] * cg[3];

        const float gall = G0 * G1 * G2 * G3;
        const float stot = G3 * (G2 * (G1 * S0 + S1) + S2) + S3;
        if (! (eco && ecoHold)) cInv = 1.0f / (1.0f + r * tf * gall);
        ecoHold = eco && ! ecoHold;
        const float y4 = (gall * x + stot) * cInv;
        const float u  = x - r * tf * y4;
        const float y1 = G0 * u + S0;
        const float y2 = G1 * y1 + S1;
        const float y3 = G2 * y2 + S2;

        s[0] = 2.0f * y1 - s[0];
        s[1] = 2.0f * y2 - s[1];
        s[2] = 2.0f * y3 - s[2];
        s[3] = 2.0f * y4 - s[3];

        const float comp = 1.0f + 0.22f * r;
        switch (mode)
        {
            case 1:  return y2 * comp;
            case 2:  return 3.2f * (y2 - 2.0f * y3 + y4) * comp;
            case 3:  return (u - 4.0f * y1 + 6.0f * y2 - 4.0f * y3 + y4) * (1.0f + 0.2f * r);
            default: return y4 * comp;
        }
    }

    // ---------------------------------------------------------------- OTA state-variable
    inline float svf (float x, float g, float res, int mode, float morph) noexcept
    {
        const float q = 1.0f - res;
        float R = 0.022f + 0.978f * q * std::sqrt (q);
        R = std::min (R + 0.05f * bpPrev * bpPrev, 1.5f);
        const float t1 = tanhXdX (0.6f * hpPrev);
        const float t2 = tanhXdX (0.6f * bpPrev);
        const float gt1 = g * t1, gt2 = g * t2;

        const float hp = (x - (2.0f * R + gt2) * s[0] - s[1]) / (1.0f + 2.0f * R * gt1 + gt1 * gt2);
        const float bp = gt1 * hp + s[0];
        s[0] = bp + gt1 * hp;
        const float lp = gt2 * bp + s[1];
        s[1] = lp + gt2 * bp;
        hpPrev = hp;
        bpPrev = bp;

        switch (mode)
        {
            case 1: return lp;
            case 2: return bp * std::sqrt (2.0f * R) * 1.4f;
            case 3: return hp;
            default:
            {
                const float m = clampf (morph, 0.0f, 1.0f);
                return (lp * (1.0f - m) + hp * m) / std::max (m, 1.0f - m);
            }
        }
    }

    // ---------------------------------------------------------------- Sallen-Key
    inline float sallenKey (float x, float g, float res, int mode) noexcept
    {
        const float G = g / (1.0f + g);
        const float ig = 1.0f / (1.0f + g);
        const bool hot = (mode == 1);
        float k = res < 0.9f ? res * (2.0f / 0.9f) : 2.0f + (res - 0.9f) * 4.0f;
        if (hot) k *= 1.05f;
        const float den = 1.0f / (1.0f - k * G * (1.0f - G));

        if (mode == 3)
        {
            // y = HP2( HP1(x) + k * LP3(y) )
            const float h1 = k1.hp (x, G);
            const float S2 = k2.s * ig, S3 = k3.s * ig;
            const float y  = ((1.0f - G) * (h1 + k * S3) - S2) * den;
            const float u  = h1 + k * (G * y + S3);
            const float un = fastTanh (u * 1.1f) * (1.0f / 1.1f);
            const float yy = k2.hp (un, G);
            k3.lp (yy, G);
            return yy * 1.15f;
        }

        float in = x;
        if (mode == 2) in = kpre.hp (x, G) * 1.6f;   // band: one-pole HP in front of the LP loop

        // y = LP2( LP1(x) + k * HP3(y) )
        const float l1 = k1.lp (in, G);
        const float S2 = k2.s * ig, S3 = k3.s * ig;
        const float y  = (G * l1 + S2 - G * k * S3) * den;
        const float u  = l1 + k * ((1.0f - G) * y - S3);
        const float un = hot ? diodeClip (u * 1.5f) * 0.8f : fastTanh (u * 1.1f) * (1.0f / 1.1f);
        const float yy = k2.lp (un, G);
        k3.hp (yy, G);
        return yy;
    }

    // ---------------------------------------------------------------- Russian (slew-limited op-amp integrators)
    inline float russian (float x, float g, float res, int mode) noexcept
    {
        float in = x * ruIn;
        if (ruHot) in = diodeClip (in) * 1.5f;                     // overloaded input op-amp, asymmetric
        if (ruGrowl > 0.0f) g = clampf (g * clampf (1.0f + ruGrowl * bpPrev, 0.3f, 2.5f), 1.0e-5f, 12.0f);

        const float q = 1.0f - res;
        const float R = ruRmin + (1.0f - ruRmin) * q * q;            // negative at the top with Scream
        // slew limit: an integrator's rate is g * input, clipped; so its gain falls with level and cutoff
        const float sl = ruSlew * (0.3f + 2.0f * std::min (g, 1.5f));
        const float gt1 = g / (1.0f + sl * std::fabs (hpPrev));
        const float gt2 = g / (1.0f + sl * std::fabs (bpPrev));

        const float den = std::max (1.0f + 2.0f * R * gt1 + gt1 * gt2, 0.2f);
        const float hp = (in - (2.0f * R + gt2) * s[0] - s[1]) / den;
        const float bp = gt1 * hp + s[0];
        const float lp = gt2 * bp + s[1];
        // the op-amps stop at the supply rails
        s[0] = clampf (bp + gt1 * hp, -ruRail, ruRail);
        s[1] = clampf (lp + gt2 * bp, -ruRail, ruRail);
        hpPrev = clampf (hp, -8.0f, 8.0f);
        bpPrev = clampf (bp, -ruRail, ruRail);

        switch (mode)
        {
            case 1:  return (clampf (lp, -ruRail, ruRail) + 0.6f * bpPrev) * ruOut;
            case 2:  return bpPrev * std::sqrt (2.0f * std::max (R, 0.05f)) * 1.4f * ruOut;
            case 3:  return clampf (hp, -2.0f * ruRail, 2.0f * ruRail) * ruOut;
            default: return clampf (lp, -ruRail, ruRail) * ruOut;
        }
    }
};

// Pre-filter high-pass (12 dB, linear SVF with a gentle peak).
struct Hpf
{
    float s1 = 0.0f, s2 = 0.0f;
    void reset() noexcept { s1 = s2 = 0.0f; }
    inline float tick (float x, float g, float R) noexcept
    {
        const float hp = (x - (2.0f * R + g) * s1 - s2) / (1.0f + 2.0f * R * g + g * g);
        const float bp = g * hp + s1;
        s1 = bp + g * hp;
        const float lp = g * bp + s2;
        s2 = lp + g * bp;
        return hp;
    }
    void flush() noexcept
    {
        if (std::fabs (s1) < 1.0e-15f) s1 = 0.0f;
        if (std::fabs (s2) < 1.0e-15f) s2 = 0.0f;
        if (! std::isfinite (s1 + s2)) reset();
    }
    void process (float* buf, int n, float g0, float g1, float res) noexcept
    {
        const float R = 1.0f - 0.82f * res;
        const float inv = n > 0 ? 1.0f / (float) n : 0.0f;
        const float dg = (g1 - g0) * inv;
        float g = g0;
        for (int i = 0; i < n; ++i)
        {
            g += dg;
            const float hp = (buf[i] - (2.0f * R + g) * s1 - s2) / (1.0f + 2.0f * R * g + g * g);
            const float bp = g * hp + s1;
            s1 = bp + g * hp;
            const float lp = g * bp + s2;
            s2 = lp + g * bp;
            buf[i] = hp;
        }
        if (std::fabs (s1) < 1.0e-15f) s1 = 0.0f;
        if (std::fabs (s2) < 1.0e-15f) s2 = 0.0f;
    }
};

} // namespace polyz
