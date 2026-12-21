// Polyz — envelopes and LFOs.
#pragma once

#include "PolyzMath.h"

namespace polyz
{
// ADSR with three behaviours:
//   Analog  — capacitor-style: attack charges towards an overshoot target (fast top, rounded
//             start), decay and release are exponential
//   Digital — linear attack, steeper exponential decay / release (punchy, exact)
//   ADS     — like Analog, but the release follows the decay time (vintage two-knob behaviour)
// Retriggering starts the attack from the current level, so stolen or legato voices never click.
struct Envelope
{
    enum Stage { IDLE, ATTACK, DECAY, SUSTAIN, RELEASE };
    int stage = IDLE;
    float value = 0.0f;

    void setup (float attackS, float decayS, float sustain, float releaseS, int model, float rate) noexcept
    {
        if (attackS == lastA && decayS == lastD && releaseS == lastR && model == lastModel && rate == lastRate)
        {
            sus = sustain;
            return;
        }
        lastA = attackS; lastD = decayS; lastR = releaseS; lastModel = model; lastRate = rate;
        sus = sustain;
        mdl = model;
        attackS = std::max (attackS, 0.0002f);
        decayS = std::max (decayS, 0.0005f);
        releaseS = std::max (releaseS, 0.0005f);
        if (model == 2) releaseS = decayS;

        if (model == 1)
        {
            aInc = 1.0f / (attackS * rate);
            dK = std::exp (-6.0f / (decayS * rate));
            rK = std::exp (-6.0f / (releaseS * rate));
        }
        else
        {
            aC = 1.0f - std::exp (-1.6094f / (attackS * rate)); // reaches 1.0 of a 1.25 target in attackS
            dK = std::exp (-4.0f / (decayS * rate));
            rK = std::exp (-4.0f / (releaseS * rate));
        }
    }

    void noteOn() noexcept { stage = ATTACK; }
    void noteOff() noexcept { if (stage != IDLE) stage = RELEASE; }
    void kill() noexcept { stage = IDLE; value = 0.0f; }
    bool active() const noexcept { return stage != IDLE; }

    inline float tick() noexcept
    {
        switch (stage)
        {
            case ATTACK:
                if (mdl == 1) value += aInc;
                else          value += (1.25f - value) * aC;
                if (value >= 1.0f) { value = 1.0f; stage = DECAY; }
                break;
            case DECAY:
                value = sus + (value - sus) * dK;
                if (std::fabs (value - sus) < 1.0e-5f) { value = sus; stage = SUSTAIN; }
                break;
            case SUSTAIN:
                value += (sus - value) * 0.002f; // follow sustain knob changes smoothly
                break;
            case RELEASE:
                value *= rK;
                if (value < 1.0e-5f) { value = 0.0f; stage = IDLE; }
                break;
            default: break;
        }
        return value;
    }

private:
    float sus = 1.0f, aInc = 0.01f, aC = 0.01f, dK = 0.99f, rK = 0.99f;
    int mdl = 0;
    float lastA = -1, lastD = -1, lastR = -1, lastRate = -1;
    int lastModel = -1;
};

enum LfoWave { LFO_SINE, LFO_TRI, LFO_SAWUP, LFO_SAWDOWN, LFO_SQUARE, LFO_SH, LFO_SMOOTH };

// Control-rate LFO. Output is bipolar -1..1.
struct Lfo
{
    float phase = 0.0f;
    float value = 0.0f;
    float rndPrev = 0.0f, rndNext = 0.0f, held = 0.0f;
    Random rng;

    void restart (float startPhase) noexcept { phase = startPhase - std::floor (startPhase); }

    // inc: cycles to advance (frequency * seconds elapsed). Returns the value at the new phase.
    inline float advance (float inc, int wave, float phaseOffset) noexcept
    {
        phase += inc;
        if (phase >= 1.0f)
        {
            phase -= std::floor (phase);
            rndPrev = rndNext;
            rndNext = rng.bipolar();
            held = rng.bipolar();
        }
        value = shape (wave, phaseOffset);
        return value;
    }

    // Phase set from outside (tempo-locked to the host's song position).
    inline float setPhase (float p, int wave, float phaseOffset) noexcept
    {
        p -= std::floor (p);
        if (p < phase - 0.5f) // wrapped
        {
            rndPrev = rndNext;
            rndNext = rng.bipolar();
            held = rng.bipolar();
        }
        phase = p;
        value = shape (wave, phaseOffset);
        return value;
    }

    inline float shape (int wave, float phaseOffset) const noexcept
    {
        float p = phase + phaseOffset;
        p -= std::floor (p);
        switch (wave)
        {
            case LFO_SINE:    return std::sin (kTwoPi * p);
            case LFO_TRI:     return p < 0.25f ? 4.0f * p : (p < 0.75f ? 2.0f - 4.0f * p : 4.0f * p - 4.0f);
            case LFO_SAWUP:   return 2.0f * p - 1.0f;
            case LFO_SAWDOWN: return 1.0f - 2.0f * p;
            case LFO_SQUARE:  return p < 0.5f ? 1.0f : -1.0f;
            case LFO_SH:      return held;
            default:
            {
                const float t = 0.5f - 0.5f * std::cos (kPi * phase);
                return rndPrev + (rndNext - rndPrev) * t;
            }
        }
    }
};

} // namespace polyz
