// Polyz — one synth voice.
//
// Signal flow (all at the oversampled rate):
//
//   osc model (Trio / Duo / DCO) + noise, each through the colour stage (VintageColor.h) when it is on
//      + mixer feedback
//      -> drive -> HPF (12 dB) -> VCF (Ladder / Cascade / SVF / Sallen-Key / Russian) -> VCA (Env 1) -> pan
//
// Modulation is evaluated once per control block (8 host samples by default): envelopes and
// LFOs feed a fixed set of dedicated routings plus an 8-slot matrix. Cutoff, resonance, amplitude
// and pan are interpolated across the block so nothing zippers. Each voice also carries its own
// small "component tolerances" (osc tuning, cutoff, envelope speed, filter stage mismatch) and a
// slow random pitch / cutoff drift, scaled by the Analog knob.
#pragma once

#include "Filters.h"
#include "Modulators.h"
#include "Oscillator.h"
#include "PolyzParams.h"
#include "VintageColor.h"

namespace polyz
{
enum OscModel { OSC_TRIO = 0, OSC_DUO, OSC_DCO };

// Parameters decoded once per control block, shared by every voice.
struct Shared
{
    float fsOS = 88200.0f, blockSeconds = 0.0f;
    int oversample = 2;

    int oscModel = 0, vcfModel = 0, vcfMode = 0;
    float morph = 0.0f;

    int t1w = 2, t2w = 2, t3w = 2;
    float t1oct = 0, t2oct = 0, t3oct = 0, t2tune = 0, t3tune = 0;
    bool t3kt = true, tsync = false;
    float tfm = 0, tv1 = 1, tv2 = 0, tv3 = 0;

    float d1s = 0.33f, d2s = 0.33f, d1oct = 0, d2oct = 0, d2tune = 0, dxmod = 0, dring = 0, dmix = 0;
    bool dsync = false;

    float csaw = 1, cpulse = 0, cpw = 0, csub = 0, coct = 0;
    int csubtype = 0;

    float noise = 0, feedback = 0;
    int noiseType = 0;
    int pmodSrc = 0, smodSrc = 0;
    float pmodAmt = 0, smodAmt = 0;

    float hpfV = 0, hpfRes = 0;
    float vcfCut = 0.8f, vcfRes = 0, vcfEnv = 0, vcfKbd = 0.5f, vcfVel = 0, vcfDrive = 0, vcfFm = 0;
    int m1src = 0, m2src = 0;
    float m1amt = 0, m2amt = 0;

    float ampVel = 0.5f, ampPan = 0;
    int ampModSrc = 0;
    float ampModAmt = 0;

    float e1a = 0, e1d = 0.5f, e1s = 1, e1r = 0.3f, e1vel = 0, e1kbd = 0;
    float e2a = 0, e2d = 0.5f, e2s = 0.5f, e2r = 0.3f, e2vel = 0, e2kbd = 0;
    int e1m = 0, e2m = 0;

    int l1wave = 0, l2wave = 0, l1restart = 0, l2restart = 0;
    float l1hz = 1, l2hz = 1, l1phase = 0, l2phase = 0, l1delay = 0, l2delay = 0;
    float lfo1Global = 0, lfo2Global = 0;

    float vibValue = 0, vibDepth = 0;

    int mxSrc[kNumMatrixSlots] {}, mxVia[kNumMatrixSlots] {}, mxDst[kNumMatrixSlots] {};
    float mxAmt[kNumMatrixSlots] {};

    float modwheel = 0, aftertouch = 0, bendSemis = 0, bendNorm = 0, breath = 0, expression = 1;
    float analog = 0.35f, transpose = 0, fine = 0, glideTime = 0;
    int glideMode = 0;
    float uniDetuneCents = 0, uniSpread = 0;
    bool oscReset = false;
    bool usesOsc3Source = false;
    bool eco = false;            // low-power hosts: cheaper Ladder / Cascade
    bool ruOverload = false, ruScream = false;   // Russian filter options
    float ruStarve = 0, ruGrowl = 0;
    ColorShared col;             // oscillator colour
};

struct Voice
{
    // identity / allocation
    bool active = false, gate = false, sustained = false;
    int note = 60;
    float velocity = 0.8f, polyPressure = 0.0f;
    uint32_t age = 0;            // allocation order
    int uniIndex = 0, uniCount = 1;
    float uniOffset = 0.0f;      // -1..1 across the unison stack
    float noteRandom = 0.0f, alternate = 1.0f;
    float noteSeconds = 0.0f;

    float pitch = 60.0f, targetPitch = 60.0f;
    bool glideActive = false, everPlayed = false;

    MultiOsc o1, o2, o3;
    Vcf vcf;
    Hpf hpf;
    Envelope env1, env2;
    Lfo lfo1, lfo2;
    Random rng;
    PinkFilter pink;
    float red = 0.0f;
    VoiceColor color;

    float gPrev = -1.0f, hpfGPrev = -1.0f, resPrev = 0.0f;
    float ampPrev = 0.0f, panLPrev = 1.0f, panRPrev = 1.0f;
    float fbState = 0.0f;

    // per-voice component tolerances (fixed per voice slot) and drifts
    float tolOsc[3] {}, tolCutoff = 0.0f, tolEnv = 1.0f;
    float driftTarget[4] {}, driftValue[4] {}, driftTimer = 0.0f;

    void init (int voiceIndex)
    {
        rng.seed (0x1234567u + (uint32_t) voiceIndex * 0x9E3779B1u);
        for (int i = 0; i < 3; ++i) tolOsc[i] = rng.bipolar();
        tolCutoff = rng.bipolar();
        tolEnv = rng.bipolar();
        for (float& m : vcf.mismatch) m = 1.0f + 0.03f * rng.bipolar();
        for (int i = 0; i < 4; ++i) driftTarget[i] = driftValue[i] = rng.bipolar() * 0.3f;
        lfo1.rng.seed (rng.nextU32());
        lfo2.rng.seed (rng.nextU32());
        o1.reset (rng.unipolar()); o2.reset (rng.unipolar()); o3.reset (rng.unipolar());
        color.rng.seed (0x7E57u + (uint32_t) voiceIndex * 0x9E3779B1u);
        color.reset();
    }

    void start (int n, float vel, int uIdx, int uCount, bool retrigger, bool glide, const Shared& sh,
                float startPitchIfFresh, float alt)
    {
        const bool fresh = ! active;
        note = n;
        velocity = vel;
        uniIndex = uIdx;
        uniCount = uCount;
        uniOffset = uCount > 1 ? (2.0f * (float) uIdx / (float) (uCount - 1) - 1.0f) : 0.0f;
        targetPitch = (float) n;
        if (! glide || sh.glideTime <= 0.0f)
            pitch = targetPitch;
        else if (fresh && ! everPlayed)
            pitch = startPitchIfFresh;
        glideActive = glide && sh.glideTime > 0.0f;
        everPlayed = true;

        if (retrigger || fresh)
        {
            noteRandom = rng.bipolar();
            alternate = alt;
            noteSeconds = 0.0f;
            env1.noteOn();
            env2.noteOn();
            if (sh.l1restart == 1) lfo1.restart (0.0f);
            if (sh.l2restart == 1) lfo2.restart (0.0f);
            if (sh.oscReset)
            {
                o1.reset (0.0f); o2.reset (0.0f); o3.reset (0.0f);
            }
            else if (fresh)
            {
                o1.reset (rng.unipolar()); o2.reset (rng.unipolar()); o3.reset (rng.unipolar());
            }
        }
        if (fresh)
        {
            vcf.reset();
            hpf.reset();
            color.reset();
            gPrev = hpfGPrev = -1.0f;
            ampPrev = 0.0f;
            fbState = 0.0f;
        }
        active = true;
        gate = true;
        sustained = false;
    }

    void release() { gate = false; sustained = false; env1.noteOff(); env2.noteOff(); }
    void kill() { active = false; gate = false; env1.kill(); env2.kill(); }

    // Render n host samples (n * os oversampled samples), adding into outL / outR (oversampled).
    void render (float* outL, float* outR, int n, const Shared& sh) noexcept
    {
        const int os = sh.oversample;
        const int N = n * os;
        const float fs = sh.fsOS;

        // ---------------------------------------------------------- drift (slow random walk)
        driftTimer -= sh.blockSeconds;
        if (driftTimer <= 0.0f)
        {
            driftTimer = 0.25f + 0.9f * rng.unipolar();
            for (float& t : driftTarget) t = rng.bipolar();
        }
        const float dk = 1.0f - std::exp (-sh.blockSeconds / 0.6f);
        for (int i = 0; i < 4; ++i) driftValue[i] += (driftTarget[i] - driftValue[i]) * dk;

        // ---------------------------------------------------------- glide
        if (glideActive && pitch != targetPitch)
        {
            const float k = 1.0f - std::exp (-sh.blockSeconds / std::max (sh.glideTime * 0.35f, 1.0e-4f));
            pitch += (targetPitch - pitch) * k;
            if (std::fabs (targetPitch - pitch) < 0.002f) pitch = targetPitch;
        }
        else pitch = targetPitch;

        // ---------------------------------------------------------- modulation sources
        float src[SRC_COUNT];
        const float vel = velocity;
        const float fade1 = sh.l1delay > 0.0f ? clampf (noteSeconds / sh.l1delay, 0.0f, 1.0f) : 1.0f;
        const float fade2 = sh.l2delay > 0.0f ? clampf (noteSeconds / sh.l2delay, 0.0f, 1.0f) : 1.0f;
        const float lfoInc1 = sh.l1hz * sh.blockSeconds, lfoInc2 = sh.l2hz * sh.blockSeconds;
        float lv1 = sh.l1restart == 1 ? lfo1.advance (lfoInc1, sh.l1wave, sh.l1phase) : sh.lfo1Global;
        float lv2 = sh.l2restart == 1 ? lfo2.advance (lfoInc2, sh.l2wave, sh.l2phase) : sh.lfo2Global;

        // matrix destinations that feed back into the sources (LFO rate, env speed) act next block
        src[SRC_OFF]        = 0.0f;
        src[SRC_ENV1]       = env1.value * (1.0f - sh.e1vel * (1.0f - vel));
        src[SRC_ENV2]       = env2.value * (1.0f - sh.e2vel * (1.0f - vel));
        src[SRC_LFO1]       = lv1 * fade1;
        src[SRC_LFO2]       = lv2 * fade2;
        src[SRC_VELOCITY]   = vel;
        src[SRC_MODWHEEL]   = sh.modwheel;
        src[SRC_AFTERTOUCH] = std::max (sh.aftertouch, polyPressure);
        src[SRC_PITCHBEND]  = sh.bendNorm;
        src[SRC_KEY]        = ((float) note - 60.0f) * (1.0f / 60.0f);
        src[SRC_GATE]       = gate ? 1.0f : 0.0f;
        src[SRC_RANDOM]     = noteRandom;
        src[SRC_OSC3]       = o3.lastOut;
        src[SRC_BREATH]     = sh.breath;
        src[SRC_EXPRESSION] = sh.expression;
        src[SRC_ALTERNATE]  = alternate;
        src[SRC_UNISON]     = uniOffset;
        src[SRC_VIBRATO]    = sh.vibValue;

        float dst[DST_COUNT];
        for (float& d : dst) d = 0.0f;
        for (int s = 0; s < kNumMatrixSlots; ++s)
        {
            if (sh.mxDst[s] == DST_OFF || sh.mxSrc[s] == SRC_OFF || sh.mxAmt[s] == 0.0f) continue;
            float v = src[sh.mxSrc[s]] * sh.mxAmt[s];
            if (sh.mxVia[s] != SRC_OFF) v *= src[sh.mxVia[s]];
            dst[sh.mxDst[s]] += v;
        }

        // ---------------------------------------------------------- envelopes (rate = oversampled)
        const float keyOct = ((float) note - 60.0f) / 12.0f;
        const float tolE = 1.0f + 0.07f * sh.analog * tolEnv;
        const float sc1 = tolE * fastExp2 (-sh.e1kbd * keyOct * 0.5f - dst[DST_ENV1_SPEED] * 4.0f);
        const float sc2 = tolE * fastExp2 (-sh.e2kbd * keyOct * 0.5f - dst[DST_ENV2_SPEED] * 4.0f);
        env1.setup (map::envTime (sh.e1a) * sc1, map::envTime (sh.e1d) * sc1, sh.e1s, map::envTime (sh.e1r) * sc1, sh.e1m, fs);
        env2.setup (map::envTime (sh.e2a) * sc2, map::envTime (sh.e2d) * sc2, sh.e2s, map::envTime (sh.e2r) * sc2, sh.e2m, fs);

        // ---------------------------------------------------------- pitch
        const bool isDco = sh.oscModel == OSC_DCO;
        const float driftAmt = sh.analog * (isDco ? 0.15f : 1.0f);
        const float vib = sh.vibValue * (sh.vibDepth + dst[DST_VIBRATO] * 0.6f);
        const float pmodV = src[sh.pmodSrc] * sh.pmodAmt * std::fabs (sh.pmodAmt) * 24.0f;
        const float common = pitch + sh.transpose + sh.fine * 0.01f + sh.bendSemis + vib + pmodV + dst[DST_PITCH]
                           + uniOffset * sh.uniDetuneCents * 0.01f;
        auto oscPitch = [&] (int i, float offset) {
            return common + offset + driftAmt * (0.035f * tolOsc[i] + 0.03f * driftValue[i]);
        };
        auto hzToDt = [&] (float semis) {
            return clampf (440.0f * fastExp2 ((semis - 69.0f) * (1.0f / 12.0f)) / fs, 1.0e-7f, 0.45f);
        };

        const float smod = src[sh.smodSrc] * sh.smodAmt;
        float dt1 = 0, dt2 = 0, dt3 = 0;
        float lvl1 = 0, lvl2 = 0, lvl3 = 0;
        bool needO3 = false;

        if (sh.oscModel == OSC_TRIO)
        {
            dt1 = hzToDt (oscPitch (0, sh.t1oct * 12.0f + dst[DST_O1_PITCH]));
            dt2 = hzToDt (oscPitch (1, sh.t2oct * 12.0f + sh.t2tune + dst[DST_O2_PITCH]));
            if (sh.t3kt) dt3 = hzToDt (oscPitch (2, sh.t3oct * 12.0f + sh.t3tune + dst[DST_O3_PITCH]));
            else         dt3 = clampf (2.0f * fastExp2 (sh.t3oct + (sh.t3tune + dst[DST_O3_PITCH]) / 12.0f) / fs, 1.0e-7f, 0.45f);
            setTrioWave (o1, sh.t1w, smod + dst[DST_O1_SHAPE]);
            setTrioWave (o2, sh.t2w, smod + dst[DST_O2_SHAPE]);
            setTrioWave (o3, sh.t3w, smod + dst[DST_O3_SHAPE]);
            lvl1 = clampf (sh.tv1 + dst[DST_O1_LEVEL], 0.0f, 1.0f);
            lvl2 = clampf (sh.tv2 + dst[DST_O2_LEVEL], 0.0f, 1.0f);
            lvl3 = clampf (sh.tv3 + dst[DST_O3_LEVEL], 0.0f, 1.0f);
            needO3 = lvl3 > 0.0f || sh.tfm + dst[DST_XMOD] > 0.0f || sh.usesOsc3Source;
        }
        else if (sh.oscModel == OSC_DUO)
        {
            dt1 = hzToDt (oscPitch (0, sh.d1oct * 12.0f + dst[DST_O1_PITCH]));
            dt2 = hzToDt (oscPitch (1, sh.d2oct * 12.0f + sh.d2tune + dst[DST_O2_PITCH]));
            setDuoShape (o1, sh.d1s + smod + dst[DST_O1_SHAPE]);
            setDuoShape (o2, sh.d2s + smod + dst[DST_O2_SHAPE]);
            lvl1 = clampf (1.0f - sh.dmix + dst[DST_O1_LEVEL], 0.0f, 1.0f);
            lvl2 = clampf (sh.dmix + dst[DST_O2_LEVEL], 0.0f, 1.0f);
            lvl3 = clampf (sh.dring + dst[DST_O3_LEVEL], 0.0f, 1.0f);
        }
        else
        {
            dt1 = hzToDt (oscPitch (0, sh.coct * 12.0f + dst[DST_O1_PITCH]));
            o1.wSaw = clampf (sh.csaw + dst[DST_O1_LEVEL], 0.0f, 1.0f);
            o1.wPulse = clampf (sh.cpulse + dst[DST_O2_LEVEL], 0.0f, 1.0f) * 0.9f;
            o1.pw = clampf (0.5f - 0.45f * (sh.cpw + smod + dst[DST_O1_SHAPE]), 0.04f, 0.96f);
            o1.wTri = 0.0f;
            o1.wSub = clampf (sh.csub + dst[DST_O3_LEVEL], 0.0f, 1.0f) * 0.8f;
            o1.subType = sh.csubtype;
        }

        // ---------------------------------------------------------- filter targets
        const float env2v = src[SRC_ENV2];
        const float kbd = map::keytrack (sh.vcfKbd) * ((pitch + sh.transpose - 60.0f) / 12.0f);
        float cutOct = sh.vcfCut * 9.96578428f
                     + sh.vcfEnv * env2v * 8.0f
                     + kbd
                     + sh.vcfVel * (vel - 0.75f) * 4.0f
                     + (src[sh.m1src] * sh.m1amt + src[sh.m2src] * sh.m2amt) * 8.0f
                     + dst[DST_CUTOFF] * 8.0f
                     + sh.analog * (0.06f * tolCutoff + 0.04f * driftValue[3]);
        const float cutHz = clampf (20.0f * fastExp2 (cutOct), 8.0f, std::min (22000.0f, fs * 0.45f));
        const float g1 = prewarp (cutHz, fs);
        const float res1 = clampf (sh.vcfRes + dst[DST_RES], 0.0f, 1.0f);
        if (gPrev < 0.0f) { gPrev = g1; resPrev = res1; }

        const float hpfOct = sh.hpfV * 9.64385619f + dst[DST_HPF] * 8.0f;
        const bool useHpf = hpfOct > 0.05f;
        const float hpfG1 = useHpf ? prewarp (clampf (10.0f * fastExp2 (hpfOct), 5.0f, fs * 0.45f), fs) : 0.0f;
        if (hpfGPrev < 0.0f) hpfGPrev = hpfG1;
        const float hpfR = 1.0f - 0.82f * sh.hpfRes;

        const float driveDb = map::driveDb (clampf (sh.vcfDrive + dst[DST_DRIVE], 0.0f, 1.0f));
        const float driveGain = fastExp2 (driveDb * 0.16609640f);   // dB -> linear (log2(10)/20)
        const float postGain = 1.0f / std::sqrt (driveGain);
        const float noiseLvl = clampf (sh.noise + dst[DST_NOISE], 0.0f, 1.0f) * 1.1f;
        const float fbAmt = clampf (sh.feedback + dst[DST_FEEDBACK], 0.0f, 1.0f) * 1.3f;
        const float fmDepth = clampf (sh.tfm + dst[DST_XMOD], 0.0f, 1.0f);
        const float xmod = clampf (sh.dxmod + dst[DST_XMOD], 0.0f, 1.0f) * 3.0f;
        const float vcfFm = sh.vcfFm * 4.0f;

        // ---------------------------------------------------------- amplitude and pan targets
        const float velGain = 1.0f - sh.ampVel * (1.0f - vel);
        const float ampMod = clampf (1.0f + src[sh.ampModSrc] * sh.ampModAmt + dst[DST_AMP], 0.0f, 2.0f);
        const float amp1 = velGain * ampMod * (1.0f - sh.e1vel * (1.0f - vel)) * 0.32f;
        const float pan = clampf (sh.ampPan + dst[DST_PAN] + uniOffset * sh.uniSpread, -1.0f, 1.0f);
        const float th = (pan + 1.0f) * (kPi * 0.25f);
        const float panL1 = 1.41421356f * std::cos (th), panR1 = 1.41421356f * std::sin (th);

        vcf.eco = sh.eco;
        vcf.ecoHold = false;   // fresh gains every block: cutoff, resonance or the model itself may have jumped
        const float invN = 1.0f / (float) N;
        const VcfLoop lp { dt1, dt2, dt3, lvl1, lvl2, lvl3, needO3, fmDepth * 3.0f, xmod,
                           noiseLvl, sh.noiseType, fbAmt, driveGain * 0.5f, postGain, vcfFm,
                           gPrev, (g1 - gPrev) * invN, resPrev, (res1 - resPrev) * invN,
                           useHpf, hpfGPrev, (hpfG1 - hpfGPrev) * invN, hpfR,
                           ampPrev, (amp1 - ampPrev) * invN, panLPrev, (panL1 - panLPrev) * invN,
                           panRPrev, (panR1 - panRPrev) * invN, sh.vcfMode, sh.morph };

        if (sh.col.on)
        {
            const float dts[4] = { dt1, dt2, dt3, dt1 };
            // full scale: the DCO adds its waves up before the converter
            const float full = isDco ? std::max (1.15f, o1.wSaw + o1.wPulse + o1.wSub) : 1.15f;
            color.setup (sh.col, dts, pitch + sh.transpose, src[sh.col.modSrc] * sh.col.modAmt * 4.0f, full, fs);
        }

        if (sh.vcfModel == VCF_RUSSIAN) vcf.setRussian (sh.ruOverload, sh.ruScream, sh.ruStarve, sh.ruGrowl);
        switch (sh.oscModel * VCF_COUNT + sh.vcfModel)
        {
            case 0:  loop<OSC_TRIO, VCF_LADDER> (outL, outR, N, lp, sh); break;
            case 1:  loop<OSC_TRIO, VCF_CASCADE> (outL, outR, N, lp, sh); break;
            case 2:  loop<OSC_TRIO, VCF_SVF> (outL, outR, N, lp, sh); break;
            case 3:  loop<OSC_TRIO, VCF_SALLENKEY> (outL, outR, N, lp, sh); break;
            case 4:  loop<OSC_TRIO, VCF_RUSSIAN> (outL, outR, N, lp, sh); break;
            case 5:  loop<OSC_DUO, VCF_LADDER> (outL, outR, N, lp, sh); break;
            case 6:  loop<OSC_DUO, VCF_CASCADE> (outL, outR, N, lp, sh); break;
            case 7:  loop<OSC_DUO, VCF_SVF> (outL, outR, N, lp, sh); break;
            case 8:  loop<OSC_DUO, VCF_SALLENKEY> (outL, outR, N, lp, sh); break;
            case 9:  loop<OSC_DUO, VCF_RUSSIAN> (outL, outR, N, lp, sh); break;
            case 10:  loop<OSC_DCO, VCF_LADDER> (outL, outR, N, lp, sh); break;
            case 11:  loop<OSC_DCO, VCF_CASCADE> (outL, outR, N, lp, sh); break;
            case 12:  loop<OSC_DCO, VCF_SVF> (outL, outR, N, lp, sh); break;
            case 13:  loop<OSC_DCO, VCF_SALLENKEY> (outL, outR, N, lp, sh); break;
            default: loop<OSC_DCO, VCF_RUSSIAN> (outL, outR, N, lp, sh); break;
        }

        gPrev = g1; resPrev = res1; hpfGPrev = hpfG1;
        ampPrev = amp1; panLPrev = panL1; panRPrev = panR1;
        vcf.flush();
        hpf.flush();
        if (sh.col.on) color.flush();
        if (! std::isfinite (fbState)) fbState = 0.0f;
        noteSeconds += sh.blockSeconds;

        if (! env1.active()) active = false;
    }

private:
    struct VcfLoop
    {
        float dt1, dt2, dt3, lvl1, lvl2, lvl3;
        bool needO3;
        float fmOct, xmod, noise;
        int noiseType;
        float fb, inGain, postGain, vcfFm;
        float g, dg, r, dr;
        bool useHpf;
        float hg, dhg, hR;
        float amp, damp, pl, dpl, pr, dpr;
        int mode;
        float morph;
    };

    inline float noiseSample (int type) noexcept
    {
        const float w = rng.bipolar();
        if (type == 1) return pink.process (w) * 2.2f;
        if (type == 2) { red = red * 0.985f + w * 0.12f; return red * 1.6f; }
        return w * 0.8f;
    }

    template <int OM, int FM>
    void loop (float* outL, float* outR, int N, const VcfLoop& p, const Shared& sh) noexcept
    {
        if (sh.col.on) run<OM, FM, true> (outL, outR, N, p, sh);
        else           run<OM, FM, false> (outL, outR, N, p, sh);
    }

    template <int OM, int FM, bool COLOR>
    void run (float* outL, float* outR, int N, const VcfLoop& p, const Shared& sh) noexcept
    {
        float g = p.g, r = p.r, hg = p.hg, amp = p.amp, pl = p.pl, pr = p.pr;
        float fb = fbState;
        const bool sync = (OM == OSC_TRIO) ? sh.tsync : sh.dsync;
        const ColorShared& col = sh.col;
        for (int j = 0; j < N; ++j)
        {
            // colour stage: each source goes to the coloured bus, the dry bus, or both (Amount)
            float wet = 0.0f;
            auto through = [&] (int i, float v, float lvl) -> float
            {
                if (! col.route[i] || lvl <= 0.0f) return lvl * v;
                wet += lvl * color.source (i, v, col);
                return lvl * v * color.dry;
            };
            g += p.dg; r += p.dr; hg += p.dhg; amp += p.damp; pl += p.dpl; pr += p.dpr;

            float mix, fmSig;
            if constexpr (OM == OSC_TRIO)
            {
                float fmMul = 1.0f, v3 = 0.0f;
                if (p.needO3)
                {
                    v3 = o3.process (p.dt3);
                    if (p.fmOct > 0.0f) fmMul = fastExp2 (p.fmOct * v3);
                }
                const float v1 = o1.process (p.dt1 * fmMul);
                const float v2 = p.lvl2 > 0.0f || sync ? o2.process (p.dt2 * fmMul, sync ? o1.wrapX : -1.0f) : 0.0f;
                if constexpr (COLOR) mix = through (0, v1, p.lvl1) + through (1, v2, p.lvl2) + through (2, v3, p.lvl3);
                else mix = p.lvl1 * v1 + p.lvl2 * v2 + p.lvl3 * v3;
                fmSig = v1;
            }
            else if constexpr (OM == OSC_DUO)
            {
                const float m = p.xmod > 0.0f ? std::max (0.0f, 1.0f + p.xmod * o2.lastOut) : 1.0f;
                const float v1 = o1.process (p.dt1 * m);
                const float v2 = o2.process (p.dt2, sync ? o1.wrapX : -1.0f);
                // Osc 3 is the ring modulator here, so its switch colours the ring
                if constexpr (COLOR) mix = through (0, v1, p.lvl1) + through (1, v2, p.lvl2) + through (2, v1 * v2, p.lvl3 * 1.4f);
                else mix = p.lvl1 * v1 + p.lvl2 * v2 + p.lvl3 * 1.4f * v1 * v2;
                fmSig = v1;
            }
            else
            {
                const float v1 = o1.process (p.dt1);
                if constexpr (COLOR) mix = through (0, v1, 1.0f);
                else mix = v1;
                fmSig = v1;
            }

            float x = mix;
            if constexpr (COLOR)
            {
                if (p.noise > 0.0f) x += through (3, noiseSample (p.noiseType), p.noise);
                x += color.output (wet, col.steep);
            }
            else if (p.noise > 0.0f) x += p.noise * noiseSample (p.noiseType);
            if (p.fb > 0.0f) x += p.fb * fastTanh (fb * 1.6f);
            x *= p.inGain;
            if (p.useHpf) x = hpf.tick (x, hg, p.hR);
            float gi = g;
            if (p.vcfFm > 0.0f) gi = clampf (g * fastExp2 (p.vcfFm * fmSig), 1.0e-5f, 12.0f);
            float y = vcf.tick<FM> (x, gi, r, p.mode, p.morph);
            fb = y;
            y *= p.postGain;

            const float e = env1.tick();
            env2.tick();
            const float out = y * e * amp;
            outL[j] += out * pl;
            outR[j] += out * pr;
        }
        fbState = fb;
    }
};

} // namespace polyz
