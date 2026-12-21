// Polyz — master effects: chorus, phaser, delay, plate reverb (fixed order).
// All buffers are sized in prepare(); process() never allocates.
#pragma once

#include "PolyzMath.h"
#include <vector>

namespace polyz
{
// Fractional delay line with 4-point Hermite interpolation.
struct DelayLine
{
    std::vector<float> buf;
    int mask = 0, w = 0;

    void prepare (int maxSamples)
    {
        int size = 1;
        while (size < maxSamples + 4) size <<= 1;
        buf.assign ((size_t) size, 0.0f);
        mask = size - 1;
        w = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
    inline void push (float x) noexcept { buf[(size_t) w] = x; w = (w + 1) & mask; }
    // d: delay in samples (>= 1) measured from the most recently pushed sample
    inline float read (float d) const noexcept
    {
        d = clampf (d, 1.0f, (float) (mask - 3));
        const float rp = (float) w - d;
        int i = (int) std::floor (rp);
        const float f = rp - (float) i;
        const float xm1 = buf[(size_t) ((i - 1) & mask)], x0 = buf[(size_t) (i & mask)];
        const float x1 = buf[(size_t) ((i + 1) & mask)], x2 = buf[(size_t) ((i + 2) & mask)];
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }
    inline float readInt (int d) const noexcept { return buf[(size_t) ((w - d) & mask)]; }
};

// ------------------------------------------------------------------------------------------
// Bucket-brigade style stereo chorus. Modes: I (slow), II (deeper), I+II (fast shimmer), Wide.
struct Chorus
{
    DelayLine dl[2];
    float phase = 0.0f, fs = 44100.0f;
    OnePole lpw[2], hpw[2];

    void prepare (float sampleRate)
    {
        fs = sampleRate;
        for (auto& d : dl) d.prepare ((int) (0.03f * fs));
    }
    void reset() { for (auto& d : dl) d.clear(); phase = 0.0f; lpw[0].reset(); lpw[1].reset(); hpw[0].reset(); hpw[1].reset(); }

    void process (float* L, float* R, int n, int mode, float rate, float depth, float mix) noexcept
    {
        static const float baseHz[]  = { 0.5f, 0.83f, 8.0f, 0.35f };
        static const float baseMs[]  = { 3.2f, 3.6f, 3.0f, 6.5f };
        static const float swingMs[] = { 1.9f, 2.6f, 0.35f, 4.0f };
        mode = (int) clampf ((float) mode, 0.0f, 3.0f);
        const float hz = baseHz[mode] * std::pow (4.0f, (rate - 0.5f) * 2.0f);
        const float inc = hz / fs;
        const float centre = baseMs[mode] * 0.001f * fs;
        const float swing = swingMs[mode] * 0.001f * fs * (0.25f + 1.5f * depth);
        const float Glp = prewarp (9000.0f, fs) / (1.0f + prewarp (9000.0f, fs));
        const float Ghp = prewarp (90.0f, fs) / (1.0f + prewarp (90.0f, fs));
        const float wet = mix, dry = 1.0f - 0.5f * mix;
        for (int i = 0; i < n; ++i)
        {
            phase += inc;
            if (phase >= 1.0f) phase -= 1.0f;
            const float tri = phase < 0.5f ? 4.0f * phase - 1.0f : 3.0f - 4.0f * phase;
            float tri2 = tri;
            if (mode == 3) { const float p2 = phase + 0.25f - std::floor (phase + 0.25f); tri2 = p2 < 0.5f ? 4.0f * p2 - 1.0f : 3.0f - 4.0f * p2; }
            const float inL = L[i], inR = R[i];
            dl[0].push (softClip (inL * 0.8f) * 1.25f);
            dl[1].push (softClip (inR * 0.8f) * 1.25f);
            float wl = dl[0].read (centre + swing * tri);
            float wr = dl[1].read (centre - swing * (mode == 3 ? tri2 : tri));
            wl = hpw[0].hp (lpw[0].lp (wl, Glp), Ghp);
            wr = hpw[1].hp (lpw[1].lp (wr, Glp), Ghp);
            L[i] = inL * dry + wl * wet;
            R[i] = inR * dry + wr * wet;
        }
    }
};

// ------------------------------------------------------------------------------------------
// Six-stage stereo phaser with feedback.
struct Phaser
{
    float zL[6] {}, zR[6] {};
    float fbL = 0.0f, fbR = 0.0f, phase = 0.0f, fs = 44100.0f;

    void prepare (float sampleRate) { fs = sampleRate; reset(); }
    void reset() { for (int i = 0; i < 6; ++i) zL[i] = zR[i] = 0.0f; fbL = fbR = phase = 0.0f; }

    static inline float allpassChain (float x, float* z, float a) noexcept
    {
        for (int s = 0; s < 6; ++s)
        {
            const float y = a * x + z[s];
            z[s] = x - a * y;
            x = y;
        }
        return x;
    }

    void process (float* L, float* R, int n, float rateHz, float depth, float fb, float mix) noexcept
    {
        const float inc = rateHz / fs;
        const float lo = 120.0f, octaves = 1.0f + 4.5f * depth;
        const float feedback = 0.92f * fb;
        for (int i = 0; i < n; i += 16)
        {
            const int m = std::min (16, n - i);
            phase += inc * (float) m;
            phase -= std::floor (phase);
            const float lfoL = 0.5f - 0.5f * std::cos (kTwoPi * phase);
            float p2 = phase + 0.25f; p2 -= std::floor (p2);
            const float lfoR = 0.5f - 0.5f * std::cos (kTwoPi * p2);
            const float tL = std::tan (kPi * std::min (lo * fastExp2 (octaves * lfoL) / fs, 0.45f));
            const float tR = std::tan (kPi * std::min (lo * fastExp2 (octaves * lfoR) / fs, 0.45f));
            const float aL = (tL - 1.0f) / (tL + 1.0f), aR = (tR - 1.0f) / (tR + 1.0f);
            for (int j = i; j < i + m; ++j)
            {
                const float yl = allpassChain (L[j] + fbL * feedback, zL, aL);
                const float yr = allpassChain (R[j] + fbR * feedback, zR, aR);
                fbL = softClip (yl); fbR = softClip (yr);
                L[j] = L[j] * (1.0f - 0.5f * mix) + yl * mix * 0.7f;
                R[j] = R[j] * (1.0f - 0.5f * mix) + yr * mix * 0.7f;
            }
        }
        for (int s = 0; s < 6; ++s) { if (std::fabs (zL[s]) < 1e-15f) zL[s] = 0; if (std::fabs (zR[s]) < 1e-15f) zR[s] = 0; }
    }
};

// ------------------------------------------------------------------------------------------
// Stereo / ping-pong tape-ish delay with a tilt tone control in the loop.
struct Delay
{
    DelayLine dl[2];
    float fs = 44100.0f, timeSm = -1.0f, wowPhase = 0.0f;
    OnePole lp[2], hp[2];

    void prepare (float sampleRate)
    {
        fs = sampleRate;
        for (auto& d : dl) d.prepare ((int) (2.6f * fs));
        timeSm = -1.0f;
    }
    void reset() { for (auto& d : dl) d.clear(); lp[0].reset(); lp[1].reset(); hp[0].reset(); hp[1].reset(); }

    void process (float* L, float* R, int n, float timeSeconds, float fb, float tone, bool ping, float mix) noexcept
    {
        const float target = clampf (timeSeconds * fs, 8.0f, 2.5f * fs);
        if (timeSm < 0.0f) timeSm = target;
        const float smK = 1.0f - std::exp (-1.0f / (0.12f * fs));
        // tone < 0 darkens, > 0 thins the repeats
        const float lpHz = tone < 0.0f ? 16000.0f * fastExp2 (tone * 5.0f) : 16000.0f;
        const float hpHz = tone > 0.0f ? 40.0f * fastExp2 (tone * 4.5f) : 40.0f;
        const float Glp = prewarp (lpHz, fs) / (1.0f + prewarp (lpHz, fs));
        const float Ghp = prewarp (hpHz, fs) / (1.0f + prewarp (hpHz, fs));
        const float feedback = std::min (fb, 1.0f) * 1.02f;
        const float wowInc = 0.6f / fs;
        for (int i = 0; i < n; ++i)
        {
            timeSm += (target - timeSm) * smK;
            wowPhase += wowInc; if (wowPhase >= 1.0f) wowPhase -= 1.0f;
            const float d = timeSm * (1.0f + 0.0015f * std::sin (kTwoPi * wowPhase));
            const float outL = dl[0].read (d);
            const float outR = dl[1].read (d);
            float fl = hp[0].hp (lp[0].lp (outL, Glp), Ghp) * feedback;
            float fr = hp[1].hp (lp[1].lp (outR, Glp), Ghp) * feedback;
            const float inL = L[i], inR = R[i];
            if (ping)
            {
                dl[0].push (softClip ((inL + inR) * 0.5f + fr));
                dl[1].push (softClip (fl));
            }
            else
            {
                dl[0].push (softClip (inL + fl));
                dl[1].push (softClip (inR + fr));
            }
            L[i] = inL + outL * mix;
            R[i] = inR + outR * mix;
        }
    }
};

// ------------------------------------------------------------------------------------------
// Plate reverb: the figure-eight tank topology published by Jon Dattorro (JAES 1997),
// implemented from the paper's description. Delay lengths are scaled from its 29761 Hz reference.
struct Plate
{
    DelayLine pre, in1, in2, in3, in4, ap1L, dl1L, ap2L, dl2L, ap1R, dl1R, ap2R, dl2R;
    float fs = 44100.0f, scale = 1.0f, bw = 0.0f, dampL = 0.0f, dampR = 0.0f, lfo = 0.0f, size = -1.0f;
    float tankFbL = 0.0f, tankFbR = 0.0f;
    int lenIn[4] {}, lenAp1L = 0, lenDl1L = 0, lenAp2L = 0, lenDl2L = 0, lenAp1R = 0, lenDl1R = 0, lenAp2R = 0, lenDl2R = 0;
    int tapL[7] {}, tapR[7] {};

    void prepare (float sampleRate)
    {
        fs = sampleRate;
        const float k = fs / 29761.0f * 1.6f; // room for the size control
        pre.prepare ((int) (0.25f * fs));
        in1.prepare ((int) (142 * k)); in2.prepare ((int) (107 * k)); in3.prepare ((int) (379 * k)); in4.prepare ((int) (277 * k));
        ap1L.prepare ((int) (700 * k)); dl1L.prepare ((int) (4453 * k)); ap2L.prepare ((int) (1800 * k)); dl2L.prepare ((int) (3720 * k));
        ap1R.prepare ((int) (940 * k)); dl1R.prepare ((int) (4217 * k)); ap2R.prepare ((int) (2656 * k)); dl2R.prepare ((int) (3163 * k));
        size = -1.0f;
        setSize (0.7f);
    }

    void setSize (float s)
    {
        if (std::fabs (s - size) < 1.0e-4f) return;
        size = s;
        scale = fs / 29761.0f * (0.45f + 1.1f * s);
        auto L = [&] (int n) { return std::max (2, (int) ((float) n * scale)); };
        lenIn[0] = L (142); lenIn[1] = L (107); lenIn[2] = L (379); lenIn[3] = L (277);
        lenAp1L = L (672); lenDl1L = L (4453); lenAp2L = L (1800); lenDl2L = L (3720);
        lenAp1R = L (908); lenDl1R = L (4217); lenAp2R = L (2656); lenDl2R = L (3163);
        const int tl[7] = { 266, 2974, 1913, 1996, 1990, 187, 1066 };
        const int tr[7] = { 353, 3627, 1228, 2673, 2111, 335, 121 };
        for (int i = 0; i < 7; ++i) { tapL[i] = L (tl[i]); tapR[i] = L (tr[i]); }
    }

    void reset()
    {
        for (DelayLine* d : { &pre, &in1, &in2, &in3, &in4, &ap1L, &dl1L, &ap2L, &dl2L, &ap1R, &dl1R, &ap2R, &dl2R }) d->clear();
        bw = dampL = dampR = tankFbL = tankFbR = 0.0f;
    }

    // Schroeder allpass on a delay line: returns output, pushes the new internal value.
    static inline float allpass (DelayLine& d, int len, float x, float g) noexcept
    {
        const float delayed = d.readInt (len);
        const float v = x + g * delayed;   // note: sign convention per Dattorro (feed-forward -g)
        d.push (v);
        return delayed - g * v;
    }
    static inline float allpassMod (DelayLine& d, float len, float x, float g) noexcept
    {
        const float delayed = d.read (len);
        const float v = x - g * delayed;
        d.push (v);
        return delayed + g * v;
    }

    void process (float* L, float* R, int n, float decayKnob, float dampKnob, float preMs, float sizeKnob, float mix) noexcept
    {
        setSize (sizeKnob);
        const float decay = 0.2f + 0.78f * decayKnob;
        const float damping = 0.05f + 0.9f * dampKnob * dampKnob;
        const float bandwidth = 0.9995f;
        const int preLen = std::max (1, (int) (preMs * 0.001f * fs));
        const float lfoInc = 1.0f / fs;
        const float exc = 16.0f * scale / (0.45f + 1.1f * sizeKnob) * 0.6f;
        for (int i = 0; i < n; ++i)
        {
            const float input = (L[i] + R[i]) * 0.5f;
            pre.push (input);
            float x = pre.readInt (preLen);
            bw += bandwidth * (x - bw);
            x = bw;
            x = allpass (in1, lenIn[0], x, 0.75f);
            x = allpass (in2, lenIn[1], x, 0.75f);
            x = allpass (in3, lenIn[2], x, 0.625f);
            x = allpass (in4, lenIn[3], x, 0.625f);

            lfo += lfoInc; if (lfo >= 1.0f) lfo -= 1.0f;
            const float m = std::sin (kTwoPi * lfo) * exc;

            // left tank
            float a = x + tankFbR * decay;
            a = allpassMod (ap1L, (float) lenAp1L + m, a, 0.7f);
            dl1L.push (a);
            float b = dl1L.readInt (lenDl1L);
            dampL += (1.0f - damping) * (b - dampL);
            b = dampL * decay;
            b = allpass (ap2L, lenAp2L, b, -0.5f);
            dl2L.push (b);
            const float leftOut = dl2L.readInt (lenDl2L);

            // right tank
            float c = x + tankFbL * decay;
            c = allpassMod (ap1R, (float) lenAp1R - m, c, 0.7f);
            dl1R.push (c);
            float e = dl1R.readInt (lenDl1R);
            dampR += (1.0f - damping) * (e - dampR);
            e = dampR * decay;
            e = allpass (ap2R, lenAp2R, e, -0.5f);
            dl2R.push (e);
            const float rightOut = dl2R.readInt (lenDl2R);

            tankFbL = leftOut;
            tankFbR = rightOut;

            float yl = dl1R.readInt (tapL[0]) + dl1R.readInt (tapL[1]) - ap2R.readInt (tapL[2]) + dl2R.readInt (tapL[3])
                     - dl1L.readInt (tapL[4]) - ap2L.readInt (tapL[5]) - dl2L.readInt (tapL[6]);
            float yr = dl1L.readInt (tapR[0]) + dl1L.readInt (tapR[1]) - ap2L.readInt (tapR[2]) + dl2L.readInt (tapR[3])
                     - dl1R.readInt (tapR[4]) - ap2R.readInt (tapR[5]) - dl2R.readInt (tapR[6]);
            yl *= 0.6f; yr *= 0.6f;
            L[i] = L[i] * (1.0f - 0.4f * mix) + yl * mix;
            R[i] = R[i] * (1.0f - 0.4f * mix) + yr * mix;
        }
        if (std::fabs (dampL) < 1e-15f) dampL = 0; if (std::fabs (dampR) < 1e-15f) dampR = 0;
    }
};

} // namespace polyz
