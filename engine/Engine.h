// Polyz — the synth engine: voice allocation, MIDI, global modulators, oversampling, effects.
//
//   MIDI -> voice allocator (poly / mono / legato, unison stacks, glide)
//        -> up to 32 voices rendered at 1x / 2x / 4x  -> half-band decimation
//        -> chorus -> phaser -> delay -> plate -> master volume
//
// The host wrapper (src/Polyz.cpp) sets parameters with setParam(), forward MIDI, and call
// process() for the stretches between MIDI events.
#pragma once

#include "Effects.h"
#include "Oversampling.h"
#include "Voice.h"
#include <vector>

namespace polyz
{
class Engine
{
public:
    static constexpr int kMaxVoices = 32;

    Engine()
    {
        for (int i = 0; i < P_COUNT; ++i) params[i] = kParams[i].def;
        for (int i = 0; i < kMaxVoices; ++i) voices[i].init (i);
        lfo1.rng.seed (0xA5A5A5u);
        lfo2.rng.seed (0x5A5A5Au);
    }

    // The default control block is 8 samples; the MPC build uses a larger one to save CPU.
    void prepare (double sampleRate, int maxBlockSize, int controlBlock = 8)
    {
        fsBase = (float) sampleRate;
        ctrlBlock = std::max (1, std::min (controlBlock, 64));
        maxBlock = std::max (maxBlockSize, ctrlBlock);
        osL.assign ((size_t) (ctrlBlock * 4 + 8), 0.0f);
        osR.assign ((size_t) (ctrlBlock * 4 + 8), 0.0f);
        downL.prepare(); downR.prepare();
        chorus.prepare (fsBase); phaser.prepare (fsBase); delay.prepare (fsBase); plate.prepare (fsBase);
        masterSm.setTime (0.03f, fsBase);
        masterSm.reset (map::masterGain (params[P_MASTER]));
        currentOs = -1;
        reset();
    }

    void reset()
    {
        for (auto& v : voices) v.kill();
        downL.reset(); downR.reset();
        chorus.reset(); phaser.reset(); delay.reset(); plate.reset();
        stackSize = 0;
        sustainPedal = false;
    }

    // Caps the voice pool (including voices still in their release). Low-power hosts use this.
    void setVoiceLimit (int n) noexcept
    {
        voiceLimit = std::max (1, std::min (n, kMaxVoices));
        for (int i = voiceLimit; i < kMaxVoices; ++i) voices[i].kill();
    }
    int getVoiceLimit() const noexcept { return voiceLimit; }

    // Eco mode: Ladder / Cascade refresh their non-linear gains every second sample.
    void setEcoMode (bool on) noexcept { eco = on; }

    void setParam (int index, float plainValue) noexcept
    {
        if (index >= 0 && index < P_COUNT) params[index] = plainValue;
    }
    float getParam (int index) const noexcept { return (index >= 0 && index < P_COUNT) ? params[index] : 0.0f; }
    const float* paramArray() const noexcept { return params; }

    void setTransport (double bpmIn, bool playing, double ppq) noexcept
    {
        bpm = bpmIn > 1.0 ? bpmIn : 120.0;
        transportPlaying = playing;
        ppqPos = ppq;
    }

    // ------------------------------------------------------------------ MIDI
    void noteOn (int note, float vel) noexcept
    {
        if (vel <= 0.0f) { noteOff (note); return; }
        decodeVoiceSettings();
        alternateFlip = -alternateFlip;
        const int mode = (int) params[P_VOICE_MODE];
        if (heldCount() == 0 && (int) params[P_L1_RESTART] == 2) lfo1.restart (0.0f);
        if (heldCount() == 0 && (int) params[P_L2_RESTART] == 2) lfo2.restart (0.0f);

        if (mode == 0) polyNoteOn (note, vel);
        else monoNoteOn (note, vel, mode == 2);
    }

    void noteOff (int note) noexcept
    {
        const int mode = (int) params[P_VOICE_MODE];
        if (mode == 0)
        {
            for (auto& v : voices)
                if (v.active && v.gate && v.note == note)
                {
                    if (sustainPedal) v.sustained = true;
                    else v.release();
                }
            return;
        }
        // mono / legato
        removeFromStack (note);
        if (stackSize > 0)
        {
            const int n = noteStack[stackSize - 1];
            const float vel = velStack[stackSize - 1];
            for (auto& v : voices)
                if (v.active && v.gate)
                    v.start (n, vel, v.uniIndex, v.uniCount, false, true, sh, (float) n, alternateFlip);
        }
        else
        {
            for (auto& v : voices)
                if (v.active && v.gate)
                {
                    if (sustainPedal) v.sustained = true;
                    else v.release();
                }
        }
    }

    void controller (int cc, int value) noexcept
    {
        const float v = (float) value / 127.0f;
        switch (cc)
        {
            case 1:  modwheel = v; break;
            case 2:  breath = v; break;
            case 11: expression = v; break;
            case 64:
                sustainPedal = value >= 64;
                if (! sustainPedal)
                    for (auto& vc : voices)
                        if (vc.active && vc.sustained) vc.release();
                break;
            case 120: for (auto& vc : voices) vc.kill(); stackSize = 0; break;
            case 123: allNotesOff(); break;
            default: break;
        }
    }

    void pitchBend (int value14) noexcept { bend = clampf (((float) value14 - 8192.0f) / 8191.0f, -1.0f, 1.0f); }
    void channelPressure (float v) noexcept { aftertouch = clampf (v, 0.0f, 1.0f); }
    void polyPressure (int note, float v) noexcept
    {
        for (auto& vc : voices) if (vc.active && vc.note == note) vc.polyPressure = clampf (v, 0.0f, 1.0f);
    }
    void allNotesOff() noexcept
    {
        for (auto& v : voices) if (v.active) v.release();
        stackSize = 0;
    }

    int activeVoiceCount() const noexcept
    {
        int c = 0;
        for (auto& v : voices) c += v.active ? 1 : 0;
        return c;
    }

    // ------------------------------------------------------------------ audio
    void process (float* L, float* R, int n) noexcept
    {
        int done = 0;
        while (done < n)
        {
            const int m = std::min (ctrlBlock, n - done);
            renderBlock (L + done, R + done, m);
            done += m;
        }
        effects (L, R, n);
        for (int i = 0; i < n; ++i)
        {
            const float g = masterSm.next (map::masterGain (params[P_MASTER]));
            float l = L[i] * g, r = R[i] * g;
            if (! std::isfinite (l) || ! std::isfinite (r)) { l = r = 0.0f; panic = true; }
            L[i] = safetyClip (l); R[i] = safetyClip (r);
        }
        if (panic) { panic = false; reset(); }
    }

private:
    // Output protection: linear up to 0.85 (-1.4 dBFS), then a smooth knee that never passes 1.0,
    // so rare peaks (chords whose free-running oscillators happen to line up) round off instead of
    // hard-clipping the host or the MPC's converters.
    static inline float safetyClip (float x) noexcept
    {
        constexpr float t = 0.85f;
        const float a = std::fabs (x);
        if (a <= t) return x;
        const float y = t + (1.0f - t) * fastTanh ((a - t) / (1.0f - t));
        return x < 0.0f ? -y : y;
    }

    float params[P_COUNT];
    Voice voices[kMaxVoices];
    Shared sh;
    float fsBase = 44100.0f;
    int ctrlBlock = 8, maxBlock = 512, currentOs = -1;
    int voiceLimit = kMaxVoices;
    bool eco = false;
    std::vector<float> osL, osR;
    Downsampler downL, downR;
    Chorus chorus; Phaser phaser; Delay delay; Plate plate;
    Smoother masterSm;
    Lfo lfo1, lfo2;
    float vibPhase = 0.0f;
    double bpm = 120.0, ppqPos = 0.0;
    bool transportPlaying = false, panic = false;

    float modwheel = 0.0f, breath = 0.0f, expression = 1.0f, aftertouch = 0.0f, bend = 0.0f;
    float modwheelSm = 0.0f, aftertouchSm = 0.0f, bendSm = 0.0f;
    float colSm[7] {};           // smoothed colour knobs, in the order of kColSmooth
    bool sustainPedal = false, colIdle = true;
    uint32_t ageCounter = 0;
    float alternateFlip = 1.0f;
    float lastNotePitch = 60.0f;
    int noteStack[32] {};
    float velStack[32] {};
    int stackSize = 0;

    int heldCount() const noexcept
    {
        int c = 0;
        for (auto& v : voices) c += (v.active && v.gate) ? 1 : 0;
        return c;
    }

    void removeFromStack (int note) noexcept
    {
        int w = 0;
        for (int i = 0; i < stackSize; ++i)
            if (noteStack[i] != note) { noteStack[w] = noteStack[i]; velStack[w] = velStack[i]; ++w; }
        stackSize = w;
    }

    // the few values note-on needs right away (glide, unison, LFO restart)
    void decodeVoiceSettings() noexcept
    {
        sh.glideTime = map::glideTime (params[P_GLIDE]);
        sh.glideMode = (int) params[P_GLIDE_MODE];
        sh.l1restart = (int) params[P_L1_RESTART];
        sh.l2restart = (int) params[P_L2_RESTART];
        sh.oscReset = params[P_OSC_RESET] >= 0.5f;
    }

    void polyNoteOn (int note, float vel) noexcept
    {
        const int uni = std::min ((int) clampf (params[P_UNISON], 1.0f, 8.0f), voiceLimit);
        const int maxNotes = std::max (1, std::min ((int) params[P_VOICES], voiceLimit / uni));
        const bool othersHeld = heldCount() > 0;
        const bool glide = sh.glideTime > 0.0f && (sh.glideMode == 0 || othersHeld);

        // same note still sounding: reuse its voices
        int reuse[8], nReuse = 0;
        for (int i = 0; i < voiceLimit && nReuse < uni; ++i)
            if (voices[i].active && voices[i].note == note) reuse[nReuse++] = i;

        // limit the number of distinct sounding notes
        if (nReuse == 0)
        {
            int notes = distinctGatedNotes();
            while (notes >= maxNotes)
            {
                // steal the oldest gated note
                uint32_t oldest = 0xFFFFFFFFu; int oldestNote = -1;
                for (auto& v : voices)
                    if (v.active && v.gate && v.age < oldest) { oldest = v.age; oldestNote = v.note; }
                if (oldestNote < 0) break;
                for (auto& v : voices) if (v.active && v.gate && v.note == oldestNote) v.release();
                --notes;
            }
        }

        const uint32_t myAge = ++ageCounter;
        for (int u = 0; u < uni; ++u)
        {
            int idx = u < nReuse ? reuse[u] : pickVoice (myAge);
            if (idx < 0) break;
            Voice& v = voices[idx];
            const float from = v.everPlayed ? v.pitch : lastNotePitch;
            if (! v.active) v.pitch = from;
            v.start (note, vel, u, uni, true, glide, sh, from, alternateFlip);
            v.age = myAge;
        }
        lastNotePitch = (float) note;
    }

    int distinctGatedNotes() const noexcept
    {
        int seen[kMaxVoices]; int count = 0;
        for (auto& v : voices)
        {
            if (! (v.active && v.gate)) continue;
            bool dup = false;
            for (int i = 0; i < count; ++i) if (seen[i] == v.note) { dup = true; break; }
            if (! dup) seen[count++] = v.note;
        }
        return count;
    }

    // free voice (longest idle first), else oldest releasing, else oldest overall
    int pickVoice (uint32_t currentAge) noexcept
    {
        int best = -1; uint32_t bestAge = 0xFFFFFFFFu;
        for (int i = 0; i < voiceLimit; ++i)
            if (! voices[i].active && voices[i].age < bestAge) { bestAge = voices[i].age; best = i; }
        if (best >= 0) return best;
        float quietest = 1e9f;
        for (int i = 0; i < voiceLimit; ++i)
            if (! voices[i].gate && voices[i].age != currentAge && voices[i].env1.value < quietest)
            { quietest = voices[i].env1.value; best = i; }
        if (best >= 0) return best;
        bestAge = 0xFFFFFFFFu;
        for (int i = 0; i < voiceLimit; ++i)
            if (voices[i].age != currentAge && voices[i].age < bestAge) { bestAge = voices[i].age; best = i; }
        return best;
    }

    void monoNoteOn (int note, float vel, bool legato) noexcept
    {
        const int uni = std::min ((int) clampf (params[P_UNISON], 1.0f, 8.0f), voiceLimit);
        const bool othersHeld = stackSize > 0;
        removeFromStack (note);
        if (stackSize < 32) { noteStack[stackSize] = note; velStack[stackSize] = vel; ++stackSize; }
        const bool glide = sh.glideTime > 0.0f && (sh.glideMode == 0 || othersHeld);
        const bool retrig = ! (legato && othersHeld);

        // the mono group lives in voices [0, uni); anything else is released
        for (int i = uni; i < kMaxVoices; ++i) if (voices[i].active && voices[i].gate) voices[i].release();
        const uint32_t myAge = ++ageCounter;
        for (int u = 0; u < uni; ++u)
        {
            Voice& v = voices[u];
            const float from = v.everPlayed ? v.pitch : lastNotePitch;
            v.start (note, vel, u, uni, retrig || ! v.gate, glide, sh, from, alternateFlip);
            v.age = myAge;
        }
        lastNotePitch = (float) note;
    }

    // ------------------------------------------------------------------ per control block
    void decodeShared (int m) noexcept
    {
        const float* p = params;
        const int q = (int) p[P_QUALITY];
        const int os = q == 0 ? 1 : (q == 2 ? 4 : 2);
        if (os != currentOs) { currentOs = os; downL.reset(); downR.reset(); }
        sh.oversample = os;
        sh.fsOS = fsBase * (float) os;
        sh.blockSeconds = (float) m / fsBase;

        auto ci = [&] (int idx, int count) { return (int) clampf (std::round (p[idx]), 0.0f, (float) (count - 1)); };

        sh.oscModel = ci (P_OSC_MODEL, 3);
        sh.vcfModel = ci (P_VCF_MODEL, VCF_COUNT);
        sh.ruOverload = p[P_RU_OVERLOAD] >= 0.5f; sh.ruScream = p[P_RU_SCREAM] >= 0.5f;
        sh.ruStarve = p[P_RU_STARVE]; sh.ruGrowl = p[P_RU_GROWL];
        sh.vcfMode = ci (P_VCF_MODE, 4);
        sh.morph = p[P_VCF_MORPH];

        sh.t1w = ci (P_T1_WAVE, 6); sh.t2w = ci (P_T2_WAVE, 6); sh.t3w = ci (P_T3_WAVE, 6);
        sh.t1oct = std::round (p[P_T1_OCT]); sh.t2oct = std::round (p[P_T2_OCT]); sh.t3oct = std::round (p[P_T3_OCT]);
        sh.t2tune = p[P_T2_TUNE]; sh.t3tune = p[P_T3_TUNE];
        sh.t3kt = p[P_T3_KEYTRACK] >= 0.5f; sh.tsync = p[P_T_SYNC] >= 0.5f;
        sh.tfm = p[P_T_FM]; sh.tv1 = p[P_T_VOL1]; sh.tv2 = p[P_T_VOL2]; sh.tv3 = p[P_T_VOL3];

        sh.d1s = p[P_D1_SHAPE]; sh.d2s = p[P_D2_SHAPE];
        sh.d1oct = std::round (p[P_D1_OCT]); sh.d2oct = std::round (p[P_D2_OCT]); sh.d2tune = p[P_D2_TUNE];
        sh.dsync = p[P_D_SYNC] >= 0.5f; sh.dxmod = p[P_D_XMOD]; sh.dring = p[P_D_RING]; sh.dmix = p[P_D_MIX];

        sh.csaw = p[P_C_SAW]; sh.cpulse = p[P_C_PULSE]; sh.cpw = p[P_C_PW]; sh.csub = p[P_C_SUB];
        sh.csubtype = ci (P_C_SUBTYPE, 3); sh.coct = std::round (p[P_C_OCT]);

        sh.noise = p[P_NOISE]; sh.noiseType = ci (P_NOISE_TYPE, 3); sh.feedback = p[P_FEEDBACK];
        sh.pmodSrc = ci (P_PMOD_SRC, SRC_COUNT); sh.pmodAmt = p[P_PMOD_AMT];
        sh.smodSrc = ci (P_SMOD_SRC, SRC_COUNT); sh.smodAmt = p[P_SMOD_AMT];

        sh.hpfV = p[P_HPF_CUT]; sh.hpfRes = p[P_HPF_RES];
        sh.vcfCut = p[P_VCF_CUT]; sh.vcfRes = p[P_VCF_RES]; sh.vcfEnv = p[P_VCF_ENV]; sh.vcfKbd = p[P_VCF_KBD];
        sh.vcfVel = p[P_VCF_VEL]; sh.vcfDrive = p[P_VCF_DRIVE]; sh.vcfFm = p[P_VCF_FM];
        sh.m1src = ci (P_VCF_M1_SRC, SRC_COUNT); sh.m1amt = p[P_VCF_M1_AMT];
        sh.m2src = ci (P_VCF_M2_SRC, SRC_COUNT); sh.m2amt = p[P_VCF_M2_AMT];

        sh.ampVel = p[P_AMP_VEL]; sh.ampPan = p[P_AMP_PAN];
        sh.ampModSrc = ci (P_AMP_MOD_SRC, SRC_COUNT); sh.ampModAmt = p[P_AMP_MOD_AMT];

        sh.e1a = p[P_E1_A]; sh.e1d = p[P_E1_D]; sh.e1s = p[P_E1_S]; sh.e1r = p[P_E1_R];
        sh.e1vel = p[P_E1_VEL]; sh.e1kbd = p[P_E1_KBD]; sh.e1m = ci (P_E1_MODEL, 3);
        sh.e2a = p[P_E2_A]; sh.e2d = p[P_E2_D]; sh.e2s = p[P_E2_S]; sh.e2r = p[P_E2_R];
        sh.e2vel = p[P_E2_VEL]; sh.e2kbd = p[P_E2_KBD]; sh.e2m = ci (P_E2_MODEL, 3);

        sh.l1wave = ci (P_L1_WAVE, 7); sh.l2wave = ci (P_L2_WAVE, 7);
        sh.l1restart = ci (P_L1_RESTART, 3); sh.l2restart = ci (P_L2_RESTART, 3);
        sh.l1phase = p[P_L1_PHASE]; sh.l2phase = p[P_L2_PHASE];
        sh.l1delay = map::lfoDelay (p[P_L1_DELAY]); sh.l2delay = map::lfoDelay (p[P_L2_DELAY]);
        const float beatHz = (float) (bpm / 60.0);
        sh.l1hz = p[P_L1_SYNC] >= 0.5f ? beatHz / kSyncQuarters[ci (P_L1_DIV, 18)] : map::lfoHz (p[P_L1_RATE]);
        sh.l2hz = p[P_L2_SYNC] >= 0.5f ? beatHz / kSyncQuarters[ci (P_L2_DIV, 18)] : map::lfoHz (p[P_L2_RATE]);

        bool osc3Src = sh.pmodSrc == SRC_OSC3 || sh.smodSrc == SRC_OSC3 || sh.m1src == SRC_OSC3
                    || sh.m2src == SRC_OSC3 || sh.ampModSrc == SRC_OSC3
                    || ((int) p[P_COL_MACHINE] > 0 && ci (P_COL_MOD_SRC, SRC_COUNT) == SRC_OSC3);
        for (int s = 0; s < kNumMatrixSlots; ++s)
        {
            sh.mxSrc[s] = ci (matrixParam (s, 0), SRC_COUNT);
            sh.mxVia[s] = ci (matrixParam (s, 1), SRC_COUNT);
            sh.mxDst[s] = ci (matrixParam (s, 2), DST_COUNT);
            sh.mxAmt[s] = p[matrixParam (s, 3)];
            if (sh.mxSrc[s] == SRC_OSC3 || sh.mxVia[s] == SRC_OSC3) osc3Src = true;
        }
        sh.usesOsc3Source = osc3Src;

        // controllers, lightly smoothed per block
        const float ck = 1.0f - std::exp (-sh.blockSeconds / 0.008f);
        modwheelSm += (modwheel - modwheelSm) * ck;
        aftertouchSm += (aftertouch - aftertouchSm) * ck;
        bendSm += (bend - bendSm) * ck;
        sh.modwheel = modwheelSm; sh.aftertouch = aftertouchSm; sh.breath = breath; sh.expression = expression;
        sh.bendNorm = bendSm;
        sh.bendSemis = bendSm >= 0.0f ? bendSm * p[P_BEND_UP] : bendSm * p[P_BEND_DOWN];

        sh.analog = p[P_ANALOG];
        sh.transpose = std::round (p[P_TRANSPOSE]);
        sh.fine = p[P_FINE];
        sh.glideTime = map::glideTime (p[P_GLIDE]);
        sh.glideMode = ci (P_GLIDE_MODE, 2);
        sh.uniDetuneCents = map::uniDetuneCents (p[P_UNI_DETUNE]);
        sh.uniSpread = p[P_UNI_SPREAD];
        sh.oscReset = p[P_OSC_RESET] >= 0.5f;
        sh.eco = eco;

        // oscillator colour: the knobs glide (they jump while nothing sounds, so a new preset starts exact)
        static constexpr int kColSmooth[7] = { P_COL_BITS, P_COL_RATE, P_COL_FILTER, P_COL_DRIVE, P_COL_AGE, P_COL_MIX, P_COL_LEVEL };
        const int machine = ci (P_COL_MACHINE, POLYZ_N (kColorMachine));
        if (machine == 0) sh.col.on = false;
        if (machine > 0 || colIdle)
        {
            const bool jump = colIdle || ! sh.col.on;
            for (int i = 0; i < 7; ++i) colSm[i] = jump ? p[kColSmooth[i]] : colSm[i] + (p[kColSmooth[i]] - colSm[i]) * ck;
            sh.col.set (machine, colSm[0], colSm[1], ci (P_COL_CLOCK, 3), colSm[2], ci (P_COL_DIST, 7),
                        colSm[3], colSm[4], colSm[5], color::levelDb (colSm[6]));
            for (int i = 0; i < 4; ++i) sh.col.route[i] = p[P_COL_O1 + i] >= 0.5f;
            sh.col.modSrc = ci (P_COL_MOD_SRC, SRC_COUNT);
            sh.col.modAmt = p[P_COL_MOD_AMT];
        }

        // global LFOs (Free / Single restart); tempo-locked to the song position while playing
        const bool lock1 = transportPlaying && p[P_L1_SYNC] >= 0.5f && sh.l1restart == 0;
        const bool lock2 = transportPlaying && p[P_L2_SYNC] >= 0.5f && sh.l2restart == 0;
        sh.lfo1Global = lock1 ? lfo1.setPhase ((float) std::fmod (ppqPos / kSyncQuarters[ci (P_L1_DIV, 18)], 1.0), sh.l1wave, sh.l1phase)
                              : lfo1.advance (sh.l1hz * sh.blockSeconds, sh.l1wave, sh.l1phase);
        sh.lfo2Global = lock2 ? lfo2.setPhase ((float) std::fmod (ppqPos / kSyncQuarters[ci (P_L2_DIV, 18)], 1.0), sh.l2wave, sh.l2phase)
                              : lfo2.advance (sh.l2hz * sh.blockSeconds, sh.l2wave, sh.l2phase);
        if (transportPlaying) ppqPos += (double) sh.blockSeconds * bpm / 60.0;

        vibPhase += map::vibHz (p[P_VIB_RATE]) * sh.blockSeconds;
        vibPhase -= std::floor (vibPhase);
        sh.vibValue = std::sin (kTwoPi * vibPhase);
        sh.vibDepth = p[P_VIBRATO] * modwheelSm * 0.6f;
    }

    void renderBlock (float* L, float* R, int m) noexcept
    {
        colIdle = activeVoiceCount() == 0;
        decodeShared (m);
        const int N = m * sh.oversample;
        std::fill (osL.begin(), osL.begin() + N, 0.0f);
        std::fill (osR.begin(), osR.begin() + N, 0.0f);
        for (auto& v : voices)
            if (v.active) v.render (osL.data(), osR.data(), m, sh);
        downL.process (osL.data(), L, m, sh.oversample);
        downR.process (osR.data(), R, m, sh.oversample);
    }

    void effects (float* L, float* R, int n) noexcept
    {
        const float* p = params;
        if (p[P_CHO_ON] >= 0.5f)
            chorus.process (L, R, n, (int) p[P_CHO_MODE], p[P_CHO_RATE], p[P_CHO_DEPTH], p[P_CHO_MIX]);
        if (p[P_PHA_ON] >= 0.5f)
            phaser.process (L, R, n, map::phaserHz (p[P_PHA_RATE]), p[P_PHA_DEPTH], p[P_PHA_FB], p[P_PHA_MIX]);
        if (p[P_DLY_ON] >= 0.5f)
        {
            const int div = (int) clampf (std::round (p[P_DLY_DIV]), 0.0f, 11.0f);
            const float t = p[P_DLY_SYNC] >= 0.5f ? (float) (60.0 / bpm) * kDelayQuarters[div]
                                                  : map::delayMs (p[P_DLY_TIME]) * 0.001f;
            delay.process (L, R, n, t, p[P_DLY_FB], p[P_DLY_TONE], p[P_DLY_PING] >= 0.5f, p[P_DLY_MIX]);
        }
        if (p[P_REV_ON] >= 0.5f)
            plate.process (L, R, n, p[P_REV_DECAY], p[P_REV_DAMP], map::predelayMs (p[P_REV_PRE]), p[P_REV_SIZE], p[P_REV_MIX]);
    }
};

} // namespace polyz
