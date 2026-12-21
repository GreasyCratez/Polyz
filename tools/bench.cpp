// CPU benchmark of the shared engine under the MPC edition's settings:
// Draft quality (no oversampling), control block 32, 128-frame host blocks, voice pool capped
// with Engine::setVoiceLimit and eco mode on, like the MPC build. Plays a held chord on every factory preset.
//   c++ -std=c++17 -O2 tools/bench.cpp -o build/bench && build/bench [voiceCap] [eco 0|1]
#include "../engine/Engine.h"
#include "../engine/FactoryPresets.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace polyz;

int main (int argc, char** argv)
{
    const int cap = argc > 1 ? std::atoi (argv[1]) : 4;
    const bool eco = argc > 2 ? std::atoi (argv[2]) != 0 : true;
    const double sr = 44100.0;
    const int block = 128, seconds = 6;
    std::vector<float> L (block), R (block);
    double sumAvg = 0, worstAvg = 0, worstBlock = 0;
    const char* worstName = "";
    std::printf ("preset                  max-voices  avg%%   p99-block%%   (this machine, %% of real time)\n");
    for (int p = 0; p < kNumFactoryPresets; ++p)
    {
      double bestAvg = 1e9, bestP99 = 1e9; int shownVoices = 0;
      for (int rep = 0; rep < 3; ++rep)   // best of three: other processes on this machine add noise
      {
        Engine e;
        e.prepare (sr, block, 32);
        for (int i = 0; i < P_COUNT; ++i) e.setParam (i, kParams[i].def);
        const FactoryPreset& fp = kFactoryPresets[p];
        for (int k = 0; k < fp.count; ++k) e.setParam (fp.values[k].param, fp.values[k].value);
        e.setParam (P_QUALITY, 0.0f);
        e.setVoiceLimit (cap);      // as in src/Polyz.cpp
        e.setEcoMode (eco);
        const bool mono = (int) e.getParam (P_VOICE_MODE) != 0;
        const int notes[] = { 48, 55, 60, 63, 67, 70, 74, 77 };
        const int nNotes = mono ? 1 : std::min (8, cap);
        for (int n = 0; n < nNotes; ++n) e.noteOn (notes[n], 0.8f);
        const int blocks = (int) (seconds * sr / block);
        std::vector<double> times;
        int maxVoices = 0;
        for (int b = 0; b < blocks; ++b)
        {
            if (b == blocks / 2) // re-strike so release tails and new notes overlap, as when playing
                for (int n = 0; n < nNotes; ++n) { e.noteOff (notes[n]); e.noteOn (notes[n] + 2, 0.8f); }
            const auto t0 = std::chrono::steady_clock::now();
            e.process (L.data(), R.data(), block);
            const double us = std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count();
            if (b > 8) times.push_back (us);
            maxVoices = std::max (maxVoices, e.activeVoiceCount());
        }
        const double blockUs = 1e6 * block / sr;
        double total = 0; for (double t : times) total += t;
        std::sort (times.begin(), times.end());
        bestAvg = std::min (bestAvg, 100.0 * total / (double) times.size() / blockUs);
        bestP99 = std::min (bestP99, 100.0 * times[times.size() * 99 / 100] / blockUs);
        shownVoices = maxVoices;
      }
        const double avg = bestAvg, wb = bestP99;
        std::printf ("%-26s %4d   %5.2f   %6.2f\n", kFactoryPresets[p].name, shownVoices, avg, wb);
        sumAvg += avg;
        if (avg > worstAvg) { worstAvg = avg; worstName = kFactoryPresets[p].name; }
        worstBlock = std::max (worstBlock, wb);
    }
    const double mean = sumAvg / kNumFactoryPresets;
    std::printf ("\nvoice cap %d, eco %s: mean %.2f%%, heaviest preset %.2f%% (%s), worst p99 block %.2f%%\n", cap, eco ? "on" : "off", mean, worstAvg, worstName, worstBlock);
    std::printf ("Cortex-A17 estimate (x15 .. x25, SDK rule of thumb): mean %.0f-%.0f%%, heaviest %.0f-%.0f%%\n",
                 mean * 15, mean * 25, worstAvg * 15, worstAvg * 25);
    return 0;
}
