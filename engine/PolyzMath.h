// Polyz — shared math helpers.
// Plain C++17, no framework dependencies.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace polyz
{
constexpr float kPi    = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

inline float clampf (float x, float lo, float hi) noexcept { return x < lo ? lo : (x > hi ? hi : x); }
inline float lerpf (float a, float b, float t) noexcept { return a + (b - a) * t; }

// 2^x, ~1e-7 relative error over the useful range. Used for every pitch / cutoff conversion.
inline float fastExp2 (float x) noexcept
{
    x = clampf (x, -125.0f, 125.0f);
    const float xi = std::floor (x);
    const float f  = x - xi;
    const float p  = 1.0f + f * (0.693147180f + f * (0.240226507f + f * (0.0555041087f
                       + f * (0.00961812911f + f * 0.00133335581f))));
    union { int32_t i; float v; } u;
    u.i = ((int32_t) xi + 127) << 23;
    return p * u.v;
}

inline float semitonesToRatio (float st) noexcept { return fastExp2 (st * (1.0f / 12.0f)); }

// tanh via a [7/6] Pade approximant; accurate to ~1e-6 for |x| < 4.9, then saturates to +-1.
inline float fastTanh (float x) noexcept
{
    x = clampf (x, -4.9f, 4.9f);
    const float x2 = x * x;
    const float a  = x * (135135.0f + x2 * (17325.0f + x2 * (378.0f + x2)));
    const float b  = 135135.0f + x2 * (62370.0f + x2 * (3150.0f + x2 * 28.0f));
    return clampf (a / b, -1.0f, 1.0f);
}

// tanh(x) / x — the "gain" of a tanh stage, for the linearised zero-delay solvers below.
inline float tanhXdX (float x) noexcept
{
    const float ax = std::fabs (x);
    if (ax < 4.9f)
    {
        const float x2 = x * x;
        const float a  = 135135.0f + x2 * (17325.0f + x2 * (378.0f + x2));
        const float b  = 135135.0f + x2 * (62370.0f + x2 * (3150.0f + x2 * 28.0f));
        return a / b;
    }
    return 1.0f / ax;
}

// Soft clip with a gentle knee: x / sqrt(1 + x^2) style but cheaper.
inline float softClip (float x) noexcept
{
    x = clampf (x, -3.0f, 3.0f);
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}

// Asymmetric diode-ish clipper: positive half saturates a little earlier than the negative.
inline float diodeClip (float x) noexcept
{
    return x >= 0.0f ? fastTanh (x * 1.15f) * 0.92f : fastTanh (x * 0.9f) * 1.05f;
}

// Small fast PRNG (xorshift32).
struct Random
{
    uint32_t state = 0x9E3779B9u;
    void seed (uint32_t s) noexcept { state = s ? s : 0x9E3779B9u; }
    uint32_t nextU32() noexcept
    {
        uint32_t x = state;
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        state = x;
        return x;
    }
    float bipolar() noexcept { return (float) (int32_t) nextU32() * (1.0f / 2147483648.0f); } // [-1, 1)
    float unipolar() noexcept { return (float) (nextU32() >> 8) * (1.0f / 16777216.0f); }    // [0, 1)
};

// One-pole parameter smoother.
struct Smoother
{
    float value = 0.0f, coef = 0.0f;
    void setTime (float seconds, float rate) noexcept
    {
        coef = seconds <= 0.0f ? 0.0f : std::exp (-1.0f / (seconds * rate));
    }
    void reset (float v) noexcept { value = v; }
    float next (float target) noexcept { value = target + (value - target) * coef; return value; }
};

// Pink noise: Paul Kellet's refined filter (public domain).
struct PinkFilter
{
    float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    float process (float white) noexcept
    {
        b0 = 0.99886f * b0 + white * 0.0555179f;
        b1 = 0.99332f * b1 + white * 0.0750759f;
        b2 = 0.96900f * b2 + white * 0.1538520f;
        b3 = 0.86650f * b3 + white * 0.3104856f;
        b4 = 0.55000f * b4 + white * 0.5329522f;
        b5 = -0.7616f * b5 - white * 0.0168980f;
        const float out = b0 + b1 + b2 + b3 + b4 + b5 + b6 + white * 0.5362f;
        b6 = white * 0.115926f;
        return out * 0.11f;
    }
};

// Zero-delay-feedback one-pole (TPT). g = tan(pi * fc / fs).
struct OnePole
{
    float s = 0.0f;
    float lp (float x, float G) noexcept // G = g / (1 + g)
    {
        const float v = (x - s) * G;
        const float y = v + s;
        s = y + v;
        return y;
    }
    float hp (float x, float G) noexcept { return x - lp (x, G); }
    void reset() noexcept { s = 0.0f; }
};

inline float prewarp (float fc, float fs) noexcept
{
    const float w = clampf (fc / fs, 1.0e-6f, 0.49f);
    return std::tan (kPi * w);
}

} // namespace polyz
