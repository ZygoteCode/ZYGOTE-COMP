// zygote_render - offline renderer driven by the Python measurement harness.
//
//   zygote_render --in in.wav --out out.wav --proc <A|Ap|B|C|D|E>
//                 [--set key=value ...] [--telemetry tel.npy [--telemetry-every N]]
//                 [--block N | --random-blocks SEED]
//                 [--take [--read key=value ...] [--timeline SAMPLE]]
//
// --take renders twice: a first pass reads the take (READ TAKE, with --read settings if they differ), the second plays
// it with its gains. --timeline: the host position of the first sample. --take-frames FILE writes what was read (raw
// dsp::TakeFrame rows) and stops there: for trying the solver without reading again.
//
// The telemetry .npy holds one row per sample (or every N-th sample); a sidecar <telemetry>.json lists the columns,
// the processor, the full settings and the DSP engine version, so every report is traceable.

#include "DSP/AVDA/AvdaProcessor.h"
#include "DSP/Core/DspInfo.h"
#include "DSP/Dynamics/BaselineCompressor.h"
#include "DSP/Take/TakeStore.h"
#include "WavFile.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>

using namespace zygote;

namespace
{
struct Options
{
    std::string in, out, proc = "B", telemetry, takeFrames;
    std::vector<std::pair<std::string, std::string>> sets, readSets;
    bool take = false;
    long long timeline = 0;
    int block = 512;
    int telemetryEvery = 1;
    bool randomBlocks = false;
    unsigned seed = 0;
};

void usage()
{
    std::fprintf (stderr,
                  "zygote_render (DSP %s)\n"
                  "usage: zygote_render --in in.wav --out out.wav --proc <avda|A|Ap|B|C|D|E>\n"
                  "                     [--set key=value ...] [--telemetry tel.npy [--telemetry-every N]]\n"
                  "                     [--block N | --random-blocks SEED]\n",
                  dsp::DspInfo::versionString());
}

bool parse (int argc, char** argv, Options& o)
{
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        auto next = [&]() -> std::string { return (i + 1 < argc) ? std::string (argv[++i]) : std::string(); };
        if (a == "--in") o.in = next();
        else if (a == "--out") o.out = next();
        else if (a == "--proc") o.proc = next();
        else if (a == "--telemetry") o.telemetry = next();
        else if (a == "--telemetry-every") o.telemetryEvery = std::max (1, std::atoi (next().c_str()));
        else if (a == "--block") o.block = std::max (1, std::atoi (next().c_str()));
        else if (a == "--random-blocks") { o.randomBlocks = true; o.seed = (unsigned) std::strtoul (next().c_str(), nullptr, 10); }
        else if (a == "--set" || a == "--read")
        {
            const std::string kv = next();
            const auto eq = kv.find ('=');
            if (eq == std::string::npos) return false;
            if (kv.substr (0, eq) == "take") { o.take = std::atoi (kv.substr (eq + 1).c_str()) != 0; continue; }
            (a == "--set" ? o.sets : o.readSets).emplace_back (kv.substr (0, eq), kv.substr (eq + 1));
        }
        else if (a == "--take") o.take = true;
        else if (a == "--take-frames") { o.take = true; o.takeFrames = next(); }
        else if (a == "--timeline") o.timeline = std::atoll (next().c_str());
        else if (a == "--help" || a == "-h") return false;
        else { std::fprintf (stderr, "unknown argument: %s\n", a.c_str()); return false; }
    }
    return ! o.in.empty() && ! o.out.empty();
}

bool configureBaseline (const Options& o, dsp::BaselineSettings& s, std::string& error)
{
    static const std::map<std::string, dsp::BaselineType> types {
        { "A", dsp::BaselineType::PeakDecoupled }, { "Ap", dsp::BaselineType::PeakBranching },
        { "B", dsp::BaselineType::Rms },           { "C", dsp::BaselineType::CrestAdaptive },
        { "D", dsp::BaselineType::DualRelease },   { "E", dsp::BaselineType::DualFrontEnd } };
    const auto t = types.find (o.proc);
    if (t == types.end()) { error = "unknown processor " + o.proc; return false; }
    s.type = t->second;

    const std::map<std::string, double*> fields {
        { "threshold", &s.thresholdDb },         { "ratio", &s.ratio },
        { "knee", &s.kneeDb },                   { "attack", &s.attackMs },
        { "release", &s.releaseMs },             { "rms", &s.rmsMs },
        { "makeup", &s.makeupDb },               { "slowAttack", &s.slowAttackMs },
        { "slowRelease", &s.slowReleaseMs },     { "crestTau", &s.crestTauMs },
        { "crestMaxAttack", &s.crestMaxAttackMs }, { "crestMaxRelease", &s.crestMaxReleaseMs },
        { "feSlowAttack", &s.feSlowAttackMs },   { "feSlowRelease", &s.feSlowReleaseMs },
        { "feRunning", &s.feRunningLevelMs },    { "feMargin", &s.feMarginDb },
        { "feFastAttack", &s.feFastAttackMs },   { "feFastRelease", &s.feFastReleaseMs },
        { "feGate", &s.feGateBelowThresholdDb }, { "hpf", &s.sidechainHpfHz } };
    for (const auto& [k, v] : o.sets)
    {
        const auto f = fields.find (k);
        if (f == fields.end()) { error = "unknown setting " + k; return false; }
        *f->second = std::strtod (v.c_str(), nullptr);
    }
    return true;
}

std::string baselineJson (const dsp::BaselineSettings& s)
{
    std::ostringstream j;
    j << "{\"threshold\":" << s.thresholdDb << ",\"ratio\":" << s.ratio << ",\"knee\":" << s.kneeDb
      << ",\"attack\":" << s.attackMs << ",\"release\":" << s.releaseMs << ",\"rms\":" << s.rmsMs
      << ",\"makeup\":" << s.makeupDb << ",\"slowAttack\":" << s.slowAttackMs << ",\"slowRelease\":" << s.slowReleaseMs
      << ",\"crestTau\":" << s.crestTauMs << ",\"crestMaxAttack\":" << s.crestMaxAttackMs
      << ",\"crestMaxRelease\":" << s.crestMaxReleaseMs << ",\"feSlowAttack\":" << s.feSlowAttackMs
      << ",\"feSlowRelease\":" << s.feSlowReleaseMs << ",\"feRunning\":" << s.feRunningLevelMs
      << ",\"feMargin\":" << s.feMarginDb << ",\"feFastAttack\":" << s.feFastAttackMs
      << ",\"feFastRelease\":" << s.feFastReleaseMs << ",\"feGate\":" << s.feGateBelowThresholdDb
      << ",\"hpf\":" << s.sidechainHpfHz << "}";
    return j.str();
}

bool configureAvda (const Options& o, dsp::AvdaParameters& p, double& frozenGr, std::string& error)
{
    // "defaults=<Mode>" first, so that explicit settings override the mode's suggested values.
    for (const auto& [k, v] : o.sets)
        if (k == "defaults")
        {
            bool found = false;
            for (int m = 0; m < dsp::kNumModes; ++m)
                if (v == dsp::modeName ((dsp::AvdaMode) m) || v == std::to_string (m))
                {
                    p = dsp::modeDefaults ((dsp::AvdaMode) m);
                    found = true;
                }
            if (! found) { error = "unknown mode " + v; return false; }
        }

    const std::map<std::string, double*> fields {
        { "amount", &p.amount },          { "threshold", &p.thresholdDb },     { "ratio", &p.ratio },
        { "knee", &p.kneeDb },            { "attack", &p.attackMs },           { "release", &p.releaseMs },
        { "ceiling", &p.peakCeilingDb },  { "articulation", &p.articulation }, { "sibilance", &p.sibilance },
        { "deEss", &p.deEssDb },          { "sibFreq", &p.sibilanceFreqHz },   { "plosive", &p.plosive },
        { "plosiveCut", &p.plosiveCutDb }, { "plosiveFreq", &p.plosiveFreqHz }, { "memory", &p.phraseMemory },
        { "lift", &p.liftDb },            { "hpf", &p.sidechainHpfHz },        { "inputGain", &p.inputGainDb },
        { "outputGain", &p.outputGainDb }, { "mix", &p.mix },                  { "frozenGr", &frozenGr },
        { "syllable", &p.syllable },      { "syllableTarget", &p.syllableTarget },
        { "syllableBoost", &p.syllableMaxBoostDb }, { "syllableCut", &p.syllableMaxCutDb },
        { "syllableSpeed", &p.syllableSpeedMs }, { "syllableSensitivity", &p.syllableSensitivityDb },
        { "syllableTolerance", &p.syllableToleranceDb }, { "distance", &p.distance },
        { "distanceMaxGain", &p.distanceMaxGainDb }, { "distanceResponse", &p.distanceResponseS },
        { "distanceGuard", &p.distanceGuard }, { "proximity", &p.proximityRestore },
        { "lookahead", &p.lookaheadMs }, { "breath", &p.breathDb }, { "room", &p.room },
        { "truePeakCeiling", &p.truePeakCeilingDb }, { "loudness", &p.loudness }, { "noiseGuard", &p.noiseGuard } };
    for (const auto& [k, v] : o.sets)
    {
        if (k == "defaults")
            continue;
        if (k == "mode")
        {
            bool found = false;
            for (int m = 0; m < dsp::kNumModes; ++m)
                if (v == dsp::modeName ((dsp::AvdaMode) m) || v == std::to_string (m))
                {
                    p.mode = (dsp::AvdaMode) m;
                    found = true;
                }
            if (! found) { error = "unknown mode " + v; return false; }
            continue;
        }
        if (k == "autoGain") { p.autoGain = std::atoi (v.c_str()) != 0; continue; }
        if (k == "character")
        {
            for (int t = 0; t < (int) dsp::CharacterType::Count; ++t)
                if (v == dsp::characterName ((dsp::CharacterType) t) || v == std::to_string (t))
                    p.character = (dsp::CharacterType) t;
            continue;
        }
        if (k == "drive") { p.drive = std::strtod (v.c_str(), nullptr); continue; }
        if (k == "bypass") { p.bypass = std::atoi (v.c_str()) != 0; continue; }
        if (k == "syllableContext") { p.syllableContext = std::atoi (v.c_str()); continue; }
        if (k == "loudnessTarget") { p.loudnessTarget = std::atoi (v.c_str()); continue; }
        if (k == "truePeak") { p.truePeak = std::atoi (v.c_str()) != 0; continue; }
        const auto f = fields.find (k);
        if (f == fields.end()) { error = "unknown AVDA setting " + k; return false; }
        *f->second = std::strtod (v.c_str(), nullptr);
    }
    return true;
}

std::string avdaJson (const dsp::AvdaParameters& p, double frozenGr)
{
    std::ostringstream j;
    j << "{\"mode\":\"" << dsp::modeName (p.mode) << "\",\"amount\":" << p.amount << ",\"threshold\":" << p.thresholdDb
      << ",\"ratio\":" << p.ratio << ",\"knee\":" << p.kneeDb << ",\"attack\":" << p.attackMs << ",\"release\":" << p.releaseMs
      << ",\"ceiling\":" << p.peakCeilingDb << ",\"articulation\":" << p.articulation << ",\"sibilance\":" << p.sibilance
      << ",\"deEss\":" << p.deEssDb << ",\"sibFreq\":" << p.sibilanceFreqHz << ",\"plosive\":" << p.plosive
      << ",\"plosiveCut\":" << p.plosiveCutDb << ",\"plosiveFreq\":" << p.plosiveFreqHz << ",\"memory\":" << p.phraseMemory
      << ",\"lift\":" << p.liftDb << ",\"hpf\":" << p.sidechainHpfHz << ",\"autoGain\":" << (p.autoGain ? 1 : 0)
      << ",\"inputGain\":" << p.inputGainDb << ",\"outputGain\":" << p.outputGainDb << ",\"mix\":" << p.mix
      << ",\"bypass\":" << (p.bypass ? 1 : 0) << ",\"frozenGr\":" << frozenGr
      << ",\"syllable\":" << p.syllable << ",\"syllableTarget\":" << p.syllableTarget
      << ",\"syllableBoost\":" << p.syllableMaxBoostDb << ",\"syllableCut\":" << p.syllableMaxCutDb
      << ",\"syllableSpeed\":" << p.syllableSpeedMs << ",\"syllableSensitivity\":" << p.syllableSensitivityDb
      << ",\"syllableContext\":" << p.syllableContext << ",\"syllableTolerance\":" << p.syllableToleranceDb
      << ",\"distance\":" << p.distance << ",\"distanceMaxGain\":" << p.distanceMaxGainDb
      << ",\"distanceResponse\":" << p.distanceResponseS << ",\"distanceGuard\":" << p.distanceGuard
      << ",\"proximity\":" << p.proximityRestore << ",\"lookahead\":" << p.lookaheadMs
      << ",\"breath\":" << p.breathDb << ",\"room\":" << p.room << ",\"loudnessTarget\":" << p.loudnessTarget
      << ",\"truePeak\":" << (p.truePeak ? 1 : 0) << ",\"truePeakCeiling\":" << p.truePeakCeilingDb
      << ",\"loudness\":" << p.loudness << ",\"noiseGuard\":" << p.noiseGuard << "}";
    return j.str();
}

/** Calls fn(offset, length) over the file in host-like blocks. */
void forEachBlock (int total, const Options& o, const std::function<void (int, int)>& fn)
{
    std::mt19937 rng (o.seed);
    std::uniform_int_distribution<int> dist (1, 2048);
    for (int offset = 0; offset < total;)
    {
        const int len = std::min (total - offset, o.randomBlocks ? dist (rng) : o.block);
        fn (offset, len);
        offset += len;
    }
}
} // namespace

int main (int argc, char** argv)
{
    Options o;
    if (! parse (argc, argv, o))
    {
        usage();
        return 2;
    }

    tools::AudioData audio;
    std::string error;
    if (! tools::readWav (o.in, audio, error))
    {
        std::fprintf (stderr, "error: %s\n", error.c_str());
        return 1;
    }

    const int numCh = audio.numChannels();
    const int total = audio.numSamples();
    std::vector<float*> ptrs ((std::size_t) numCh);

    if (o.proc == "avda")
    {
        if (numCh > dsp::AvdaProcessor::kMaxChannels)
        {
            std::fprintf (stderr, "error: AVDA supports mono and stereo only\n");
            return 2;
        }
        dsp::AvdaParameters params;
        double frozenGr = -1.0;
        if (! configureAvda (o, params, frozenGr, error))
        {
            std::fprintf (stderr, "error: %s\n", error.c_str());
            return 2;
        }
        // READ TAKE: a first pass over a copy of the audio, then its gains.
        std::unique_ptr<dsp::TakePlan> plan;
        if (o.take)
        {
            dsp::AvdaParameters readWith = params;
            double unused = -1.0;
            Options ro = o;
            ro.sets.insert (ro.sets.end(), o.readSets.begin(), o.readSets.end());
            if (! configureAvda (ro, readWith, unused, error))
            {
                std::fprintf (stderr, "error: %s\n", error.c_str());
                return 2;
            }
            dsp::AvdaProcessor reader;
            reader.setParameters (readWith);
            reader.prepare (audio.sampleRate, 4096, numCh);
            dsp::TakeQueue queue (4096);
            dsp::TakeStore store;
            store.beginReading (dsp::TakeSettings::from (readWith), (int) std::lround (0.010 * audio.sampleRate), audio.sampleRate);
            reader.setTakeQueue (&queue);
            auto copy = audio.channels;
            forEachBlock (total, o, [&] (int offset, int len) {
                for (int c = 0; c < numCh; ++c)
                    ptrs[(std::size_t) c] = copy[(std::size_t) c].data() + offset;
                reader.setTransport (true, o.timeline + offset);
                reader.process (ptrs.data(), numCh, len);
                for (dsp::TakeRow r; queue.pop (r);)
                    store.add (r);
            });
            if (! o.takeFrames.empty())
            {
                std::ofstream f (o.takeFrames, std::ios::binary);
                f.write (reinterpret_cast<const char*> (store.all().data()), (std::streamsize) (store.all().size() * sizeof (dsp::TakeFrame)));
                return f ? 0 : 1;
            }
            plan = store.solve (dsp::TakeSettings::from (params));
        }

        dsp::AvdaProcessor avda;
        avda.setParameters (params);
        avda.prepare (audio.sampleRate, 4096, numCh);
        avda.setFrozenGainReductionForTest (frozenGr);
        avda.setTakePlan (plan.get());

        // Telemetry rows: every sample, or every N-th one (a minute at 48 kHz is ~400 MB of full rows).
        const bool wanted = ! o.telemetry.empty();
        const int every = o.telemetryEvery;
        const int rows = wanted ? (total + every - 1) / every : 0;
        constexpr std::size_t cols = dsp::kTelNumColumns;
        std::vector<float> tel ((std::size_t) rows * cols, 0.0f), blockTel;
        forEachBlock (total, o, [&] (int offset, int len) {
            for (int c = 0; c < numCh; ++c)
                ptrs[(std::size_t) c] = audio.channels[(std::size_t) c].data() + offset;
            if (o.take)
                avda.setTransport (true, o.timeline + offset);
            if (! wanted)
            {
                avda.process (ptrs.data(), numCh, len);
                return;
            }
            blockTel.resize ((std::size_t) len * cols);
            avda.process (ptrs.data(), numCh, len, blockTel.data());
            for (int i = (every - offset % every) % every; i < len; i += every)
                std::copy_n (blockTel.data() + (std::size_t) i * cols, cols, tel.data() + (std::size_t) ((offset + i) / every) * cols);
        });

        if (! tools::writeWavFloat32 (o.out, audio, error))
        {
            std::fprintf (stderr, "error: %s\n", error.c_str());
            return 1;
        }
        if (! o.telemetry.empty())
        {
            if (! tools::writeNpyFloat32 (o.telemetry, tel, rows, dsp::kTelNumColumns, error))
            {
                std::fprintf (stderr, "error: %s\n", error.c_str());
                return 1;
            }
            std::ofstream meta (o.telemetry + ".json");
            // With lookahead the output (and the gain columns) lag the input and the analysis
            // columns by latency_samples.
            meta << "{\"dsp_version\":\"" << dsp::DspInfo::versionString() << "\",\"processor\":\"avda\",\"sample_rate\":"
                 << audio.sampleRate << ",\"latency_samples\":" << avda.getLatencySamples()
                 << ",\"telemetry_every\":" << every << ",\"columns\":[";
            for (int c = 0; c < dsp::kTelNumColumns; ++c)
                meta << (c ? "," : "") << "\"" << dsp::kTelemetryNames[(std::size_t) c] << "\"";
            meta << "],\"settings\":" << avdaJson (params, frozenGr) << "}\n";
        }
        return 0;
    }

    std::vector<float> gr ((std::size_t) total, 0.0f);
    dsp::BaselineSettings settings;
    if (! configureBaseline (o, settings, error))
    {
        std::fprintf (stderr, "error: %s\n", error.c_str());
        return 2;
    }

    dsp::BaselineCompressor comp;
    comp.setSettings (settings);
    comp.prepare (audio.sampleRate, numCh);

    forEachBlock (total, o, [&] (int offset, int len) {
        for (int c = 0; c < numCh; ++c)
            ptrs[(std::size_t) c] = audio.channels[(std::size_t) c].data() + offset;
        comp.process (ptrs.data(), numCh, len, gr.data() + offset);
    });

    if (! tools::writeWavFloat32 (o.out, audio, error))
    {
        std::fprintf (stderr, "error: %s\n", error.c_str());
        return 1;
    }

    if (! o.telemetry.empty())
    {
        if (! tools::writeNpyFloat32 (o.telemetry, gr, total, 1, error))
        {
            std::fprintf (stderr, "error: %s\n", error.c_str());
            return 1;
        }
        std::ofstream meta (o.telemetry + ".json");
        meta << "{\"dsp_version\":\"" << dsp::DspInfo::versionString() << "\",\"processor\":\"" << o.proc
             << "\",\"sample_rate\":" << audio.sampleRate << ",\"columns\":[\"gr_db\"],\"settings\":"
             << baselineJson (settings) << "}\n";
    }
    return 0;
}

