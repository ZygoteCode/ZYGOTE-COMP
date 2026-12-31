// zygote_assistant_exam - the assistant on the first 15 s of a voice, judged on the part it has not heard.
//
//   zygote_assistant_exam [--jobs N] voice.wav ...
//
// Every file goes through the capture of the plug-in (pauses longer than 0.7 s left out): 15 s for the assistant, the next
// 20 s for the exam. There its proposals are measured against the voice untouched, the defaults of the Studio mode, the rules
// of AUTO and the same recipes with the usual amount for everybody. Prints Markdown: the measures (mean over the voices)
// and, under each judge, the cost and how many voices the choice wins on.
#include "../RenderTool/WavFile.h"
#include "DSP/AVDA/AvdaProcessor.h"
#include "DSP/Assistant/Assistant.h"
#include "DSP/Assistant/VoiceCapture.h"

#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace zygote::dsp;

namespace
{
constexpr double kRestSeconds = 20.0, kLeastSeconds = 9.0;
constexpr int kKinds = Assistant::kNumKinds;
enum Column { Untouched, Defaults, Auto, Usual, Chosen, kColumns };

struct Result
{
    std::array<std::array<Assistant::Measures, kColumns>, kKinds> rest {};
    std::array<std::array<double, kColumns>, kKinds> cost {};
    std::array<bool, kKinds> made {};
};

/** The next `seconds` of voice from `at` on, as the plug-in would keep them. */
std::unique_ptr<VoiceCapture> hear (const std::vector<float>& x, double fs, std::size_t& at, double seconds)
{
    constexpr int block = 480;
    auto engine = std::make_unique<AvdaProcessor>();
    engine->prepare (fs, block, 1);
    auto kept = std::make_unique<VoiceCapture> (fs, 1, seconds);
    std::vector<float> work (block);
    for (; at + block <= x.size() && ! kept->isFull(); at += block)
    {
        const float* in[1] = { x.data() + at };
        kept->offer (in, 1, block);
        std::copy_n (in[0], block, work.data());
        float* ch[1] = { work.data() };
        engine->process (ch, 1, block);
        kept->keep (engine->getBlockTelemetry().active, block);
    }
    return kept;
}

bool examine (const std::string& file, Result& r)
{
    zygote::tools::AudioData wav;
    std::string error;
    if (! zygote::tools::readWav (file, wav, error) || wav.channels.empty())
    {
        std::fprintf (stderr, "%s: %s\n", file.c_str(), error.c_str());
        return false;
    }
    std::size_t at = 0;
    const auto first = hear (wav.channels[0], wav.sampleRate, at, Assistant::kListenSeconds), later = hear (wav.channels[0], wav.sampleRate, at, kRestSeconds);
    if (later->secondsKept() < kLeastSeconds)
    {
        std::fprintf (stderr, "%s: too short\n", file.c_str());
        return false;
    }
    const auto settings = modeDefaults (AvdaMode::Studio);
    const float *a[1] = { first->channel (0) }, *b[1] = { later->channel (0) };
    Assistant assistant, judge;
    assistant.prepare (a, 1, first->written(), wav.sampleRate, settings);
    judge.prepare (b, 1, later->written(), wav.sampleRate, settings);
    judge.listen();
    const std::atomic<bool> go { false };
    assistant.run ([] (int count, const std::function<void (int)>& body) { for (int i = 0; i < count; ++i) body (i); }, go);

    auto untouched = settings;
    untouched.amount = 0.0;
    const auto dry = judge.measure (untouched), defaults = judge.measure (settings), rules = judge.measure (assistant.autoSettings());
    for (int k = 0; k < kKinds; ++k)
    {
        const auto kind = (std::size_t) k;
        const auto& p = assistant.proposals()[kind];
        r.made[kind] = p.valid;
        r.rest[kind] = { dry, defaults, rules, judge.measure (assistant.settingsFor (k, Assistant::usualAmount (k))), p.valid ? judge.measure (p.parameters) : dry };
        for (int c = 0; c < kColumns; ++c)
            r.cost[kind][(std::size_t) c] = judge.cost (r.rest[kind][(std::size_t) c], k);
    }
    return true;
}
} // namespace

int main (int argc, char** argv)
{
    int jobs = 4;
    std::vector<std::string> files;
    for (int i = 1; i < argc; ++i)
        if (std::string (argv[i]) == "--jobs" && i + 1 < argc)
            jobs = std::max (1, std::atoi (argv[++i]));
        else
            files.push_back (argv[i]);
    if (files.empty())
    {
        std::printf ("usage: zygote_assistant_exam [--jobs N] voice.wav ...\n");
        return 2;
    }
    std::vector<Result> results;
    std::mutex lock;
    std::atomic<std::size_t> next { 0 };
    std::vector<std::thread> pool;
    for (int t = 0; t < jobs; ++t)
        pool.emplace_back ([&] {
            for (std::size_t i; (i = next++) < files.size();)
                if (Result r; examine (files[i], r))
                {
                    const std::lock_guard<std::mutex> l (lock);
                    results.push_back (r);
                }
        });
    for (auto& t : pool)
        t.join();
    const int n = (int) results.size();
    if (n == 0)
        return 1;

    const char* columns[] = { "untouched", "Studio defaults", "AUTO", "same amount for all", "chosen" };
    std::printf ("%d voices\n\n| on the rest of the take | made | uneven, dB | pumping, /s | background up, dB | crest, dB | reduction, dB |\n|---|---|---|---|---|---|---|\n", n);
    auto row = [&] (const std::string& name, int kind, int column) {
        double s[5] {};
        int made = 0;
        for (const auto& r : results)
            if (column != Chosen || r.made[(std::size_t) kind])
            {
                const auto& m = r.rest[(std::size_t) kind][(std::size_t) column];
                const double v[5] { m.spreadDb, m.pumping, m.liftDb, m.crestDb, m.meanReductionDb };
                for (int i = 0; i < 5; ++i)
                    s[i] += v[i];
                ++made;
            }
        const double k = 1.0 / std::max (1, made);
        std::printf ("| %s | %d of %d | %.2f | %.2f | %.1f | %.1f | %.1f |\n", name.c_str(), made, n, s[0] * k, s[1] * k, s[2] * k, s[3] * k, s[4] * k);
    };
    for (int c : { Untouched, Defaults, Auto })
        row (columns[c], 0, c);
    for (int k = 0; k < kKinds; ++k)
        row (Assistant::kindName (k), k, Chosen);

    std::printf ("\n| judge | untouched | Studio defaults | AUTO | same amount for all | chosen | chosen beats: untouched, AUTO, same for all |\n|---|---|---|---|---|---|---|\n");
    for (int k = 0; k < kKinds; ++k)
    {
        double s[kColumns] {};
        int wins[kColumns] {};
        for (const auto& r : results)
        {
            const auto& c = r.cost[(std::size_t) k];
            for (int i = 0; i < kColumns; ++i)
            {
                s[i] += c[(std::size_t) i] / n;
                wins[i] += c[Chosen] < c[(std::size_t) i] ? 1 : 0;
            }
        }
        std::printf ("| %s | %.2f | %.2f | %.2f | %.2f | **%.2f** | %d, %d, %d of %d |\n", Assistant::kindName (k), s[0], s[1], s[2], s[3], s[4], wins[Untouched], wins[Auto],
                     wins[Usual], n);
    }
    return 0;
}
