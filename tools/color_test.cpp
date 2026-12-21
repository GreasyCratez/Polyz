// Measures the oscillator colour stage (engine/VintageColor.h) on the shared engine, MPC settings.
// From the plugin folder (zig c++ as the SDK uses):
//   python -m ziglang c++ -std=c++17 -O2 -I engine tools/color_test.cpp -o color_test.exe
#include "Engine.h"
#include "FactoryPresets.h"
#include <chrono>
#include <complex>
#include <cstdio>
#include <vector>
using namespace polyz;
static const double SR = 44100.0;
static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; }

struct Set { int p; float v; };
static std::vector<float> play (std::vector<Set> set, int note, double sec, double* cpu = nullptr, int chord = 1)
{
    Engine e; e.prepare (SR, 128, 32);
    for (int i = 0; i < P_COUNT; ++i) e.setParam (i, kParams[i].def);
    e.setParam (P_QUALITY, 0); e.setVoiceLimit (6); e.setEcoMode (true);
    e.setParam (P_VCF_CUT, 1); e.setParam (P_VCF_KBD, 0); e.setParam (P_VCF_MODEL, 2); e.setParam (P_ANALOG, 0); e.setParam (P_OSC_RESET, 1);
    for (auto& s : set) e.setParam (s.p, s.v);
    const int iv[] = { 0, 4, 7, 12, 16, 19 };
    for (int k = 0; k < chord; ++k) e.noteOn (note + iv[k], 0.8f);
    std::vector<float> out; float L[128], R[128];
    const auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < (int) (sec * SR / 128); ++b) { e.process (L, R, 128); out.insert (out.end(), L, L + 128); }
    if (cpu) *cpu = 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / sec;
    return out;
}
static double rmsDb (const std::vector<float>& x) { double s = 0; size_t a = x.size() / 4; for (size_t i = a; i < x.size(); ++i) s += x[i] * x[i]; return 10 * std::log10 (s / (double) (x.size() - a) + 1e-20); }
static double mean (const std::vector<float>& x) { double s = 0; size_t a = x.size() / 2; for (size_t i = a; i < x.size(); ++i) s += x[i]; return s / (double) (x.size() - a); }
static double tone (const std::vector<float>& x, double hz) // Hann-windowed amplitude, dB
{
    const size_t a = x.size() / 4, n = x.size() - a; std::complex<double> s = 0;
    for (size_t i = 0; i < n; ++i) s += (double) x[a + i] * (0.5 - 0.5 * std::cos (kTwoPi * i / n)) * std::polar (1.0, -2 * 3.14159265358979 * hz * i / SR);
    return 20 * std::log10 (4 * std::abs (s) / n + 1e-12);
}

int main()
{
    const int nM = POLYZ_N (kColorMachines);
    std::printf ("%-13s %8s %8s %8s %8s %9s %8s\n", "machine", "saw C3", "saw C5", "DCO mix", "3 osc", "DC", "CPU x");
    double cpu0 = 1e9; for (int r = 0; r < 4; ++r) { double c; play ({ { P_T_VOL2, 1 }, { P_T_VOL3, 1 } }, 48, 3, &c, 4); cpu0 = std::min (cpu0, c); }
    double ref[4]; bool finite = true, levelOk = true, dcOk = true;
    for (int m = 0; m < nM; ++m)
    {
        auto a = play ({ { P_COL_MACHINE, (float) m } }, 48, 1.5), b = play ({ { P_COL_MACHINE, (float) m } }, 72, 1.5);
        auto c = play ({ { P_COL_MACHINE, (float) m }, { P_OSC_MODEL, 2 }, { P_C_PULSE, 0.8f }, { P_C_SUB, 0.7f } }, 48, 1.5);
        auto d = play ({ { P_COL_MACHINE, (float) m }, { P_T_VOL2, 0.8f }, { P_T2_TUNE, 0.1f }, { P_T_VOL3, 0.6f } }, 48, 1.5);
        double v[4] = { rmsDb (a), rmsDb (b), rmsDb (c), rmsDb (d) };
        if (m == 0) for (int i = 0; i < 4; ++i) ref[i] = v[i];
        double cpu = 1e9; for (int r = 0; r < 4; ++r) { double q; play ({ { P_COL_MACHINE, (float) m }, { P_T_VOL2, 1 }, { P_T_VOL3, 1 } }, 48, 3, &q, 4); cpu = std::min (cpu, q); }
        std::printf ("%-13s %+8.1f %+8.1f %+8.1f %+8.1f %9.5f %8.2f\n", kColorMachines[m], v[0] - ref[0], v[1] - ref[1], v[2] - ref[2], v[3] - ref[3], mean (a), cpu / cpu0);
        for (int i = 0; i < 4; ++i) { if (! std::isfinite (v[i])) finite = false; if (std::fabs (v[i] - ref[i]) > 3.0) levelOk = false; }
        if (std::fabs (mean (a)) > 0.002) dcOk = false;
    }
    check (finite, "every machine: finite output");
    check (levelOk, "every machine: within 3 dB of the uncoloured level");
    check (dcOk, "every machine: no DC offset");

    std::printf ("\nDistortion types, saw C3, level against uncoloured at drive 25 / 50 / 100 %%\n");
    bool distOk = true;
    for (int t = 1; t < 7; ++t)
    {
        double r[3]; int k = 0;
        for (float dr : { 0.25f, 0.5f, 1.0f }) { r[k] = rmsDb (play ({ { P_COL_MACHINE, 1 }, { P_COL_DIST, (float) t }, { P_COL_DRIVE, dr } }, 48, 1.5)) - ref[0]; if (std::fabs (r[k]) > 4.0) distOk = false; ++k; }
        std::printf ("  %-11s %+5.1f %+5.1f %+5.1f\n", kColorDists[t], r[0], r[1], r[2]);
    }
    check (distOk, "distortion types stay within 4 dB of the dry level");

    // bits: error against the 16-bit converter falls about 6 dB per bit
    auto clean = play ({ { P_COL_MACHINE, 1 }, { P_T1_WAVE, 0 } }, 60, 1.5);
    double err[3]; int k = 0;
    for (float bits : { 4.0f, 8.0f, 12.0f })
    {
        auto x = play ({ { P_COL_MACHINE, 1 }, { P_T1_WAVE, 0 }, { P_COL_BITS, (bits - 16.0f) / 15.0f } }, 60, 1.5);
        for (size_t i = 0; i < x.size(); ++i) x[i] -= clean[i];
        err[k] = rmsDb (x) - rmsDb (clean); std::printf ("  %4.0f bit error %6.1f dB\n", bits, err[k++]);
    }
    check (std::fabs ((err[0] - err[1]) - 24) < 4 && std::fabs ((err[1] - err[2]) - 24) < 4, "Bits: about 6 dB of error per bit");

    // rate: a triangle at f0 through a clock fs' gives images at fs' +- f0
    const float want = 8000.0f, trim = -std::log (want / 48000.0f) / std::log (500.0f / 48000.0f) ;
    auto s8 = play ({ { P_COL_MACHINE, 1 }, { P_T1_WAVE, 0 }, { P_COL_RATE, trim } }, 69, 3.0);
    const double img = tone (s8, 8000 - 440), fund = tone (s8, 440), ghost = tone (s8, 44100 - 5 * 8000 - 440 * 1.0);
    std::printf ("  clock 8 kHz (trim %.3f): fundamental %.1f dB, image at 7560 Hz %.1f dB (ideal hold %.1f), host-grid ghost at 3660 Hz %.1f dB\n",
                 trim, fund, img, fund + 20 * std::log10 (440.0 / 7560.0), ghost);
    check (std::fabs (img - fund - 20 * std::log10 (440.0 / 7560.0)) < 2.0, "Rate: image level matches an ideal zero-order hold");
    check (ghost < fund - 45, "Rate: no strong images from the host's own sample grid");

    // key tracking: everything stays on the note's harmonics
    auto tr = play ({ { P_COL_MACHINE, 16 }, { P_T1_WAVE, 0 }, { P_COL_AGE, 0 } }, 57, 3.0);
    const double h31 = tone (tr, 220.0 * 31), off = tone (tr, 220.0 * 31.5);
    std::printf ("  Handheld at 220 Hz: 31st harmonic %.1f dB, between harmonics %.1f dB\n", h31, off);
    check (h31 > off + 12, "Key Track: images sit on the harmonics");

    // abuse: every machine, extremes, modulation, all models
    Random rng; rng.seed (7); bool ok = true; float peak = 0;
    for (int t = 0; t < 600; ++t)
    {
        Engine e; e.prepare (t % 2 ? 48000 : 44100, 128, 32); e.setVoiceLimit (6); e.setEcoMode (true);
        float L[128], R[128];
        for (int b = 0; b < 40; ++b)
        {
            if (b % 8 == 0)
            {
                for (int i = 0; i < P_COUNT; ++i) if (i >= P_COL_MACHINE || rng.unipolar() < 0.3f)
                { const float u = rng.unipolar(); const float v = u < 0.2f ? 0 : u > 0.8f ? 1 : rng.unipolar(); float x = kParams[i].min + v * (kParams[i].max - kParams[i].min);
                  if (kParams[i].kind != K_KNOB && kParams[i].kind != K_BIPOLAR) x = std::round (x); e.setParam (i, x); }
                e.setParam (P_QUALITY, 0); e.noteOn ((int) (rng.unipolar() * 127), 0.9f);
            }
            e.process (L, R, 128);
            for (int i = 0; i < 128; ++i) { if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) ok = false; peak = std::max (peak, std::fabs (L[i])); }
        }
    }
    check (ok && peak <= 1.0f, "600 random patches: finite, never above full scale");
    std::printf (fails ? "\n%d FAILED\n" : "\nALL PASS\n", fails);
    return fails != 0;
}
