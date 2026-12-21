// Polyz — oscillator colour: the converter and the preamp a sound went through, by era.
//
// Sits between each oscillator and the mixer, so the analog part of the synth (drive, HPF, VCF,
// VCA) stays after the converter, as it was in the hybrid samplers and wavetable synths:
//
//   osc 1 ─ ColorChannel ─┐
//   osc 2 ─ ColorChannel ─┼─ sum ─ DC block ─ reconstruction filter ─ level ─ mix ─> mixer
//   osc 3 ─ ColorChannel ─┤
//   noise ─ ColorChannel ─┘
//   ColorChannel: sample (fixed or key-tracked clock) -> hiss -> distortion -> clip -> quantise -> hold
//
// Each oscillator has its own clock and quantiser, so two detuned oscillators beat against each
// other like two sample voices do, instead of being crushed as one signal.
//
// The hold is a true zero-order hold at a fractional clock: each step is placed at its exact time
// with a 2-point polyBLEP. The images heard are the machine's own, not an extra layer from the
// host's sample grid. The expensive part (distortion, quantiser) runs once per clock tick only.
//
// A machine is a set of starting values. The Bits, Rate and Filter knobs are trims around them:
// centred = the machine's own figure. The figures are published or approximate specifications and
// the choice of curves is ours; nothing here was measured on, or copied from, the hardware.
#pragma once

#include "PolyzMath.h"
#include "PolyzParams.h"

namespace polyz
{
enum ColorDist { CD_MACHINE = 0, CD_TUBE, CD_TAPE, CD_TRANSISTOR, CD_DIODE, CD_CLIP, CD_FOLD };

// Colour settings for one control block, shared by every voice.
struct ColorShared
{
    bool on = false;
    bool route[4] { true, true, true, true };    // osc 1, osc 2, osc 3, noise
    float mix = 1.0f, level = 1.0f;
    float rateHz = 48000.0f;                     // clock (at middle C when tracking)
    bool track = false;
    float cutHz = 20000.0f; bool cutTrack = false, steep = false;
    int modSrc = 0; float modAmt = 0.0f;
    // quantiser
    bool quant = false, companded = false;
    float levels = 32768.0f, invLevels = 1.0f / 32768.0f;
    float mant = 256.0f, invMant = 1.0f / 256.0f;
    // distortion
    int dist = CD_TAPE;
    float shape = 0.0f, gain = 1.0f, comp = 1.0f;
    static constexpr int kCurve = 256;
    float curve[kCurve + 2] {};                  // the distortion over -1 .. +1, rebuilt when its knobs move
    int curveDist = -1; float curveDrive = -1.0f;
    // age
    float hiss = 0.0f, jitter = 0.0f, msb = 0.0f;

    void set (int machine, float bitsTrim, float rateTrim, int clock, float filterTrim, int distType,
              float drive, float age, float mixIn, float levelDb) noexcept
    {
        on = machine > 0 && mixIn > 0.0005f;
        if (! on) return;
        const ColorMachine& m = kColorMachine[machine];
        mix = mixIn;
        level = fastExp2 (levelDb * 0.16609640f);

        const float bits = color::bits (machine, bitsTrim);
        quant = bits < color::kAnalogBits - 0.5f;
        companded = m.companded;
        levels = fastExp2 (bits - 1.0f);
        invLevels = 1.0f / levels;
        mant = std::max (1.0f, fastExp2 (bits - 4.0f));   // sign + 3 exponent bits, the rest mantissa
        invMant = 1.0f / mant;

        rateHz = color::rateHz (machine, rateTrim);
        track = clock == 0 ? m.track : clock == 2;
        cutHz = color::filterHz (machine, filterTrim);
        cutTrack = track && cutHz < 19000.0f;
        steep = m.steep;

        dist = distType == CD_MACHINE ? m.dist : distType;
        const float d = m.drive + (1.0f - m.drive) * drive;
        shape = std::min (1.0f, d * 6.0f);
        if (d <= 0.0f) shape = 0.0f;
        gain = fastExp2 (d * 30.0f * 0.16609640f);        // 0 .. +30 dB into the curve
        // loudness stays put as it saturates (a folder does not get louder, so it is left alone)
        comp = dist == CD_FOLD ? 1.0f : 1.0f / (1.0f + 0.75f * std::min (1.0f, d * 2.5f));
        if (shape > 0.0f && (dist != curveDist || std::fabs (d - curveDrive) > 0.0005f))
        {
            curveDist = dist; curveDrive = d;
            for (int i = 0; i < kCurve + 2; ++i)
            {
                const float x = (float) (i - kCurve / 2) * (2.0f / (float) kCurve);
                curve[i] = x + shape * (shaped (dist, x * gain) * comp - x);
            }
        }

        const float a = m.age + (1.0f - m.age) * age;
        hiss = 0.03f * a * a;
        jitter = 0.35f * a * a;
        msb = 0.02f * a * a;
        if (hiss < 0.00004f) hiss = jitter = msb = 0.0f;          // below -88 dB: not worth the time
    }

private:
    static inline float shaped (int type, float x) noexcept
    {
        switch (type)
        {
            case CD_TUBE:       return (softClip (x + 0.35f) - 0.337795f) * 0.9f;   // asymmetric: even harmonics
            case CD_TRANSISTOR: return fastTanh (x);
            case CD_DIODE:      return diodeClip (x);
            case CD_CLIP:       return clampf (x, -1.0f, 1.0f);
            case CD_FOLD:       { float t = x * 0.25f + 0.25f; t -= std::floor (t); return 1.0f - 4.0f * std::fabs (t - 0.5f); }
            default:            return softClip (x);
        }
    }
};

struct ColorChannel
{
    float phase = 0.0f, held = 0.0f, last = 0.0f, prevIn = 0.0f, stretch = 1.0f;

    void reset() noexcept { phase = 0.999f; held = last = prevIn = 0.0f; stretch = 1.0f; }

    // v: oscillator output scaled so that full scale is +-1. inc: clock ticks per sample.
    inline float tick (float v, float inc, const ColorShared& c, Random& rng) noexcept
    {
        float out = last;
        if (inc < 1.0f)
        {
            const float step = inc * stretch;
            phase += step;
            last = held;
            if (phase >= 1.0f)
            {
                phase -= 1.0f;
                const float x = std::min (phase / step, 1.0f);       // the tick was x samples ago
                float in = v + (prevIn - v) * x;
                if (c.hiss > 0.0f)
                {
                    const float n = rng.bipolar();
                    in += c.hiss * n;
                    stretch = 1.0f + c.jitter * n;
                }
                const float now = convert (in, c);
                const float h = now - held;
                held = now;
                out += h * 0.5f * x * x;
                last = now - h * 0.5f * (1.0f - x) * (1.0f - x);
            }
        }
        else
            last = held = convert (c.hiss > 0.0f ? v + c.hiss * rng.bipolar() : v, c);                       // clock above the host's: no hold
        prevIn = v;
        return out;
    }

private:
    static inline float roundInt (float x) noexcept { return (float) ((int) (x + 65536.5f) - 65536); }

    static inline float convert (float x, const ColorShared& c) noexcept
    {
        if (c.shape > 0.0f)
        {
            const float at = (clampf (x, -1.0f, 1.0f) + 1.0f) * (0.5f * (float) ColorShared::kCurve);
            const int i = (int) at;
            x = c.curve[i] + (c.curve[i + 1] - c.curve[i]) * (at - (float) i);
        }
        if (! c.quant) return x;
        x = clampf (x, -1.0f, 1.0f);
        if (c.companded)
        {
            // step size follows the level in octaves (seven of them), as mu-law and floating-point converters do
            union { float f; uint32_t u; } e, inv;
            e.f = std::max (std::fabs (x), 0.0078125f);
            e.u &= 0x7F800000u;
            inv.u = 0x7F000000u - e.u;
            x = roundInt (x * inv.f * c.mant) * c.invMant * e.f;
        }
        else
            x = roundInt (x * c.levels) * c.invLevels;
        return x + (x >= 0.0f ? c.msb : -c.msb);                     // a badly trimmed top bit
    }
};

// One voice's colour stage: four channels and the shared output filter.
struct VoiceColor
{
    ColorChannel ch[4];
    Random rng;                                  // its own, so the rest of the voice is untouched when off
    float inc[4] {};
    float g = 1.0f, k1 = 1.0f, dcK = 0.001f, inScale = 1.0f, outScale = 1.0f, wet = 1.0f, dry = 0.0f;
    float s1 = 0.0f, s2 = 0.0f, s3 = 0.0f, s4 = 0.0f, dc = 0.0f;

    void reset() noexcept
    {
        for (auto& c : ch) c.reset();
        s1 = s2 = s3 = s4 = dc = 0.0f;
    }

    // Per control block. dt: the oscillators' frequency / fs. semis: played pitch. mod: octaves of clock.
    void setup (const ColorShared& c, const float* dt, float semis, float mod, float fullScale, float fs) noexcept
    {
        const float modMul = mod != 0.0f ? fastExp2 (mod) : 1.0f;
        if (c.track)
        {
            // a whole number of samples per cycle, so the images land on the note's own harmonics
            const float n = std::max (2.0f, std::floor (c.rateHz * modMul * (1.0f / 261.62557f) + 0.5f));
            for (int i = 0; i < 4; ++i) inc[i] = dt[i] * n;
        }
        else
            for (float& i : inc) i = std::max (50.0f, c.rateHz * modMul) / fs;

        float hz = c.cutHz;
        if (c.cutTrack) hz *= fastExp2 ((semis - 60.0f) * (1.0f / 12.0f)) * modMul;
        g = prewarp (clampf (hz, 60.0f, 0.45f * fs), fs);
        k1 = 1.0f / (1.0f + g * (g + 1.41421356f));
        dcK = std::min (0.5f, kTwoPi * 8.0f / fs);
        inScale = 1.0f / fullScale;
        wet = c.mix * c.level * fullScale;
        dry = 1.0f - c.mix;
    }

    inline float source (int i, float v, const ColorShared& c) noexcept { return ch[i].tick (v * inScale, inc[i], c, rng); }

    inline float output (float x, bool steep) noexcept
    {
        x -= dc; dc += x * dcK;
        x = lowpass (x, s1, s2);
        if (steep) x = lowpass (x, s3, s4);
        return x * wet;
    }

    void flush() noexcept
    {
        for (float* s : { &s1, &s2, &s3, &s4, &dc })
            if (! std::isfinite (*s) || std::fabs (*s) < 1.0e-15f) *s = 0.0f;
    }

private:
    inline float lowpass (float x, float& a, float& b) noexcept     // 2-pole Butterworth, zero-delay
    {
        const float v3 = x - b;
        const float v1 = k1 * (a + g * v3);
        const float v2 = b + g * v1;
        a = 2.0f * v1 - a;
        b = 2.0f * v2 - b;
        return v2;
    }
};
} // namespace polyz
