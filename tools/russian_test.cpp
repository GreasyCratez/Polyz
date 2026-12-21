// Measures the Russian filter model (engine/Filters.h) on the shared engine, MPC settings.
// From the plugin folder (zig c++ as the SDK uses):
//   python -m ziglang c++ -std=c++17 -O2 -I engine tools/russian_test.cpp -o russian_test.exe
//   russian_test.exe            checks        russian_test.exe levels    prints every factory preset's RMS / peak
#include "Engine.h"
#include "FactoryPresets.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <vector>
using namespace polyz;
static const double SR = 44100.0;
static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; }

struct Set { int p; float v; };
struct Stat { double rms, peak; bool finite; double cpu; };
static Stat play (std::vector<Set> set, int note, double sec, int chord = 1, bool sweep = false)
{
    Engine e; e.prepare (SR, 128, 32);
    for (int i = 0; i < P_COUNT; ++i) e.setParam (i, kParams[i].def);
    e.setParam (P_QUALITY, 0); e.setVoiceLimit (6); e.setEcoMode (true);
    for (auto& s : set) e.setParam (s.p, s.v);
    const int iv[] = { 0, 4, 7, 12, 16, 19 };
    for (int k = 0; k < chord; ++k) e.noteOn (note + iv[k], 0.8f);
    float L[128], R[128]; double sum = 0, peak = 0; bool fin = true; long n = 0;
    const int blocks = (int) (sec * SR / 128);
    const auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < blocks; ++b)
    {
        if (sweep) { e.setParam (P_VCF_CUT, (float) b / blocks); e.setParam (P_VCF_RES, 0.5f + 0.5f * std::sin (b * 0.05f)); }
        e.process (L, R, 128);
        for (int i = 0; i < 128; ++i) { if (! std::isfinite (L[i])) fin = false; sum += L[i] * L[i]; peak = std::max (peak, (double) std::fabs (L[i])); ++n; }
    }
    const double cpu = 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / sec;
    return { std::sqrt (sum / n), peak, fin, cpu };
}
static double db (double v) { return 20.0 * std::log10 (std::max (v, 1e-9)); }

int main (int argc, char** argv)
{
    if (argc > 1 && std::strcmp (argv[1], "levels") == 0)
    {
        for (int p = 0; p < kNumFactoryPresets; ++p)
        {
            std::vector<Set> s;
            for (int k = 0; k < kFactoryPresets[p].count; ++k) s.push_back ({ kFactoryPresets[p].values[k].param, kFactoryPresets[p].values[k].value });
            const Stat st = play (s, 48, 1.5, 3);
            std::printf ("%-26s rms %6.1f dB  peak %6.1f dB %s\n", kFactoryPresets[p].name, db (st.rms), db (st.peak), st.finite ? "" : "NON-FINITE");
        }
        return 0;
    }
    std::printf ("Saw C2, cutoff 0.6, level of each model (dB RMS) at resonance 0 / 50 / 90 / 100 %%\n");
    for (int m = 0; m < VCF_COUNT; ++m)
    {
        std::printf ("  %-15s", kVcfModels[m]);
        for (float r : { 0.0f, 0.5f, 0.9f, 1.0f }) { const Stat s = play ({ { P_VCF_MODEL, (float) m }, { P_VCF_CUT, 0.6f }, { P_VCF_RES, r } }, 36, 1.0); std::printf (" %6.1f", db (s.rms)); }
        std::printf ("\n");
    }
    const Stat refS = play ({ { P_VCF_MODEL, 2 }, { P_VCF_CUT, 0.6f } }, 36, 1.0);
    bool finite = true, level = true; double worstPeak = 0;
    std::printf ("\nRussian, every option x mode x resonance (dB RMS against State Variable at resonance 0)\n");
    for (int opt = 0; opt < 16; ++opt)
    {
        const float ov = opt & 1, sc = (opt >> 1) & 1, st = (opt & 4) ? 1.0f : 0.0f, gr = (opt & 8) ? 1.0f : 0.0f;
        std::printf ("  overload %d scream %d starve %.0f growl %.0f:", (int) ov, (int) sc, st, gr);
        for (int mode = 0; mode < 4; ++mode)
            for (float r : { 0.0f, 0.7f, 1.0f })
            {
                const Stat s = play ({ { P_VCF_MODEL, 4 }, { P_VCF_MODE, (float) mode }, { P_VCF_CUT, 0.6f }, { P_VCF_RES, r },
                                       { P_RU_OVERLOAD, ov }, { P_RU_SCREAM, sc }, { P_RU_STARVE, st }, { P_RU_GROWL, gr } }, 36, 1.0);
                finite &= s.finite; worstPeak = std::max (worstPeak, s.peak);
                const double d = db (s.rms) - db (refS.rms);
                if (mode < 2 && (std::fabs (d) > (r < 0.9f ? 9.0 : 15.0))) level = false;   // self-oscillation is loud on every model
                std::printf (" %+5.1f", d);
            }
        std::printf ("\n");
    }
    check (finite, "every option, mode and resonance: finite output");
    check (level, "low-pass modes stay within 9 dB of the State Variable level (15 dB when self-oscillating)");
    std::printf ("  worst peak %.2f (one voice, master default)\n", worstPeak);
    check (worstPeak < 1.0, "one voice never clips the output at the default volume");

    bool sweepOk = true;
    for (int opt = 0; opt < 16; ++opt)
        for (float drive : { 0.0f, 1.0f })
        {
            const Stat s = play ({ { P_VCF_MODEL, 4 }, { P_VCF_DRIVE, drive }, { P_VCF_FM, 1.0f }, { P_FEEDBACK, 1.0f }, { P_NOISE, 1.0f },
                                   { P_RU_OVERLOAD, (float) (opt & 1) }, { P_RU_SCREAM, (float) ((opt >> 1) & 1) },
                                   { P_RU_STARVE, (opt & 4) ? 1.0f : 0.0f }, { P_RU_GROWL, (opt & 8) ? 1.0f : 0.0f } }, 30, 3.0, 4, true);
            sweepOk &= s.finite && s.peak < 8.0;
        }
    check (sweepOk, "cutoff / resonance sweeps with drive, FM, feedback and noise: finite and bounded");

    const Stat silent = play ({ { P_VCF_MODEL, 4 }, { P_VCF_RES, 1.0f }, { P_RU_SCREAM, 0 }, { P_T_VOL1, 0 } }, 48, 1.0);
    const Stat scream = play ({ { P_VCF_MODEL, 4 }, { P_VCF_RES, 1.0f }, { P_RU_SCREAM, 1 }, { P_T_VOL1, 0 }, { P_NOISE, 0.02f } }, 48, 1.0);
    std::printf ("  no input, resonance 100 %%: Scream off %.1f dB, Scream on %.1f dB\n", db (silent.rms), db (scream.rms));
    check (db (scream.rms) > -40.0, "Scream self-oscillates");

    std::printf ("\nCPU, 6-voice chord (%% of real time on this computer)\n");
    double cpu[VCF_COUNT];
    for (int m = 0; m < VCF_COUNT; ++m)
    {
        double best = 1e9;
        for (int k = 0; k < 3; ++k) best = std::min (best, play ({ { P_VCF_MODEL, (float) m }, { P_VCF_RES, 0.5f }, { P_RU_GROWL, 0.5f }, { P_RU_OVERLOAD, 1 } }, 48, 4.0, 6).cpu);
        cpu[m] = best; std::printf ("  %-15s %.3f\n", kVcfModels[m], best);
    }
    check (cpu[VCF_RUSSIAN] <= cpu[VCF_LADDER] * 1.1, "Russian costs no more than the Ladder");
    std::printf ("\n%s\n", fails ? "FAILED" : "ALL PASS");
    return fails ? 1 : 0;
}
