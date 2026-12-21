// Polyz — band-limited analog-style oscillator core.
//
// One phase accumulator produces triangle, sawtooth, pulse and a sub-oscillator at once, each
// weighted, so the same core serves every oscillator model:
//   Trio VCO  — one fixed wave per oscillator (tri-saw is half triangle, half saw)
//   Duo VCO   — continuous morph triangle > saw > square > narrow pulse
//   DCO       — saw and pulse together plus a flip-flop sub-oscillator
//
// Anti-aliasing: every step discontinuity gets a 4-point polyBLEP residual and every slope
// discontinuity (triangle corners) a 4-point polyBLAMP residual, both derived from the cubic
// B-spline kernel and applied at the exact fractional time of the event — hard-sync resets
// included. The output is delayed by two samples so the residual can be spread over two samples
// on each side of the event. With the engine's 2x / 4x oversampling the result is effectively
// alias-free.
#pragma once

#include "PolyzMath.h"

namespace polyz
{
struct MultiOsc
{
    // waveform weights (set by the voice, may change every sample)
    float wTri = 0.0f, wSaw = 1.0f, wPulse = 0.0f, pw = 0.5f, wSub = 0.0f;
    int subType = 0; // 0: -1 oct square, 1: -2 oct square, 2: -1 oct 25% pulse

    float phase = 0.0f;
    float lastOut = 0.0f;   // most recent (delayed, corrected) output
    float wrapX = -1.0f;    // time since this sample's wrap, -1 if none (for hard sync)

    void reset (float startPhase) noexcept
    {
        phase = startPhase - std::floor (startPhase);
        subCount = 0;
        h0 = h1 = naiveValue (phase) + subValue (phase);
        pend = 0.0f;
        lastOut = h0;
    }

    // Advance one sample. dt = frequency / sampleRate (clamped to (0, 0.5)).
    // syncX >= 0: a master oscillator wrapped syncX samples before this sample -> hard reset.
    inline float process (float dt, float syncX = -1.0f) noexcept
    {
        dt = clampf (dt, 1.0e-7f, 0.5f);
        curDt = dt;
        invDt = 1.0f / dt;
        add0 = add1 = add2 = add3 = 0.0f;
        wrapX = -1.0f;

        if (syncX < 0.0f)
        {
            run (1.0f, 0.0f);
        }
        else
        {
            syncX = clampf (syncX, 0.0f, 0.9999f);
            run (1.0f - syncX, syncX);
            // reset to phase 0 at the sync instant
            const float before = naiveValue (phase);
            const float after  = naiveValue (0.0f);
            addStep (after - before, syncX);
            const float slopeBefore = phase < 0.5f ? 4.0f * dt : -4.0f * dt;
            addRamp ((4.0f * dt - slopeBefore) * wTri, syncX);
            phase = 0.0f;
            run (syncX, 0.0f);
        }

        const float out = h0 + add0;
        h0 = h1 + add1;
        h1 = naiveValue (phase) + subValue (phase) + add2 + pend;
        pend = add3;
        lastOut = out;
        return out;
    }

private:
    float h0 = 0.0f, h1 = 0.0f, pend = 0.0f;           // two-sample output delay + look-ahead
    float add0 = 0.0f, add1 = 0.0f, add2 = 0.0f, add3 = 0.0f; // residuals for n-2, n-1, n, n+1
    float curDt = 0.01f, invDt = 100.0f;
    int subCount = 0;

    inline float naiveValue (float p) const noexcept
    {
        const float tri = p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p;
        const float saw = 2.0f * p - 1.0f;
        // the pulse is high for the last 'pw' of the cycle, i.e. in phase with the saw's positive half,
        // the way a comparator-derived pulse is; DC removed, like AC coupling
        const float pul = (p >= 1.0f - pw ? 1.0f : -1.0f) - (2.0f * pw - 1.0f);
        return wTri * tri + wSaw * saw + wPulse * pul;
    }

    inline float subValue (float p) const noexcept
    {
        if (wSub == 0.0f) return 0.0f;
        switch (subType)
        {
            case 1:  return wSub * ((subCount & 2) ? -1.0f : 1.0f);
            case 2:  return wSub * ((((subCount & 1) == 0 && p < 0.5f) ? 1.0f : -1.0f) + 0.5f);
            default: return wSub * ((subCount & 1) ? -1.0f : 1.0f);
        }
    }

    // Cubic B-spline polyBLEP residual for a step of height h that happened x samples (0..1)
    // before the current sample n. Touches samples n-2, n-1, n and n+1.
    inline void addStep (float h, float x) noexcept
    {
        x = clampf (x, 0.0f, 0.99999f);
        const float x2 = x * x, x4 = x2 * x2;
        const float t = x - 1.0f, t2 = t * t, t3 = t2 * t, t4 = t2 * t2;     // t in [-1, 0)
        const float y = 1.0f - x, y2 = y * y;
        const float x3 = x2 * x;
        add0 += h * (x4 * (1.0f / 24.0f));
        add1 += h * (0.5f + (4.0f * t - 2.0f * t3 - 0.75f * t4) * (1.0f / 6.0f));
        add2 -= h * (0.5f + (-4.0f * x + 2.0f * x3 - 0.75f * x4) * (1.0f / 6.0f));
        add3 -= h * (y2 * y2 * (1.0f / 24.0f));
    }

    // Matching polyBLAMP residual for a slope change ds (per sample).
    static inline float blampInner (float t) noexcept // t in [-1, 0]
    {
        const float t2 = t * t, t4 = t2 * t2, t5 = t4 * t;
        return (1.0f / 120.0f) + 0.5f * (t + 1.0f) + (2.0f * t2 - 0.5f * t4 - 0.15f * t5) * (1.0f / 6.0f) - 0.275f;
    }
    inline void addRamp (float ds, float x) noexcept
    {
        if (ds == 0.0f) return;
        x = clampf (x, 0.0f, 0.99999f);
        const float x2 = x * x, y = 1.0f - x, y2 = y * y;
        add0 += ds * (x2 * x2 * x * (1.0f / 120.0f));
        add1 += ds * blampInner (x - 1.0f);
        add2 += ds * blampInner (-x);
        add3 += ds * (y2 * y2 * y * (1.0f / 120.0f));
    }

    // Events at phase points inside (a, b]; the segment ends 'tail' samples before the current sample.
    inline void crossings (float a, float b, float tail) noexcept
    {
        const float edge = 1.0f - pw;
        if (wPulse != 0.0f && a < edge && edge <= b)
            addStep (2.0f * wPulse, tail + (b - edge) * invDt);
        if (a < 0.5f && 0.5f <= b)
        {
            const float x = tail + (b - 0.5f) * invDt;
            if (wTri != 0.0f) addRamp (-8.0f * curDt * wTri, x);
            if (wSub != 0.0f && subType == 2 && (subCount & 1) == 0) addStep (-2.0f * wSub, x);
        }
    }

    inline void wrapEvent (float x) noexcept
    {
        float h = -2.0f * wSaw - 2.0f * wPulse;
        if (wSub != 0.0f)
        {
            const int before = subCount;
            subCount = (subCount + 1) & 3;
            float sb, sa;
            switch (subType)
            {
                case 1:  sb = (before & 2) ? -1.0f : 1.0f; sa = (subCount & 2) ? -1.0f : 1.0f; break;
                case 2:  sb = -1.0f; sa = (subCount & 1) == 0 ? 1.0f : -1.0f; break;
                default: sb = (before & 1) ? -1.0f : 1.0f; sa = (subCount & 1) ? -1.0f : 1.0f; break;
            }
            h += wSub * (sa - sb);
        }
        else
        {
            subCount = (subCount + 1) & 3;
        }
        addStep (h, x);
        if (wTri != 0.0f) addRamp (8.0f * curDt * wTri, x);
        if (wrapX < 0.0f) wrapX = x;
    }

    // Advance the phase by dt * dur samples; the run ends 'tail' samples before the current sample.
    inline void run (float dur, float tail) noexcept
    {
        float a = phase;
        float b = a + curDt * dur;
        while (b >= 1.0f)
        {
            const float xw = tail + (b - 1.0f) * invDt;
            crossings (a, 1.0f, xw);
            wrapEvent (xw);
            a = 0.0f;
            b -= 1.0f;
        }
        crossings (a, b, tail);
        phase = b;
    }
};

// Shape helpers -----------------------------------------------------------------------------

// Trio VCO wave selector -> weights. shapeMod (-1..1) widens / narrows the pulse waves.
inline void setTrioWave (MultiOsc& o, int wave, float shapeMod) noexcept
{
    o.wSub = 0.0f;
    switch (wave)
    {
        case 0:  o.wTri = 1.0f; o.wSaw = 0.0f; o.wPulse = 0.0f; break;                        // triangle
        case 1:  o.wTri = 0.55f; o.wSaw = 0.55f; o.wPulse = 0.0f; break;                      // tri-saw
        case 2:  o.wTri = 0.0f; o.wSaw = 1.0f; o.wPulse = 0.0f; break;                        // saw
        case 3:  o.wTri = 0.0f; o.wSaw = 0.0f; o.wPulse = 0.85f; o.pw = 0.5f; break;          // square
        case 4:  o.wTri = 0.0f; o.wSaw = 0.0f; o.wPulse = 0.95f; o.pw = 0.30f; break;         // wide pulse
        default: o.wTri = 0.0f; o.wSaw = 0.0f; o.wPulse = 1.10f; o.pw = 0.12f; break;         // narrow pulse
    }
    if (wave >= 3) o.pw = clampf (o.pw - shapeMod * 0.45f, 0.03f, 0.97f);
    else if (wave <= 1 && shapeMod != 0.0f)
    {
        // on triangle / tri-saw the shape mod blends towards saw
        const float m = clampf (shapeMod, 0.0f, 1.0f);
        o.wTri *= (1.0f - m);
        o.wSaw = o.wSaw * (1.0f - m) + m;
    }
}

// Duo VCO continuous morph: 0 triangle, 1/3 saw, 2/3 square, 1 narrow pulse.
inline void setDuoShape (MultiOsc& o, float s) noexcept
{
    s = clampf (s, 0.0f, 1.0f) * 3.0f;
    o.wSub = 0.0f;
    if (s < 1.0f)      { o.wTri = 1.0f - s; o.wSaw = s; o.wPulse = 0.0f; o.pw = 0.5f; }
    else if (s < 2.0f) { const float t = s - 1.0f; o.wTri = 0.0f; o.wSaw = 1.0f - t; o.wPulse = 0.85f * t; o.pw = 0.5f; }
    else               { const float t = s - 2.0f; o.wTri = 0.0f; o.wSaw = 0.0f; o.wPulse = 0.85f + 0.25f * t; o.pw = 0.5f - 0.45f * t; }
}

} // namespace polyz
