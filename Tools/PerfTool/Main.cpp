// zygote_perf - CPU cost of AvdaProcessor (docs/MEASUREMENT_PROTOCOL.md section 4.11).
// Prints a Markdown table: per-block median / 99th percentile time and real-time load (%) of one
// core, stereo, worst-case settings (Studio + de-ess + plosive cut + lift + auto gain + syllable
// and distance engines + proximity shelf + 20 ms lookahead + v0.3 breath control, room reduction,
// loudness target and true-peak limiter).

#include "DSP/AVDA/AvdaProcessor.h"
#include "DSP/Core/DspInfo.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

using namespace zygote::dsp;

int main()
{
    std::printf ("# zygote_perf (DSP %s)\n\n", DspInfo::versionString());
    std::printf ("| fs (Hz) | block | median per block (us) | p99 per block (us) | real-time load (%%) |\n|---|---|---|---|---|\n");

    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        for (int block : { 64, 256, 1024 })
        {
            AvdaParameters p = modeDefaults (AvdaMode::Studio);
            p.deEssDb = 6.0;
            p.plosiveCutDb = 9.0;
            p.liftDb = 4.0;
            p.autoGain = true;
            p.thresholdDb = -30.0;
            p.syllable = 0.8;
            p.distance = 0.8;
            p.proximityRestore = 0.5;
            p.lookaheadMs = 20.0;
            p.breathDb = 12.0;
            p.room = 0.5;
            p.loudnessTarget = 3;
            p.truePeak = true;
            AvdaProcessor proc;
            proc.setParameters (p);
            proc.prepare (fs, block, 2);

            const int seconds = 10;
            const int total = (int) fs * seconds;
            std::vector<float> l ((size_t) total), r ((size_t) total);
            std::mt19937 rng (1);
            std::normal_distribution<float> d (0.0f, 0.1f);
            for (int i = 0; i < total; ++i)
            {
                const float env = 0.5f + 0.5f * std::sin (2.0f * 3.14159f * 3.0f * (float) i / (float) fs);
                l[(size_t) i] = d (rng) * env;
                r[(size_t) i] = d (rng) * env;
            }

            std::vector<double> times;
            times.reserve ((size_t) (total / block + 1));
            for (int offset = 0; offset + block <= total; offset += block)
            {
                float* ch[2] = { l.data() + offset, r.data() + offset };
                const auto t0 = std::chrono::steady_clock::now();
                proc.process (ch, 2, block);
                const auto t1 = std::chrono::steady_clock::now();
                times.push_back (std::chrono::duration<double, std::micro> (t1 - t0).count());
            }
            std::vector<double> sorted = times;
            std::sort (sorted.begin(), sorted.end());
            const double median = sorted[sorted.size() / 2];
            const double p99 = sorted[(size_t) (0.99 * (double) (sorted.size() - 1))];
            double sum = 0.0;
            for (double t : times)
                sum += t;
            const double audioMicros = (double) times.size() * block / fs * 1.0e6;
            std::printf ("| %.0f | %d | %.1f | %.1f | %.2f |\n", fs, block, median, p99, 100.0 * sum / audioMicros);
        }
    }
    return 0;
}
