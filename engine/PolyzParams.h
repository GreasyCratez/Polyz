// Polyz — the parameter table.
//
// One table drives the plugin and the preset bank.
// Values are stored in "plain" units: most knobs are 0..1 (mapped to Hz / seconds / dB by the
// functions in namespace map below), bipolar knobs are -1..1, tunings are semitones, switches and
// lists are integers.
//
// THE ORDER AND THE id STRINGS ARE PERMANENT once anyone has saved a project: add new parameters
// at the end only.
#pragma once

#include "PolyzMath.h"
#include <cstdio>

namespace polyz
{
enum ParamKind { K_KNOB, K_BIPOLAR, K_INT, K_CHOICE, K_TOGGLE };

enum Disp
{
    D_PCT, D_BIPCT, D_CUTOFF, D_HPF, D_ENVTIME, D_LFORATE, D_GLIDE, D_MASTER, D_SEMIS, D_OCTAVE,
    D_INT, D_CHOICE, D_TOGGLE, D_PAN, D_DLYMS, D_LFODELAY, D_DRIVE, D_UNIDETUNE, D_CENTS,
    D_VIBRATE, D_PREDELAY, D_CHORATE, D_PHASERATE, D_KEYTRACK, D_MOD,
    D_COLBITS, D_COLRATE, D_COLFILTER, D_COLLEVEL
};

// ---------------------------------------------------------------- choice lists
inline const char* const kVoiceModes[]  = { "Poly", "Mono", "Legato" };
inline const char* const kGlideModes[]  = { "Always", "Legato" };
inline const char* const kQuality[]     = { "Draft", "Fine", "Ultra" };
inline const char* const kOscModels[]   = { "Trio VCO", "Duo VCO", "DCO" };
inline const char* const kTrioWaves[]   = { "Triangle", "Tri-Saw", "Saw", "Square", "Wide Pulse", "Narrow Pulse" };
inline const char* const kNoiseTypes[]  = { "White", "Pink", "Red" };
inline const char* const kSubTypes[]    = { "-1 Oct Square", "-2 Oct Square", "-1 Oct Pulse" };
inline const char* const kVcfModels[]   = { "Ladder", "Cascade", "State Variable", "Sallen-Key", "Russian" };
inline const char* const kVcfModes[]    = { "Low 1", "Low 2", "Band", "High" };
inline const char* const kEnvModels[]   = { "Analog", "Digital", "ADS" };
inline const char* const kLfoWaves[]    = { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "S&H", "Smooth Rnd" };
inline const char* const kLfoRestart[]  = { "Free", "Key", "Single" };
inline const char* const kSyncDivs[]    = { "8/1", "4/1", "2/1", "1/1", "1/2D", "1/2", "1/2T", "1/4D", "1/4",
                                            "1/4T", "1/8D", "1/8", "1/8T", "1/16D", "1/16", "1/16T", "1/32", "1/64" };
inline const float       kSyncQuarters[] = { 32.f, 16.f, 8.f, 4.f, 3.f, 2.f, 4.f / 3.f, 1.5f, 1.f,
                                            2.f / 3.f, 0.75f, 0.5f, 1.f / 3.f, 0.375f, 0.25f, 1.f / 6.f, 0.125f, 0.0625f };
inline const char* const kDelayDivs[]   = { "1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D", "1/2", "1/1" };
inline const float       kDelayQuarters[] = { 0.125f, 1.f / 6.f, 0.25f, 0.375f, 1.f / 3.f, 0.5f, 0.75f, 2.f / 3.f, 1.f, 1.5f, 2.f, 4.f };
inline const char* const kChorusModes[] = { "I", "II", "I+II", "Wide" };
inline const char* const kColorMachines[] = { "Off", "Custom", "Valve 58", "Modular 70", "Tape Keys 72", "Skylight 79", "Wavescan 82", "Glass 83", "Arcade 83", "Desert 84", "Compand 84", "Toy 85", "Rack 86", "Dozen 87", "Linear 87", "Sixty 88", "Handheld 89" };
inline const char* const kColorClocks[] = { "Machine", "Fixed", "Key Track" };
inline const char* const kColorDists[]  = { "Machine", "Tube", "Tape", "Transistor", "Diode", "Hard Clip", "Wavefold" };

enum ModSource
{
    SRC_OFF, SRC_ENV1, SRC_ENV2, SRC_LFO1, SRC_LFO2, SRC_VELOCITY, SRC_MODWHEEL, SRC_AFTERTOUCH,
    SRC_PITCHBEND, SRC_KEY, SRC_GATE, SRC_RANDOM, SRC_OSC3, SRC_BREATH, SRC_EXPRESSION,
    SRC_ALTERNATE, SRC_UNISON, SRC_VIBRATO, SRC_COUNT
};
inline const char* const kModSources[] = { "Off", "Env 1", "Env 2", "LFO 1", "LFO 2", "Velocity", "Mod Wheel",
                                           "Aftertouch", "Pitch Bend", "Key", "Gate", "Random", "Osc 3", "Breath",
                                           "Expression", "Alternate", "Unison", "Vibrato" };

enum ModDest
{
    DST_OFF, DST_PITCH, DST_O1_PITCH, DST_O2_PITCH, DST_O3_PITCH, DST_O1_SHAPE, DST_O2_SHAPE, DST_O3_SHAPE,
    DST_O1_LEVEL, DST_O2_LEVEL, DST_O3_LEVEL, DST_NOISE, DST_XMOD, DST_CUTOFF, DST_RES, DST_HPF, DST_DRIVE,
    DST_FEEDBACK, DST_AMP, DST_PAN, DST_LFO1_RATE, DST_LFO2_RATE, DST_ENV1_SPEED, DST_ENV2_SPEED, DST_VIBRATO,
    DST_COUNT
};
inline const char* const kModDests[] = { "Off", "Pitch", "Osc 1 Pitch", "Osc 2 Pitch", "Osc 3 Pitch", "Osc 1 Shape",
                                         "Osc 2 Shape", "Osc 3 Shape", "Osc 1 Level", "Osc 2 Level", "Osc 3 Level",
                                         "Noise Level", "Cross Mod", "Cutoff", "Resonance", "HPF Cutoff",
                                         "Filter Drive", "Feedback", "Amp Level", "Pan", "LFO 1 Rate", "LFO 2 Rate",
                                         "Env 1 Speed", "Env 2 Speed", "Vibrato Depth" };

#define POLYZ_N(arr) (int) (sizeof (arr) / sizeof (arr[0]))

// ---------------------------------------------------------------- parameter indices
enum ParamIndex
{
    // global / voice
    P_MASTER, P_VOICE_MODE, P_VOICES, P_UNISON, P_UNI_DETUNE, P_UNI_SPREAD, P_GLIDE, P_GLIDE_MODE,
    P_BEND_UP, P_BEND_DOWN, P_TRANSPOSE, P_FINE, P_ANALOG, P_QUALITY, P_VIBRATO, P_VIB_RATE,
    // oscillators
    P_OSC_MODEL,
    P_T1_WAVE, P_T1_OCT, P_T2_WAVE, P_T2_OCT, P_T2_TUNE, P_T3_WAVE, P_T3_OCT, P_T3_TUNE, P_T3_KEYTRACK,
    P_T_SYNC, P_T_FM, P_T_VOL1, P_T_VOL2, P_T_VOL3,
    P_D1_SHAPE, P_D2_SHAPE, P_D1_OCT, P_D2_OCT, P_D2_TUNE, P_D_SYNC, P_D_XMOD, P_D_RING, P_D_MIX,
    P_C_SAW, P_C_PULSE, P_C_PW, P_C_SUB, P_C_SUBTYPE, P_C_OCT,
    P_NOISE, P_NOISE_TYPE, P_FEEDBACK,
    P_PMOD_SRC, P_PMOD_AMT, P_SMOD_SRC, P_SMOD_AMT,
    // filters
    P_HPF_CUT, P_HPF_RES,
    P_VCF_MODEL, P_VCF_MODE, P_VCF_MORPH, P_VCF_CUT, P_VCF_RES, P_VCF_ENV, P_VCF_KBD, P_VCF_VEL,
    P_VCF_DRIVE, P_VCF_FM, P_VCF_M1_SRC, P_VCF_M1_AMT, P_VCF_M2_SRC, P_VCF_M2_AMT,
    // amp
    P_AMP_VEL, P_AMP_PAN, P_AMP_MOD_SRC, P_AMP_MOD_AMT,
    // envelopes
    P_E1_A, P_E1_D, P_E1_S, P_E1_R, P_E1_VEL, P_E1_KBD, P_E1_MODEL,
    P_E2_A, P_E2_D, P_E2_S, P_E2_R, P_E2_VEL, P_E2_KBD, P_E2_MODEL,
    // LFOs
    P_L1_WAVE, P_L1_RATE, P_L1_SYNC, P_L1_DIV, P_L1_RESTART, P_L1_PHASE, P_L1_DELAY,
    P_L2_WAVE, P_L2_RATE, P_L2_SYNC, P_L2_DIV, P_L2_RESTART, P_L2_PHASE, P_L2_DELAY,
    // modulation matrix: 8 x (source, via, destination, amount)
    P_MX1_SRC, P_MX1_VIA, P_MX1_DST, P_MX1_AMT,
    P_MX2_SRC, P_MX2_VIA, P_MX2_DST, P_MX2_AMT,
    P_MX3_SRC, P_MX3_VIA, P_MX3_DST, P_MX3_AMT,
    P_MX4_SRC, P_MX4_VIA, P_MX4_DST, P_MX4_AMT,
    P_MX5_SRC, P_MX5_VIA, P_MX5_DST, P_MX5_AMT,
    P_MX6_SRC, P_MX6_VIA, P_MX6_DST, P_MX6_AMT,
    P_MX7_SRC, P_MX7_VIA, P_MX7_DST, P_MX7_AMT,
    P_MX8_SRC, P_MX8_VIA, P_MX8_DST, P_MX8_AMT,
    // effects
    P_CHO_ON, P_CHO_MODE, P_CHO_RATE, P_CHO_DEPTH, P_CHO_MIX,
    P_PHA_ON, P_PHA_RATE, P_PHA_DEPTH, P_PHA_FB, P_PHA_MIX,
    P_DLY_ON, P_DLY_TIME, P_DLY_SYNC, P_DLY_DIV, P_DLY_FB, P_DLY_TONE, P_DLY_PING, P_DLY_MIX,
    P_REV_ON, P_REV_DECAY, P_REV_DAMP, P_REV_PRE, P_REV_SIZE, P_REV_MIX,
    // appended later — keep at the end
    P_OSC_RESET,
    // oscillator colour (VintageColor.h)
    P_COL_MACHINE, P_COL_MIX, P_COL_MOD_SRC, P_COL_MOD_AMT,
    P_COL_BITS, P_COL_RATE, P_COL_CLOCK, P_COL_FILTER,
    P_COL_DIST, P_COL_DRIVE, P_COL_AGE, P_COL_LEVEL,
    P_COL_O1, P_COL_O2, P_COL_O3, P_COL_NOISE,
    // Russian filter options (Filters.h), 1.5.0
    P_RU_OVERLOAD, P_RU_SCREAM, P_RU_STARVE, P_RU_GROWL,
    P_COUNT
};

constexpr int kNumMatrixSlots = 8;

struct ParamDef
{
    const char* id;
    const char* name;      // full name (automation lanes)
    const char* label;     // short label on the panel
    ParamKind kind;
    float min, max, def;
    const char* const* choices;
    int numChoices;
    Disp disp;
};

#define KNOB(id, name, label, def, disp)            { id, name, label, K_KNOB, 0.0f, 1.0f, def, nullptr, 0, disp }
#define BIPO(id, name, label, def, disp)            { id, name, label, K_BIPOLAR, -1.0f, 1.0f, def, nullptr, 0, disp }
#define RANGE(id, name, label, lo, hi, def, disp)   { id, name, label, K_KNOB, lo, hi, def, nullptr, 0, disp }
#define INTP(id, name, label, lo, hi, def, disp)    { id, name, label, K_INT, lo, hi, def, nullptr, 0, disp }
#define CHOICE(id, name, label, arr, def)           { id, name, label, K_CHOICE, 0.0f, (float) (POLYZ_N (arr) - 1), def, arr, POLYZ_N (arr), D_CHOICE }
#define TOGGLE(id, name, label, def)                { id, name, label, K_TOGGLE, 0.0f, 1.0f, def, nullptr, 0, D_TOGGLE }
#define MXSLOT(n) \
    CHOICE ("mx" #n "_src", "Matrix " #n " Source", "Source", kModSources, 0), \
    CHOICE ("mx" #n "_via", "Matrix " #n " Via", "Via", kModSources, 0), \
    CHOICE ("mx" #n "_dst", "Matrix " #n " Destination", "Dest", kModDests, 0), \
    BIPO ("mx" #n "_amt", "Matrix " #n " Amount", "Amount", 0.0f, D_MOD)

inline const ParamDef kParams[P_COUNT] = {
    KNOB   ("master",      "Master Volume",      "Volume",   0.45f, D_MASTER),
    CHOICE ("voice_mode",  "Voice Mode",         "Mode",     kVoiceModes, 0),
    INTP   ("voices",      "Voices",             "Voices",   1, 16, 8, D_INT),
    INTP   ("unison",      "Unison",             "Unison",   1, 8, 1, D_INT),
    KNOB   ("uni_detune",  "Unison Detune",      "Detune",   0.25f, D_UNIDETUNE),
    KNOB   ("uni_spread",  "Unison Spread",      "Spread",   0.6f, D_PCT),
    KNOB   ("glide",       "Glide Time",         "Glide",    0.0f, D_GLIDE),
    CHOICE ("glide_mode",  "Glide Mode",         "Glide Mode", kGlideModes, 0),
    INTP   ("bend_up",     "Bend Up",            "Bend +",   0, 24, 2, D_SEMIS),
    INTP   ("bend_down",   "Bend Down",          "Bend -",   0, 24, 2, D_SEMIS),
    INTP   ("transpose",   "Transpose",          "Transpose", -24, 24, 0, D_SEMIS),
    RANGE  ("fine",        "Fine Tune",          "Fine",     -100.0f, 100.0f, 0.0f, D_CENTS),
    KNOB   ("analog",      "Analog Drift",       "Analog",   0.35f, D_PCT),
    CHOICE ("quality",     "Quality",            "Quality",  kQuality, 1),
    KNOB   ("vibrato",     "Vibrato (Mod Wheel)", "Vibrato", 0.0f, D_PCT),
    KNOB   ("vib_rate",    "Vibrato Rate",       "Vib Rate", 0.72f, D_VIBRATE),

    CHOICE ("osc_model",   "Oscillator Model",   "Model",    kOscModels, 0),
    CHOICE ("t1_wave",     "Trio Osc 1 Wave",    "Wave",     kTrioWaves, 2),
    INTP   ("t1_oct",      "Trio Osc 1 Range",   "Range",    -2, 2, 0, D_OCTAVE),
    CHOICE ("t2_wave",     "Trio Osc 2 Wave",    "Wave",     kTrioWaves, 2),
    INTP   ("t2_oct",      "Trio Osc 2 Range",   "Range",    -2, 2, 0, D_OCTAVE),
    RANGE  ("t2_tune",     "Trio Osc 2 Tune",    "Tune",     -12.0f, 12.0f, 0.0f, D_SEMIS),
    CHOICE ("t3_wave",     "Trio Osc 3 Wave",    "Wave",     kTrioWaves, 2),
    INTP   ("t3_oct",      "Trio Osc 3 Range",   "Range",    -2, 2, 0, D_OCTAVE),
    RANGE  ("t3_tune",     "Trio Osc 3 Tune",    "Tune",     -12.0f, 12.0f, 0.0f, D_SEMIS),
    TOGGLE ("t3_keytrack", "Trio Osc 3 Key Track", "Key",    1),
    TOGGLE ("t_sync",      "Trio Sync 2>1",      "Sync",     0),
    KNOB   ("t_fm",        "Trio FM 3>1",        "FM",       0.0f, D_PCT),
    KNOB   ("t_vol1",      "Trio Osc 1 Level",   "Osc 1",    1.0f, D_PCT),
    KNOB   ("t_vol2",      "Trio Osc 2 Level",   "Osc 2",    0.0f, D_PCT),
    KNOB   ("t_vol3",      "Trio Osc 3 Level",   "Osc 3",    0.0f, D_PCT),

    KNOB   ("d1_shape",    "Duo Osc 1 Shape",    "Shape 1",  0.333f, D_PCT),
    KNOB   ("d2_shape",    "Duo Osc 2 Shape",    "Shape 2",  0.333f, D_PCT),
    INTP   ("d1_oct",      "Duo Osc 1 Range",    "Range 1",  -2, 2, 0, D_OCTAVE),
    INTP   ("d2_oct",      "Duo Osc 2 Range",    "Range 2",  -2, 2, 0, D_OCTAVE),
    RANGE  ("d2_tune",     "Duo Osc 2 Tune",     "Tune 2",   -12.0f, 12.0f, 0.0f, D_SEMIS),
    TOGGLE ("d_sync",      "Duo Sync 2>1",       "Sync",     0),
    KNOB   ("d_xmod",      "Duo Cross Mod 2>1",  "X-Mod",    0.0f, D_PCT),
    KNOB   ("d_ring",      "Duo Ring Mod",       "Ring",     0.0f, D_PCT),
    KNOB   ("d_mix",       "Duo Osc Mix",        "Mix",      0.0f, D_PCT),

    KNOB   ("c_saw",       "DCO Saw Level",      "Saw",      1.0f, D_PCT),
    KNOB   ("c_pulse",     "DCO Pulse Level",    "Pulse",    0.0f, D_PCT),
    KNOB   ("c_pw",        "DCO Pulse Width",    "PW",       0.0f, D_PCT),
    KNOB   ("c_sub",       "DCO Sub Level",      "Sub",      0.0f, D_PCT),
    CHOICE ("c_subtype",   "DCO Sub Type",       "Sub Type", kSubTypes, 0),
    INTP   ("c_oct",       "DCO Range",          "Range",    -2, 2, 0, D_OCTAVE),

    KNOB   ("noise",       "Noise Level",        "Noise",    0.0f, D_PCT),
    CHOICE ("noise_type",  "Noise Colour",       "Colour",   kNoiseTypes, 0),
    KNOB   ("feedback",    "Mixer Feedback",     "Feedback", 0.0f, D_PCT),

    CHOICE ("pmod_src",    "Pitch Mod Source",   "Source",   kModSources, SRC_LFO2),
    BIPO   ("pmod_amt",    "Pitch Mod Depth",    "Pitch Mod", 0.0f, D_MOD),
    CHOICE ("smod_src",    "Shape Mod Source",   "Source",   kModSources, SRC_LFO1),
    BIPO   ("smod_amt",    "Shape Mod Depth",    "Shape Mod", 0.0f, D_MOD),

    KNOB   ("hpf_cut",     "HPF Cutoff",         "Cutoff",   0.0f, D_HPF),
    KNOB   ("hpf_res",     "HPF Peak",           "Peak",     0.0f, D_PCT),

    CHOICE ("vcf_model",   "Filter Model",       "Model",    kVcfModels, 0),
    CHOICE ("vcf_mode",    "Filter Mode",        "Mode",     kVcfModes, 0),
    KNOB   ("vcf_morph",   "Filter Morph",       "LP-N-HP",  0.0f, D_PCT),
    KNOB   ("vcf_cut",     "Filter Cutoff",      "Cutoff",   0.78f, D_CUTOFF),
    KNOB   ("vcf_res",     "Filter Resonance",   "Reso",     0.0f, D_PCT),
    BIPO   ("vcf_env",     "Filter Env Amount",  "Env 2",    0.0f, D_MOD),
    KNOB   ("vcf_kbd",     "Filter Key Track",   "Key",      0.5f, D_KEYTRACK),
    KNOB   ("vcf_vel",     "Filter Velocity",    "Vel",      0.0f, D_PCT),
    KNOB   ("vcf_drive",   "Filter Drive",       "Drive",    0.0f, D_DRIVE),
    KNOB   ("vcf_fm",      "Filter FM (Osc 1)",  "FM",       0.0f, D_PCT),
    CHOICE ("vcf_m1_src",  "Filter Mod 1 Source", "Source",  kModSources, SRC_LFO1),
    BIPO   ("vcf_m1_amt",  "Filter Mod 1 Depth", "Mod 1",    0.0f, D_MOD),
    CHOICE ("vcf_m2_src",  "Filter Mod 2 Source", "Source",  kModSources, SRC_MODWHEEL),
    BIPO   ("vcf_m2_amt",  "Filter Mod 2 Depth", "Mod 2",    0.0f, D_MOD),

    KNOB   ("amp_vel",     "Amp Velocity",       "Velocity", 0.5f, D_PCT),
    BIPO   ("amp_pan",     "Pan",                "Pan",      0.0f, D_PAN),
    CHOICE ("amp_mod_src", "Amp Mod Source",     "Source",   kModSources, SRC_LFO2),
    BIPO   ("amp_mod_amt", "Amp Mod Depth",      "Amp Mod",  0.0f, D_MOD),

    KNOB   ("e1_a",        "Env 1 Attack",       "A",        0.0f, D_ENVTIME),
    KNOB   ("e1_d",        "Env 1 Decay",        "D",        0.5f, D_ENVTIME),
    KNOB   ("e1_s",        "Env 1 Sustain",      "S",        1.0f, D_PCT),
    KNOB   ("e1_r",        "Env 1 Release",      "R",        0.3f, D_ENVTIME),
    KNOB   ("e1_vel",      "Env 1 Velocity",     "Vel",      0.0f, D_PCT),
    BIPO   ("e1_kbd",      "Env 1 Key Follow",   "Key",      0.0f, D_BIPCT),
    CHOICE ("e1_model",    "Env 1 Model",        "Model",    kEnvModels, 0),

    KNOB   ("e2_a",        "Env 2 Attack",       "A",        0.0f, D_ENVTIME),
    KNOB   ("e2_d",        "Env 2 Decay",        "D",        0.5f, D_ENVTIME),
    KNOB   ("e2_s",        "Env 2 Sustain",      "S",        0.5f, D_PCT),
    KNOB   ("e2_r",        "Env 2 Release",      "R",        0.3f, D_ENVTIME),
    KNOB   ("e2_vel",      "Env 2 Velocity",     "Vel",      0.0f, D_PCT),
    BIPO   ("e2_kbd",      "Env 2 Key Follow",   "Key",      0.0f, D_BIPCT),
    CHOICE ("e2_model",    "Env 2 Model",        "Model",    kEnvModels, 0),

    CHOICE ("l1_wave",     "LFO 1 Wave",         "Wave",     kLfoWaves, 1),
    KNOB   ("l1_rate",     "LFO 1 Rate",         "Rate",     0.6f, D_LFORATE),
    TOGGLE ("l1_sync",     "LFO 1 Sync",         "Sync",     0),
    CHOICE ("l1_div",      "LFO 1 Sync Rate",    "Div",      kSyncDivs, 8),
    CHOICE ("l1_restart",  "LFO 1 Restart",      "Restart",  kLfoRestart, 0),
    KNOB   ("l1_phase",    "LFO 1 Phase",        "Phase",    0.0f, D_PCT),
    KNOB   ("l1_delay",    "LFO 1 Delay",        "Delay",    0.0f, D_LFODELAY),

    CHOICE ("l2_wave",     "LFO 2 Wave",         "Wave",     kLfoWaves, 0),
    KNOB   ("l2_rate",     "LFO 2 Rate",         "Rate",     0.72f, D_LFORATE),
    TOGGLE ("l2_sync",     "LFO 2 Sync",         "Sync",     0),
    CHOICE ("l2_div",      "LFO 2 Sync Rate",    "Div",      kSyncDivs, 11),
    CHOICE ("l2_restart",  "LFO 2 Restart",      "Restart",  kLfoRestart, 0),
    KNOB   ("l2_phase",    "LFO 2 Phase",        "Phase",    0.0f, D_PCT),
    KNOB   ("l2_delay",    "LFO 2 Delay",        "Delay",    0.0f, D_LFODELAY),

    MXSLOT (1), MXSLOT (2), MXSLOT (3), MXSLOT (4), MXSLOT (5), MXSLOT (6), MXSLOT (7), MXSLOT (8),

    TOGGLE ("cho_on",      "Chorus On",          "On",       0),
    CHOICE ("cho_mode",    "Chorus Mode",        "Mode",     kChorusModes, 0),
    KNOB   ("cho_rate",    "Chorus Rate",        "Rate",     0.5f, D_PCT),
    KNOB   ("cho_depth",   "Chorus Depth",       "Depth",    0.5f, D_PCT),
    KNOB   ("cho_mix",     "Chorus Mix",         "Mix",      0.5f, D_PCT),

    TOGGLE ("pha_on",      "Phaser On",          "On",       0),
    KNOB   ("pha_rate",    "Phaser Rate",        "Rate",     0.4f, D_PHASERATE),
    KNOB   ("pha_depth",   "Phaser Depth",       "Depth",    0.7f, D_PCT),
    KNOB   ("pha_fb",      "Phaser Feedback",    "Feedback", 0.4f, D_PCT),
    KNOB   ("pha_mix",     "Phaser Mix",         "Mix",      0.5f, D_PCT),

    TOGGLE ("dly_on",      "Delay On",           "On",       0),
    KNOB   ("dly_time",    "Delay Time",         "Time",     0.5f, D_DLYMS),
    TOGGLE ("dly_sync",    "Delay Sync",         "Sync",     1),
    CHOICE ("dly_div",     "Delay Sync Time",    "Div",      kDelayDivs, 6),
    KNOB   ("dly_fb",      "Delay Feedback",     "Feedback", 0.35f, D_PCT),
    BIPO   ("dly_tone",    "Delay Tone",         "Tone",     -0.2f, D_BIPCT),
    TOGGLE ("dly_ping",    "Delay Ping-Pong",    "Ping",     1),
    KNOB   ("dly_mix",     "Delay Mix",          "Mix",      0.25f, D_PCT),

    TOGGLE ("rev_on",      "Plate On",           "On",       0),
    KNOB   ("rev_decay",   "Plate Decay",        "Decay",    0.55f, D_PCT),
    KNOB   ("rev_damp",    "Plate Damping",      "Damp",     0.4f, D_PCT),
    KNOB   ("rev_pre",     "Plate Pre-Delay",    "Pre",      0.1f, D_PREDELAY),
    KNOB   ("rev_size",    "Plate Size",         "Size",     0.7f, D_PCT),
    KNOB   ("rev_mix",     "Plate Mix",          "Mix",      0.25f, D_PCT),

    TOGGLE ("osc_reset",   "Oscillator Key Reset", "Reset",  0),

    CHOICE ("col_machine", "Color Machine",      "Machine",  kColorMachines, 0),
    KNOB   ("col_mix",     "Color Amount",       "Amount",   1.0f, D_PCT),
    CHOICE ("col_msrc",    "Color Rate Mod Source", "Source", kModSources, SRC_LFO1),
    BIPO   ("col_mamt",    "Color Rate Mod Depth", "Rate Mod", 0.0f, D_MOD),
    BIPO   ("col_bits",    "Color Bits",         "Bits",     0.0f, D_COLBITS),
    BIPO   ("col_rate",    "Color Sample Rate",  "Rate",     0.0f, D_COLRATE),
    CHOICE ("col_clock",   "Color Clock",        "Clock",    kColorClocks, 0),
    BIPO   ("col_filter",  "Color Output Filter", "Filter",  0.0f, D_COLFILTER),
    CHOICE ("col_dist",    "Color Distortion Type", "Type",  kColorDists, 0),
    KNOB   ("col_drive",   "Color Distortion",   "Drive",    0.0f, D_PCT),
    KNOB   ("col_age",     "Color Age",          "Age",      0.0f, D_PCT),
    BIPO   ("col_level",   "Color Level",        "Level",    0.0f, D_COLLEVEL),
    TOGGLE ("col_o1",      "Color Osc 1",        "Osc 1",    1),
    TOGGLE ("col_o2",      "Color Osc 2",        "Osc 2",    1),
    TOGGLE ("col_o3",      "Color Osc 3",        "Osc 3",    1),
    TOGGLE ("col_noise",   "Color Noise",        "Noise",    1),

    TOGGLE ("ru_overload", "Russian Overload",   "Overload", 0),
    TOGGLE ("ru_scream",   "Russian Scream",     "Scream",   0),
    KNOB   ("ru_starve",   "Russian Starve",     "Starve",   0.0f, D_PCT),
    KNOB   ("ru_growl",    "Russian Growl",      "Growl",    0.0f, D_PCT),
};

#undef KNOB
#undef BIPO
#undef RANGE
#undef INTP
#undef CHOICE
#undef TOGGLE
#undef MXSLOT

inline int findParam (const char* id) noexcept
{
    for (int i = 0; i < P_COUNT; ++i)
        if (std::strcmp (kParams[i].id, id) == 0) return i;
    return -1;
}

inline int matrixParam (int slot, int field) noexcept { return P_MX1_SRC + slot * 4 + field; }

// ---------------------------------------------------------------- unit mappings
namespace map
{
inline float cutoffHz (float v) noexcept   { return 20.0f * fastExp2 (v * 9.96578428f); }   // 20 Hz .. 20 kHz
inline float hpfHz (float v) noexcept      { return 10.0f * fastExp2 (v * 9.64385619f); }   // 10 Hz .. 8 kHz
inline float envTime (float v) noexcept    { return 0.0005f * fastExp2 (v * 15.2877124f); } // 0.5 ms .. 20 s
inline float lfoHz (float v) noexcept      { return 0.02f * fastExp2 (v * 11.2877124f); }   // 0.02 .. 50 Hz
inline float glideTime (float v) noexcept  { return v <= 0.0005f ? 0.0f : 0.003f * fastExp2 (v * 10.7027f); } // .. 5 s
inline float masterGain (float v) noexcept { return 4.0f * v * v; }                          // 0.5 = unity, 1.0 = +12 dB
inline float uniDetuneCents (float v) noexcept { return 50.0f * v * v; }
inline float lfoDelay (float v) noexcept   { return 5.0f * v * v; }
inline float driveDb (float v) noexcept    { return 24.0f * v; }
inline float delayMs (float v) noexcept    { return std::max (1.0f, 2000.0f * v * v); }
inline float predelayMs (float v) noexcept { return 200.0f * v; }
inline float vibHz (float v) noexcept      { return std::pow (12.0f, v); }                    // 1 .. 12 Hz
inline float chorusHz (float v) noexcept   { return 0.05f * std::pow (200.0f, v); }
inline float phaserHz (float v) noexcept   { return 0.02f * std::pow (500.0f, v); }
inline float keytrack (float v) noexcept   { return v * 1.5f; }                               // 0 .. 150 %
} // namespace map

// ---------------------------------------------------------------- oscillator colour machines
// Each is a starting point; see VintageColor.h. Same order as kColorMachines (permanent).
struct ColorMachine
{
    float bits;          // converter resolution; kAnalogBits = no converter
    bool companded;      // step size follows the level (mu-law / floating point)
    float rateHz;        // sample clock; at middle C when it tracks the keyboard
    bool track;          // the clock follows the note
    float filterHz;      // reconstruction filter, 20 kHz = none
    bool steep;          // 4-pole instead of 2-pole
    int dist;            // ColorDist: 1 tube, 2 tape, 3 transistor, 4 diode, 5 clip, 6 fold
    float drive, age;    // what the machine adds by itself
};
namespace color { constexpr float kAnalogBits = 24.0f; constexpr float kTopRate = 96000.0f; }
inline const ColorMachine kColorMachine[] = {
    { 16.0f, false, 48000.0f, false, 20000.0f, false, 2, 0.00f, 0.00f },   // Off (not used)
    { 16.0f, false, 48000.0f, false, 20000.0f, false, 2, 0.00f, 0.00f },   // Custom: a clean converter to crush by hand
    { color::kAnalogBits, false, color::kTopRate, false, 9000.0f, false, 1, 0.32f, 0.22f },  // Valve 58: tube electronics
    { color::kAnalogBits, false, color::kTopRate, false, 15000.0f, false, 3, 0.22f, 0.08f }, // Modular 70: transistor mixer
    { color::kAnalogBits, false, color::kTopRate, false, 7000.0f, true, 2, 0.38f, 0.42f },   // Tape Keys 72: tape-replay keyboard
    {  8.0f, false, 24000.0f, true,  9600.0f, true,  3, 0.06f, 0.10f },    // Skylight 79: first 8-bit sampling workstation
    {  8.0f, false, 33488.0f, true,  20000.0f, false, 3, 0.04f, 0.04f },   // Wavescan 82: 128-step wavetables, no filter
    { 12.0f, true,  49096.0f, false, 16000.0f, false, 2, 0.00f, 0.05f },   // Glass 83: FM-era floating-point DAC
    {  4.0f, false, 22050.0f, false, 9000.0f, false, 4, 0.10f, 0.08f },    // Arcade 83: 4-bit sound chip
    {  8.0f, false, 29400.0f, false, 12500.0f, false, 3, 0.12f, 0.16f },   // Desert 84: budget 8-bit sampling keyboard
    {  8.0f, true,  27700.0f, false, 12000.0f, true,  2, 0.08f, 0.10f },   // Compand 84: companded 8-bit sampler
    {  8.0f, false,  9400.0f, false, 4200.0f, false, 5, 0.12f, 0.20f },    // Toy 85: home sampling keyboard
    { 12.0f, false, 40000.0f, true,  16000.0f, true,  2, 0.05f, 0.03f },   // Rack 86: 12-bit rack sampler
    { 12.0f, false, 26040.0f, false, 20000.0f, false, 2, 0.12f, 0.06f },   // Dozen 87: 12-bit drum sampler, open outputs
    { 16.0f, false, 32000.0f, false, 14500.0f, true,  2, 0.00f, 0.02f },   // Linear 87: 32 kHz sample + synth
    { 12.0f, true,  40000.0f, false, 17000.0f, true,  2, 0.14f, 0.03f },   // Sixty 88: non-linear 12-bit production centre
    {  4.0f, false,  8372.0f, true,  20000.0f, false, 5, 0.00f, 0.05f },   // Handheld 89: 32-step, 4-bit wave channel
};
static_assert (sizeof (kColorMachine) / sizeof (kColorMachine[0]) == sizeof (kColorMachines) / sizeof (kColorMachines[0]),
               "one entry per colour machine name");

namespace color
{
// The trims: 0 = the machine's own value, -1 = crushed, +1 = clean.
inline float trim (float centre, float lo, float hi, float t) noexcept
{
    return t < 0.0f ? centre + (lo - centre) * -t : centre + (std::max (hi, centre) - centre) * t;
}
inline float bits (int machine, float t) noexcept { return trim (kColorMachine[machine].bits, 1.0f, 16.0f, t); }
inline float rateHz (int machine, float t) noexcept
{
    const float c = kColorMachine[machine].rateHz;
    return c * (t < 0.0f ? std::pow (500.0f / c, -t) : std::pow (kTopRate / c, t));
}
inline float filterHz (int machine, float t) noexcept
{
    const float c = kColorMachine[machine].filterHz;
    return c * (t < 0.0f ? std::pow (400.0f / c, -t) : std::pow (20000.0f / c, t));
}
inline float levelDb (float t) noexcept { return 12.0f * t; }
} // namespace color

// ---------------------------------------------------------------- display text
// The three trims show the resulting figure, which depends on the machine.
inline bool formatColorTrim (int index, float v, int machine, char* out, int outSize)
{
    const int n = (int) (sizeof (kColorMachine) / sizeof (kColorMachine[0]));
    machine = machine < 0 ? 0 : (machine >= n ? n - 1 : machine);
    if (index == P_COL_BITS)
    {
        const float b = color::bits (machine, v);
        if (b > color::kAnalogBits - 0.5f) std::snprintf (out, (size_t) outSize, "Analog");
        else std::snprintf (out, (size_t) outSize, "%.1f bit", b);
        return true;
    }
    if (index == P_COL_RATE)
    {
        const float hz = color::rateHz (machine, v);
        if (hz > color::kTopRate * 0.99f) std::snprintf (out, (size_t) outSize, "Full");
        else if (hz < 1000.0f) std::snprintf (out, (size_t) outSize, "%.0f Hz", hz);
        else std::snprintf (out, (size_t) outSize, "%.1f kHz", hz / 1000.0f);
        return true;
    }
    if (index == P_COL_FILTER)
    {
        const float hz = color::filterHz (machine, v);
        if (hz > 19900.0f) std::snprintf (out, (size_t) outSize, "Open");
        else if (hz < 1000.0f) std::snprintf (out, (size_t) outSize, "%.0f Hz", hz);
        else std::snprintf (out, (size_t) outSize, "%.1f kHz", hz / 1000.0f);
        return true;
    }
    return false;
}

inline void formatParam (int index, float v, char* out, int outSize)
{
    const ParamDef& d = kParams[index];
    auto fmtTime = [&] (float s) {
        if (s < 1.0f) std::snprintf (out, (size_t) outSize, "%.1f ms", s * 1000.0f);
        else          std::snprintf (out, (size_t) outSize, "%.2f s", s);
    };
    auto fmtHz = [&] (float hz) {
        if (hz < 1000.0f) std::snprintf (out, (size_t) outSize, "%.0f Hz", hz);
        else              std::snprintf (out, (size_t) outSize, "%.2f kHz", hz / 1000.0f);
    };
    switch (d.disp)
    {
        case D_PCT:      std::snprintf (out, (size_t) outSize, "%.0f %%", v * 100.0f); break;
        case D_BIPCT:
        case D_MOD:      std::snprintf (out, (size_t) outSize, "%+.0f %%", v * 100.0f); break;
        case D_CUTOFF:   fmtHz (map::cutoffHz (v)); break;
        case D_HPF:      fmtHz (map::hpfHz (v)); break;
        case D_ENVTIME:  fmtTime (map::envTime (v)); break;
        case D_GLIDE:    if (v <= 0.0005f) std::snprintf (out, (size_t) outSize, "Off"); else fmtTime (map::glideTime (v)); break;
        case D_LFORATE:
        {
            const float hz = map::lfoHz (v);
            std::snprintf (out, (size_t) outSize, hz < 1.0f ? "%.2f Hz" : "%.1f Hz", hz);
            break;
        }
        case D_MASTER:
        {
            const float g = map::masterGain (v);
            if (g < 0.00002f) std::snprintf (out, (size_t) outSize, "-inf dB");
            else std::snprintf (out, (size_t) outSize, "%.1f dB", 20.0f * std::log10 (g));
            break;
        }
        case D_SEMIS:    std::snprintf (out, (size_t) outSize, std::fabs (v - std::round (v)) < 0.005f ? "%+.0f st" : "%+.2f st", v); break;
        case D_CENTS:    std::snprintf (out, (size_t) outSize, "%+.0f ct", v); break;
        case D_OCTAVE:
        {
            static const char* feet[] = { "32'", "16'", "8'", "4'", "2'" };
            std::snprintf (out, (size_t) outSize, "%s", feet[(int) clampf (std::round (v) + 2.0f, 0.0f, 4.0f)]);
            break;
        }
        case D_INT:      std::snprintf (out, (size_t) outSize, "%d", (int) std::round (v)); break;
        case D_CHOICE:   std::snprintf (out, (size_t) outSize, "%s", d.choices[(int) clampf (std::round (v), 0.0f, (float) (d.numChoices - 1))]); break;
        case D_TOGGLE:   std::snprintf (out, (size_t) outSize, "%s", v >= 0.5f ? "On" : "Off"); break;
        case D_PAN:
            if (std::fabs (v) < 0.005f) std::snprintf (out, (size_t) outSize, "Centre");
            else std::snprintf (out, (size_t) outSize, "%.0f %c", std::fabs (v) * 100.0f, v < 0 ? 'L' : 'R');
            break;
        case D_DLYMS:    std::snprintf (out, (size_t) outSize, "%.0f ms", map::delayMs (v)); break;
        case D_LFODELAY: fmtTime (map::lfoDelay (v)); break;
        case D_DRIVE:    std::snprintf (out, (size_t) outSize, "+%.1f dB", map::driveDb (v)); break;
        case D_UNIDETUNE:std::snprintf (out, (size_t) outSize, "%.1f ct", map::uniDetuneCents (v)); break;
        case D_VIBRATE:  std::snprintf (out, (size_t) outSize, "%.1f Hz", map::vibHz (v)); break;
        case D_PREDELAY: std::snprintf (out, (size_t) outSize, "%.0f ms", map::predelayMs (v)); break;
        case D_CHORATE:  std::snprintf (out, (size_t) outSize, "%.2f Hz", map::chorusHz (v)); break;
        case D_PHASERATE:std::snprintf (out, (size_t) outSize, "%.2f Hz", map::phaserHz (v)); break;
        case D_KEYTRACK: std::snprintf (out, (size_t) outSize, "%.0f %%", map::keytrack (v) * 100.0f); break;
        case D_COLBITS:
        case D_COLRATE:
        case D_COLFILTER: std::snprintf (out, (size_t) outSize, "%+.0f %%", v * 100.0f); break;   // see formatColorTrim
        case D_COLLEVEL: std::snprintf (out, (size_t) outSize, "%+.1f dB", color::levelDb (v)); break;
    }
}

} // namespace polyz
