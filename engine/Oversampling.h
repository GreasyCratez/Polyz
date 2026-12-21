// Polyz — polyphase IIR half-band decimators.
//
// The voices run at 2x or 4x the host rate and are summed before decimation (decimation is
// linear, so one decimator per channel serves all voices). Each 2:1 stage is a pair of allpass
// chains (Valenzuela & Constantinides polyphase half-band); the coefficients are computed at start-up
// from the textbook elliptic design equations, so there is no table to get wrong.
#pragma once

#include "PolyzMath.h"

namespace polyz
{
namespace halfband
{
    inline void transitionParams (double transition, double& k, double& q)
    {
        k = std::tan ((1.0 - transition * 2.0) * 3.14159265358979323846 / 4.0);
        k *= k;
        const double kksqrt = std::pow (1.0 - k * k, 0.25);
        const double e  = 0.5 * (1.0 - kksqrt) / (1.0 + kksqrt);
        const double e2 = e * e;
        const double e4 = e2 * e2;
        q = e * (1.0 + e4 * (2.0 + e4 * (15.0 + 150.0 * e4)));
    }

    inline double accNum (double q, int order, int c)
    {
        double result = 0.0, term;
        int i = 0, j = 1;
        do
        {
            term = std::pow (q, (double) (i * (i + 1))) * std::sin ((i * 2 + 1) * c * 3.14159265358979323846 / order) * j;
            result += term;
            j = -j;
            ++i;
        } while (std::fabs (term) > 1e-100 && i < 100);
        return result;
    }

    inline double accDen (double q, int order, int c)
    {
        double result = 0.0, term;
        int i = 1, j = -1;
        do
        {
            term = std::pow (q, (double) (i * i)) * std::cos (i * 2 * c * 3.14159265358979323846 / order) * j;
            result += term;
            j = -j;
            ++i;
        } while (std::fabs (term) > 1e-100 && i < 100);
        return result;
    }

    // nbrCoefs allpass coefficients for a half-band filter with the given transition bandwidth
    // (normalised to the input sample rate, 0 < transition < 0.5).
    inline void design (float* coefs, int nbrCoefs, double transition)
    {
        double k, q;
        transitionParams (transition, k, q);
        const int order = nbrCoefs * 2 + 1;
        for (int index = 0; index < nbrCoefs; ++index)
        {
            const int c = index + 1;
            const double num = accNum (q, order, c) * std::pow (q, 0.25);
            const double den = accDen (q, order, c) + 0.5;
            const double ww = num / den;
            const double wwsq = ww * ww;
            const double x = std::sqrt ((1.0 - wwsq * k) * (1.0 - wwsq / k)) / (1.0 + wwsq);
            coefs[index] = (float) ((1.0 - x) / (1.0 + x));
        }
    }
} // namespace halfband

// 2:1 decimator. N coefficients, alternately assigned to the two allpass paths.
template <int N>
struct Decimator2x
{
    float coef[N] {};
    float x[N] {}, y[N] {};

    void design (double transition) { halfband::design (coef, N, transition); reset(); }
    void reset() { for (int i = 0; i < N; ++i) x[i] = y[i] = 0.0f; }

    // in0 is the earlier input sample, in1 the later one.
    inline float process (float in0, float in1) noexcept
    {
        float a = in1; // path 0
        float b = in0; // path 1
        for (int i = 0; i < N; i += 2)
        {
            const float ta = (a - y[i]) * coef[i] + x[i];
            x[i] = a; y[i] = ta; a = ta;
            if (i + 1 < N)
            {
                const float tb = (b - y[i + 1]) * coef[i + 1] + x[i + 1];
                x[i + 1] = b; y[i + 1] = tb; b = tb;
            }
        }
        return 0.5f * (a + b);
    }
};

// Decimates a buffer at 1x, 2x or 4x down to the host rate, in place, for one channel.
struct Downsampler
{
    Decimator2x<12> stage2;  // 2x -> 1x, steep (passes 20 kHz at 44.1 kHz)
    Decimator2x<4>  stage4;  // 4x -> 2x, gentle (the steep stage cleans up after it)

    void prepare()
    {
        stage2.design (0.0235);
        stage4.design (0.13);
    }
    void reset() { stage2.reset(); stage4.reset(); }

    // in: n * factor samples; out: n samples. in and out may alias (out <= in).
    void process (const float* in, float* out, int n, int factor) noexcept
    {
        if (factor == 1)
        {
            if (in != out) std::memmove (out, in, sizeof (float) * (size_t) n);
            return;
        }
        if (factor == 2)
        {
            for (int i = 0; i < n; ++i)
                out[i] = stage2.process (in[2 * i], in[2 * i + 1]);
            return;
        }
        for (int i = 0; i < n; ++i)
        {
            const float a = stage4.process (in[4 * i], in[4 * i + 1]);
            const float b = stage4.process (in[4 * i + 2], in[4 * i + 3]);
            out[i] = stage2.process (a, b);
        }
    }
};

} // namespace polyz
