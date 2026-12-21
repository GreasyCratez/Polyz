// Polyz — standalone MPC edition (Akai MPC Plugin SDK, VST2 ABI).
//
// This file is only the host glue. The sound engine is in ../engine (plain C++17, no framework):
//
//   MIDI (sample-accurate) -> polyz::Engine (voices: osc model -> oscillator colour -> HPF -> VCF -> VCA,
//   envelopes, LFOs, mod matrix) -> chorus -> phaser -> delay -> plate -> master
//
// Parameters are polyz::kParams in its order and with its id strings (permanent: projects store them):
// 0-157 are the engine's first 158, 158-172 the OSC page slots below, 173-188 the oscillator colour (1.4.0), which
// the engine's table holds at 158-173, 189-192 the Russian filter options (1.5.0; engine 174-177). hostOf() / engineOf() convert. Index 0 is the master volume, which is harmless for the MPC's start-up nudge.
// Value text comes from polyz::formatParam, so the MPC shows real Hz / ms / dB figures.
//
// OSC page (1.2.0): one page whose controls follow Osc Model. A tab's Q-Link map is fixed, so the page's 16 knobs
// are 15 MPC-only "slot" parameters appended after the engine's (plus Osc Model itself, slot 13). Each slot points at
// one engine parameter per model (kSlotIds) and is kept equal to it at the top of process(): the slot moved -> copy it
// into its parameter; the parameter moved (preset, state, another page) -> copy it into the slot; the model changed ->
// reload every slot. Each copy is reported to the MPC so its knobs follow (not in the 2 s after a load or reset).
//
// COLOR page (1.4.0): Bits, Sample Rate and Output Filter are trims around the chosen machine's own figures and show
// the resulting bits / kHz, so a machine change reports those three to the MPC to refresh their text.
//
// RUSSIAN FILTER section (1.5.1): its four controls only act on the Russian model, so moving one from the MPC (Q-Link,
// touch, automation) while another Filter Model is selected switches Filter Model to Russian and reports it. Only the
// host's own setParameter calls count (hostMoved, hooked in prepare()): a program pick or a project load
// writes its values another way and never changes the model. Turning a control to zero / off does not switch either.
//
// MPC-specific limits, applied here and not in the engine:
//   * Quality is always Draft (no oversampling) and the control rate is every 32 samples.
//   * The voice pool is capped (kVoiceCap, releasing voices included) so a 32-bit MPC stays
//     inside its CPU budget; the engine fits voices x unison into it.
//   * Eco mode: the ladder and cascade filters refresh their non-linear gains every second sample.
#include "mpc_plugin.h"
#include "gc_preset_report.h"   // the MPC's knobs follow a preset pick

#include "../engine/Engine.h"
#include "../engine/FactoryPresets.h"

#include <atomic>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace
{
// Voice pool per instance (voices x unison, releasing voices included). See README.md / CPU for
// the measurements behind these numbers (tools/bench.cpp).
#if defined(__arm__)
constexpr int kVoiceCap = 6;   // 32-bit MPCs (Cortex-A17 class): 6 since 1.6.1, check heavy patches on hardware
#elif defined(__aarch64__) && defined(__linux__)
constexpr int kVoiceCap = 6;   // 64-bit MPCs: more headroom, but A55-class cores are not fast
#else
constexpr int kVoiceCap = 8;   // computer test build (host_sim)
#endif

// Short names for the MPC screen (about 12 characters). Looked up by parameter id, so a
// parameter added to the engine later simply falls back to its full name.
struct ShortName { const char* id; const char* name; };
const ShortName kShortNames[] = {
    { "master", "Volume" }, { "voice_mode", "Voice Mode" }, { "voices", "Voices" }, { "unison", "Unison" },
    { "uni_detune", "Uni Detune" }, { "uni_spread", "Uni Spread" }, { "glide", "Glide" }, { "glide_mode", "Glide Mode" },
    { "bend_up", "Bend Up" }, { "bend_down", "Bend Down" }, { "transpose", "Transpose" }, { "fine", "Fine Tune" },
    { "analog", "Analog" }, { "quality", "Quality" }, { "vibrato", "Vibrato" }, { "vib_rate", "Vib Rate" },
    { "osc_model", "Osc Model" },
    { "t1_wave", "Osc1 Wave" }, { "t1_oct", "Osc1 Range" }, { "t2_wave", "Osc2 Wave" }, { "t2_oct", "Osc2 Range" },
    { "t2_tune", "Osc2 Tune" }, { "t3_wave", "Osc3 Wave" }, { "t3_oct", "Osc3 Range" }, { "t3_tune", "Osc3 Tune" },
    { "t3_keytrack", "Osc3 KeyTrk" }, { "t_sync", "Sync 2>1" }, { "t_fm", "FM 3>1" },
    { "t_vol1", "Osc1 Level" }, { "t_vol2", "Osc2 Level" }, { "t_vol3", "Osc3 Level" },
    { "d1_shape", "Duo1 Shape" }, { "d2_shape", "Duo2 Shape" }, { "d1_oct", "Duo1 Range" }, { "d2_oct", "Duo2 Range" },
    { "d2_tune", "Duo2 Tune" }, { "d_sync", "Duo Sync" }, { "d_xmod", "Duo X-Mod" }, { "d_ring", "Duo Ring" },
    { "d_mix", "Duo Mix" },
    { "c_saw", "DCO Saw" }, { "c_pulse", "DCO Pulse" }, { "c_pw", "DCO PW" }, { "c_sub", "DCO Sub" },
    { "c_subtype", "DCO SubType" }, { "c_oct", "DCO Range" },
    { "noise", "Noise" }, { "noise_type", "Noise Color" }, { "feedback", "Feedback" },
    { "pmod_src", "PitchMod Src" }, { "pmod_amt", "PitchMod Amt" }, { "smod_src", "ShapeMod Src" }, { "smod_amt", "ShapeMod Amt" },
    { "hpf_cut", "HPF Cutoff" }, { "hpf_res", "HPF Peak" },
    { "vcf_model", "Filter Model" }, { "vcf_mode", "Filter Mode" }, { "vcf_morph", "Filt Morph" }, { "vcf_cut", "Cutoff" },
    { "vcf_res", "Resonance" }, { "vcf_env", "Env2>Cutoff" }, { "vcf_kbd", "Key Track" }, { "vcf_vel", "Vel>Cutoff" },
    { "vcf_drive", "Drive" }, { "vcf_fm", "Filter FM" }, { "vcf_m1_src", "FiltMod1 Src" }, { "vcf_m1_amt", "FiltMod1 Amt" },
    { "vcf_m2_src", "FiltMod2 Src" }, { "vcf_m2_amt", "FiltMod2 Amt" },
    { "amp_vel", "Amp Velocity" }, { "amp_pan", "Pan" }, { "amp_mod_src", "AmpMod Src" }, { "amp_mod_amt", "AmpMod Amt" },
    { "e1_a", "Env1 Attack" }, { "e1_d", "Env1 Decay" }, { "e1_s", "Env1 Sustain" }, { "e1_r", "Env1 Release" },
    { "e1_vel", "Env1 Vel" }, { "e1_kbd", "Env1 KeyFol" }, { "e1_model", "Env1 Model" },
    { "e2_a", "Env2 Attack" }, { "e2_d", "Env2 Decay" }, { "e2_s", "Env2 Sustain" }, { "e2_r", "Env2 Release" },
    { "e2_vel", "Env2 Vel" }, { "e2_kbd", "Env2 KeyFol" }, { "e2_model", "Env2 Model" },
    { "l1_wave", "LFO1 Wave" }, { "l1_rate", "LFO1 Rate" }, { "l1_sync", "LFO1 Sync" }, { "l1_div", "LFO1 Div" },
    { "l1_restart", "LFO1 Restart" }, { "l1_phase", "LFO1 Phase" }, { "l1_delay", "LFO1 Delay" },
    { "l2_wave", "LFO2 Wave" }, { "l2_rate", "LFO2 Rate" }, { "l2_sync", "LFO2 Sync" }, { "l2_div", "LFO2 Div" },
    { "l2_restart", "LFO2 Restart" }, { "l2_phase", "LFO2 Phase" }, { "l2_delay", "LFO2 Delay" },
    { "mx1_src", "M1 Source" }, { "mx1_via", "M1 Via" }, { "mx1_dst", "M1 Dest" }, { "mx1_amt", "M1 Amount" },
    { "mx2_src", "M2 Source" }, { "mx2_via", "M2 Via" }, { "mx2_dst", "M2 Dest" }, { "mx2_amt", "M2 Amount" },
    { "mx3_src", "M3 Source" }, { "mx3_via", "M3 Via" }, { "mx3_dst", "M3 Dest" }, { "mx3_amt", "M3 Amount" },
    { "mx4_src", "M4 Source" }, { "mx4_via", "M4 Via" }, { "mx4_dst", "M4 Dest" }, { "mx4_amt", "M4 Amount" },
    { "mx5_src", "M5 Source" }, { "mx5_via", "M5 Via" }, { "mx5_dst", "M5 Dest" }, { "mx5_amt", "M5 Amount" },
    { "mx6_src", "M6 Source" }, { "mx6_via", "M6 Via" }, { "mx6_dst", "M6 Dest" }, { "mx6_amt", "M6 Amount" },
    { "mx7_src", "M7 Source" }, { "mx7_via", "M7 Via" }, { "mx7_dst", "M7 Dest" }, { "mx7_amt", "M7 Amount" },
    { "mx8_src", "M8 Source" }, { "mx8_via", "M8 Via" }, { "mx8_dst", "M8 Dest" }, { "mx8_amt", "M8 Amount" },
    { "cho_on", "Chorus" }, { "cho_mode", "Chorus Mode" }, { "cho_rate", "Chorus Rate" }, { "cho_depth", "Chorus Depth" },
    { "cho_mix", "Chorus Mix" },
    { "pha_on", "Phaser" }, { "pha_rate", "Phaser Rate" }, { "pha_depth", "Phaser Depth" }, { "pha_fb", "Phaser Fdbk" },
    { "pha_mix", "Phaser Mix" },
    { "dly_on", "Delay" }, { "dly_time", "Delay Time" }, { "dly_sync", "Delay Sync" }, { "dly_div", "Delay Div" },
    { "dly_fb", "Delay Fdbk" }, { "dly_tone", "Delay Tone" }, { "dly_ping", "Delay Ping" }, { "dly_mix", "Delay Mix" },
    { "rev_on", "Plate" }, { "rev_decay", "Plate Decay" }, { "rev_damp", "Plate Damp" }, { "rev_pre", "Plate PreDly" },
    { "rev_size", "Plate Size" }, { "rev_mix", "Plate Mix" },
    { "osc_reset", "Osc Reset" },
    { "col_machine", "Color Machine" }, { "col_mix", "Color Amount" }, { "col_msrc", "ColorMod Src" }, { "col_mamt", "ColorMod Amt" },
    { "col_bits", "Color Bits" }, { "col_rate", "Color Rate" }, { "col_clock", "Color Clock" }, { "col_filter", "Color Filter" },
    { "col_dist", "Color Dist" }, { "col_drive", "Color Drive" }, { "col_age", "Color Age" }, { "col_level", "Color Level" },
    { "col_o1", "Color Osc1" }, { "col_o2", "Color Osc2" }, { "col_o3", "Color Osc3" }, { "col_noise", "Color Noise" },
    { "ru_overload", "RU Overload" }, { "ru_scream", "RU Scream" }, { "ru_starve", "RU Starve" }, { "ru_growl", "RU Growl" },
};

// OSC page slots: bank 1..4 x knob 1..4, the engine parameter each slot drives for Trio VCO, Duo VCO and DCO.
// Slot 13 (index 12) is Osc Model itself in every model. Permanent once projects use it: append, never reorder.
constexpr int kSlots = 16, kModelSlot = 12, kNumProxies = kSlots - 1;
const char* const kSlotIds[3][kSlots] = {
    { "t1_wave", "t1_oct", "t_sync", "t_vol1",   "t2_wave", "t2_oct", "t2_tune", "t_vol2",
      "t3_wave", "t3_oct", "t3_tune", "t_vol3",  "osc_model", "t_fm", "t3_keytrack", "noise" },
    { "d1_shape", "d1_oct", "d_xmod", "d_sync",  "d2_shape", "d2_oct", "d2_tune", "d_ring",
      "d_mix", "noise", "noise_type", "feedback", "osc_model", "smod_src", "smod_amt", "osc_reset" },
    { "c_saw", "c_pulse", "c_pw", "c_sub",       "c_subtype", "c_oct", "noise", "noise_type",
      "smod_src", "smod_amt", "pmod_src", "pmod_amt", "osc_model", "feedback", "vcf_drive", "analog" },
};
const char* const kProxyIds[kNumProxies] = {
    "osc_s11", "osc_s12", "osc_s13", "osc_s14", "osc_s21", "osc_s22", "osc_s23", "osc_s24",
    "osc_s31", "osc_s32", "osc_s33", "osc_s34", "osc_s42", "osc_s43", "osc_s44" };
const char* const kProxyNames[kNumProxies] = {
    "Osc 1.1", "Osc 1.2", "Osc 1.3", "Osc 1.4", "Osc 2.1", "Osc 2.2", "Osc 2.3", "Osc 2.4",
    "Osc 3.1", "Osc 3.2", "Osc 3.3", "Osc 3.4", "Osc 4.2", "Osc 4.3", "Osc 4.4" };

// The engine's parameters 0..kFirstBlock-1 have the same index on the MPC; the later ones come after the slots.
constexpr int kFirstBlock = polyz::P_OSC_RESET + 1;
constexpr int hostOf (int engineIndex) { return engineIndex < kFirstBlock ? engineIndex : engineIndex + kNumProxies; }
constexpr int engineOf (int hostIndex)   // -1 for a slot
{
    return hostIndex < kFirstBlock ? hostIndex : (hostIndex < kFirstBlock + kNumProxies ? -1 : hostIndex - kNumProxies);
}

int paramIndexOf (const char* id)   // for the slots' targets, which are all in the first block
{
    for (int i = 0; i < polyz::P_COUNT; ++i)
        if (std::strcmp (polyz::kParams[i].id, id) == 0) return i;
    return -1;
}

const char* shortNameFor (const polyz::ParamDef& d)
{
    for (const auto& s : kShortNames)
        if (std::strcmp (s.id, d.id) == 0) return s.name;
    return d.name;
}
} // namespace

class PolyzMpc : public mpc::Plugin
{
public:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Polyz";
        i.vendor = "GreasyCratez";
        i.uniqueId = MPC_FOURCC ('G', 'c', 'P', 'm');   // == "uid" in plugin.json
        i.version = 16020;
        i.isInstrument = true;
        i.numInputs = 0;
        i.numOutputs = 2;
        i.tailSamples = 44100 * 8;   // plate / delay tails
        return i;
    }

    PolyzMpc() : mpc::Plugin (makeInfo())
    {
        using namespace polyz;
        auto addEngineParam = [this] (int i)
        {
            const ParamDef& d = kParams[i];
            const char* name = shortNameFor (d);
            switch (d.kind)
            {
                case K_CHOICE:
                {
                    std::vector<std::string> items;
                    for (int c = 0; c < d.numChoices; ++c) items.emplace_back (d.choices[c]);
                    addParam (mpc::choiceParam (d.id, name, std::move (items), (int) d.def));
                    break;
                }
                case K_TOGGLE: addParam (mpc::boolParam (d.id, name, d.def >= 0.5f)); break;
                case K_INT:    addParam (mpc::intParam (d.id, name, (int) d.min, (int) d.max, (int) d.def)); break;
                case K_KNOB:
                case K_BIPOLAR:
                default:       addParam (mpc::floatParam (d.id, name, d.min, d.max, d.def, "", 3)); break;
            }
        };
        for (int i = 0; i < kFirstBlock; ++i) addEngineParam (i);
        // OSC page slots (see the top of this file), appended after the engine's parameters
        modelParam = paramIndexOf ("osc_model");
        for (int m = 0; m < 3; ++m)
            for (int s = 0; s < kSlots; ++s)
            {
                const int t = paramIndexOf (kSlotIds[m][s]);
                slotTarget[m][s] = t >= 0 ? t : modelParam;
                if (t < 0) mpc::log ("Polyz: no parameter '%s' for an OSC slot", kSlotIds[m][s]);
            }
        for (int s = 0, k = 0; s < kSlots; ++s)
        {
            if (s == kModelSlot) { proxyOf[s] = -1; continue; }
            const int t = slotTarget[0][s];
            proxyOf[s] = addParam (mpc::floatParam (kProxyIds[k], kProxyNames[k], 0.0f, 1.0f, param (t).toNormalised (kParams[t].def), "", 3));
            ++k;
        }
        for (int i = kFirstBlock; i < P_COUNT; ++i) addEngineParam (i);   // oscillator colour, Russian filter options
        if (numParams() != P_COUNT + kNumProxies)
            mpc::log ("Polyz: parameter count mismatch (%d vs %d)", numParams(), (int) P_COUNT + kNumProxies);

        // every factory preset, as built-in programs
        for (int p = 0; p < kNumFactoryPresets; ++p)
        {
            const FactoryPreset& fp = kFactoryPresets[p];
            std::vector<float> v ((size_t) numParams());
            for (int i = 0; i < P_COUNT; ++i) v[(size_t) hostOf (i)] = kParams[i].def;
            for (int k = 0; k < fp.count; ++k)
                if (fp.values[k].param >= 0 && fp.values[k].param < P_COUNT)
                    v[(size_t) hostOf (fp.values[k].param)] = fp.values[k].value;
            // the OSC slots start equal to the parameters of the preset's own model
            const int model = mpc::clamp ((int) std::lround (v[(size_t) modelParam]), 0, 2);
            for (int s = 0; s < kSlots; ++s)
                if (proxyOf[s] >= 0)
                {
                    const int t = slotTarget[model][s];
                    v[(size_t) proxyOf[s]] = param (t).toNormalised (v[(size_t) t]);
                }
            addProgram (fp.name, std::move (v));
        }
    }

    void prepare (double sampleRate, int maxBlockSize) override
    {
        if (effect_ != nullptr) effect_->setParameter = &hostSetParameter;   // for the Russian filter section
        engine.prepare (sampleRate, maxBlockSize > 0 ? maxBlockSize : 512, 32);
        engine.setVoiceLimit (kVoiceCap);
        engine.setEcoMode (true);
        pushParams();
    }

    void reset() override
    {
        engine.reset();
        quietSamples.store ((int) (2.0 * (sampleRate() > 0.0 ? sampleRate() : 44100.0)), std::memory_order_relaxed);
    }

    bool formatValue (int index, float plainValue, std::string& out) override
    {
        const int ei = engineOf (index);
        if (ei < 0)
        {
            // an OSC slot shows the value of the parameter it drives in the current model
            for (int s = 0; s < kSlots; ++s)
                if (proxyOf[s] == index)
                {
                    const int model = mpc::clamp (getInt (modelParam), 0, 2);
                    const int t = slotTarget[model][s];
                    char buf[64];
                    polyz::formatParam (t, param (t).toPlain (plainValue), buf, (int) sizeof (buf));
                    out = buf;
                    return true;
                }
            return false;
        }
        if (index < 0 || ei >= polyz::P_COUNT) return false;
        char buf[64];
        if (! polyz::formatColorTrim (ei, plainValue, getInt (hostOf (polyz::P_COL_MACHINE)), buf, (int) sizeof (buf)))
            polyz::formatParam (ei, plainValue, buf, (int) sizeof (buf));
        out = buf;
        return true;
    }

    void process (mpc::ProcessContext& ctx) override
    {
        engageRussian();
        syncSlots (ctx.numFrames);
        pushParams();
        if (ctx.transport.valid)
            engine.setTransport (ctx.transport.tempoValid ? ctx.transport.bpm : 120.0, ctx.transport.playing,
                                 ctx.transport.ppqValid ? ctx.transport.ppqPos : 0.0);

        float* L = ctx.outputs[0];
        float* R = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
        const int n = ctx.numFrames;
        int pos = 0;
        for (int e = 0; e < ctx.numMidiEvents; ++e)
        {
            const mpc::MidiEvent& ev = ctx.midi[e];
            const int when = mpc::clamp (ev.sampleOffset, 0, n);
            if (when > pos) { render (L, R, pos, when); pos = when; }
            handleMidi (ev);
        }
        if (pos < n) render (L, R, pos, n);
    }

    // The SDK's setParameter, after a look at what the host moves.
    static void hostSetParameter (AEffect* e, VstInt32 index, float value)
    {
        if (e != nullptr && e->object != nullptr)
            static_cast<PolyzMpc*> (static_cast<mpc::Plugin*> (e->object))->hostMoved ((int) index, value);
        mpc::detail::setParameter (e, index, value);
    }

    // The host is about to write a parameter (any thread). Notes a real move of a Russian filter option.
    void hostMoved (int index, float norm)
    {
        if (index < hostOf (polyz::P_RU_OVERLOAD) || index > hostOf (polyz::P_RU_GROWL)) return;
        if (norm > 0.0f && norm != getNormalised (index)) russianMoved.store (true, std::memory_order_release);
    }

private:
    polyz::Engine engine;
    std::atomic<bool> russianMoved { false };    // hostMoved() -> engageRussian()

    // OSC page slots (audio thread only, apart from quietSamples)
    int modelParam = 0;
    int slotTarget[3][kSlots] {};
    int proxyOf[kSlots] {};
    float lastSlot[kSlots] {}, lastTarget[kSlots] {};
    int lastModel = -1;
    uint32_t pendingReport = 0;                  // bit s = slot s waits for a report
    int pendingTargets[kSlots] {};               // engine parameter waiting for a report, 0 = none (0 is Volume, never a slot)
    int lastMachine = -1;
    bool pendingColor = false;                   // the colour machine changed: its three trims show new figures
    std::atomic<int> quietSamples { 88200 };     // no reports while a project loads (as gc_preset_report.h)

    void report (int s, bool slotSide)
    {
        if (slotSide) pendingReport |= 1u << s;
        else pendingTargets[s] = slotTarget[mpc::clamp (lastModel, 0, 2)][s];
    }

    // A Russian filter option was moved while another model is selected: select the Russian model.
    void engageRussian()
    {
        if (! russianMoved.exchange (false, std::memory_order_acq_rel)) return;
        if (quietSamples.load (std::memory_order_relaxed) > 0) return;   // a project or preset is loading
        const int model = hostOf (polyz::P_VCF_MODEL);
        if (getInt (model) == polyz::VCF_RUSSIAN) return;
        set (model, (float) polyz::VCF_RUSSIAN);
        notifyHostParameterChanged (model);      // the Model box follows
    }

    // Keeps the 15 OSC slots equal to the parameters they drive. Cheap: 15 compares a block.
    void syncSlots (int frames)
    {
        const int model = mpc::clamp (getInt (modelParam), 0, 2);
        const bool modelChanged = model != lastModel;
        lastModel = model;
        for (int s = 0; s < kSlots; ++s)
        {
            const int p = proxyOf[s];
            if (p < 0) continue;
            const int t = slotTarget[model][s];
            const float pv = getNormalised (p), tv = getNormalised (t);
            if (modelChanged)
            {
                if (pv != tv) { setNormalised (p, tv); report (s, true); }
            }
            else if (pv != lastSlot[s])
            {
                // the slot moved (Q-Link, touch, automation): drive the parameter
                if (param (t).toPlain (pv) != param (t).toPlain (tv) || param (t).kind == mpc::Param::Kind::Float)
                {
                    if (pv != tv) { setNormalised (t, pv); report (s, false); }
                }
            }
            else if (tv != lastTarget[s])
            {
                // the parameter moved (preset, state, another page): follow it
                if (pv != tv) { setNormalised (p, tv); report (s, true); }
            }
            lastSlot[s] = getNormalised (p);
            lastTarget[s] = getNormalised (t);
        }

        const int machine = getInt (hostOf (polyz::P_COL_MACHINE));
        if (machine != lastMachine) { pendingColor = lastMachine >= 0; lastMachine = machine; }

        int quiet = quietSamples.load (std::memory_order_relaxed);
        if (quiet > 0)
        {
            quietSamples.store (quiet - frames, std::memory_order_relaxed);
            return;   // keep the reports for later
        }
        if (pendingColor)
        {
            pendingColor = false;
            for (int i : { polyz::P_COL_BITS, polyz::P_COL_RATE, polyz::P_COL_FILTER }) notifyHostParameterChanged (hostOf (i));
        }
        if (pendingReport == 0)
        {
            bool any = false;
            for (int s = 0; s < kSlots; ++s) any |= pendingTargets[s] > 0;
            if (! any) return;
        }
        for (int s = 0; s < kSlots; ++s)
        {
            if (pendingReport & (1u << s)) notifyHostParameterChanged (proxyOf[s]);
            if (pendingTargets[s] > 0) notifyHostParameterChanged (pendingTargets[s]);
            pendingTargets[s] = 0;
        }
        pendingReport = 0;
    }

    void render (float* L, float* R, int from, int to)
    {
        if (L == R)
        {
            // mono output: render into a small stack buffer and fold
            float tmp[256];
            for (int i = from; i < to; i += 256)
            {
                const int m = std::min (256, to - i);
                engine.process (L + i, tmp, m);
                for (int k = 0; k < m; ++k) L[i + k] = 0.5f * (L[i + k] + tmp[k]);
            }
            return;
        }
        engine.process (L + from, R + from, to - from);
    }

    void handleMidi (const mpc::MidiEvent& ev)
    {
        if (ev.isNoteOn()) engine.noteOn (ev.note(), (float) ev.velocity() / 127.0f);
        else if (ev.isNoteOff()) engine.noteOff (ev.note());
        else if (ev.isController()) engine.controller (ev.controller(), ev.controllerValue());
        else if (ev.isPitchBend()) engine.pitchBend (ev.pitchBend() + 8192);
        else if (ev.isAftertouch()) engine.channelPressure ((float) ev.data[1] / 127.0f);
        else if (ev.status() == 0xA0) engine.polyPressure (ev.data[1], (float) ev.data[2] / 127.0f);
    }

    // Copies every parameter into the engine; Quality is forced to Draft on the MPC.
    void pushParams()
    {
        for (int i = 0; i < polyz::P_COUNT; ++i) engine.setParam (i, get (hostOf (i)));
        engine.setParam (polyz::P_QUALITY, 0.0f);   // Draft: no oversampling
    }
};

GC_PLUGIN_ENTRY(PolyzMpc)
