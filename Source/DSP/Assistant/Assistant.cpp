#include "DSP/Assistant/Assistant.h"

#include "DSP/AVDA/AvdaProcessor.h"
#include "DSP/Loudness/EarLoudness.h"
#include "DSP/Loudness/LoudnessModel.h"
#include "DSP/Take/TakeSolver.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <thread>

namespace zygote::dsp
{
namespace
{
    struct Range
    {
        double lo, hi;
        bool logarithmic;
    };
    // What is searched, over ranges in which a voice still sounds like one: an optimiser left alone goes to the
    // extremes of whatever it is judged by.
    constexpr Range kRanges[] = {
        { 1.0, 10.0, false },   // reduction of the loud syllables, dB (sets the threshold)
        { 1.5, 6.0, true },     // ratio
        { 2.0, 30.0, true },    // attack, ms
        { 60.0, 400.0, true },  // release, ms
        { 0.0, 0.8, false },    // syllable
        { 0.3, 0.9, false },    // phrase memory
        { 6.0, 18.0, false },   // peak ceiling, dB
        { 0.0, 1.0, false },    // smart loudness
    };
    constexpr int kPrimes[] = { 2, 3, 5, 7, 11, 13, 17, 19 };

    /** Prices of the three judges, in dB^2 of spread: per step of pumping and second, per dB^2 of lift beyond 1 dB, per dB
        of mean gain reduction, per dB of crest. */
    struct Judge
    {
        double pumping, lift, reduction, crest;
    };
    constexpr Judge kJudges[Assistant::kNumKinds] = { { 3.0, 0.5, 0.30, 0.0 }, { 1.0, 0.3, 0.05, 0.0 }, { 1.0, 0.2, 0.0, 0.8 } };
    constexpr double kEvenDb = 1.6;         // spread of a voice that needs no levelling
    constexpr double kGain = 0.9;           // a proposal costs at most this much of the untouched voice
    constexpr double kExplained = 0.8;      // share of the voice's own change that a gain may take back unheard

    double halton (int index, int prime) noexcept
    {
        double f = 1.0, r = 0.0;
        for (int i = index; i > 0; i /= prime)
        {
            f /= prime;
            r += f * (i % prime);
        }
        return r;
    }

    double percentile (std::vector<double> v, double p)
    {
        if (v.empty())
            return 0.0;
        const auto k = (std::size_t) std::lround (clamp01 (p) * (double) (v.size() - 1));
        std::nth_element (v.begin(), v.begin() + (std::ptrdiff_t) k, v.end());
        return v[k];
    }

    /** Halves the rate: 63-tap half-band low-pass (Kaiser, -80 dB), every second sample. */
    std::vector<float> halve (const std::vector<float>& x)
    {
        constexpr int half = 31;
        std::array<double, 2 * half + 1> h {};
        double sum = 0.0;
        auto bessel = [] (double a) {
            double s = 1.0, t = 1.0;
            for (int k = 1; k < 30; ++k)
            {
                t *= (a / (2.0 * k)) * (a / (2.0 * k));
                s += t;
            }
            return s;
        };
        for (int i = -half; i <= half; ++i)
        {
            const double w = bessel (8.0 * std::sqrt (1.0 - (double) (i * i) / ((half + 1.0) * (half + 1.0)))) / bessel (8.0);
            const double s = i == 0 ? 0.5 : std::sin (0.5 * kPi * i) / (kPi * i);
            h[(std::size_t) (i + half)] = w * s;
            sum += w * s;
        }
        std::vector<float> y (x.size() / 2);
        for (std::size_t n = 0; n < y.size(); ++n)
        {
            double s = 0.0;
            for (int i = -half; i <= half; ++i)
            {
                const auto k = (std::ptrdiff_t) (2 * n) + i;
                if (k >= 0 && k < (std::ptrdiff_t) x.size())
                    s += h[(std::size_t) (i + half)] * x[(std::size_t) k];
            }
            y[n] = (float) (s / sum);
        }
        return y;
    }

    std::string text (const char* format, double a, double b = 0.0)
    {
        char s[200];
        std::snprintf (s, sizeof (s), format, a, b);
        return s;
    }
} // namespace

const char* Assistant::kindName (int kind) noexcept
{
    constexpr const char* names[] = { "Natural", "Even", "Forward" };
    return kind >= 0 && kind < kNumKinds ? names[kind] : "";
}

double Assistant::progress() const noexcept
{
    return std::min (1.0, (double) done.load (std::memory_order_relaxed) / (double) (kWide + 3 * kLocal + 3));
}

//==================================================================================================
void Assistant::prepare (const float* const* audio, int numChannels, int numSamples, double sampleRate, const AvdaParameters& settings)
{
    fs = sampleRate;
    channels = std::clamp (numChannels, 1, 2);
    clean.assign ((std::size_t) channels, {});
    for (int c = 0; c < channels; ++c)
        clean[(std::size_t) c].assign (audio[c], audio[c] + numSamples);
    if (channels == 2 && clean[0] == clean[1])
    {
        clean.pop_back(); // the same on both sides: one is enough
        channels = 1;
    }
    while (fs > 64000.0)
    {
        for (auto& c : clean)
            c = halve (c);
        fs *= 0.5;
    }
    base = settings;
    base.bypass = base.delta = base.bypassMatch = base.externalSidechain = false;
    base.mix = 1.0;
    base.autoGain = false;
    base.truePeak = false;       // limiter and target come after what is judged here
    base.loudnessTarget = 0;
    base.lookaheadMs = 0.0;
    base.room = 0.0;
    base.outputGainDb = 0.0;
    base.noiseGuard = 1.0;
    needs = base;
    picks = {};
    mine = dry = {};
    found = {};
    done = 0;
}

/** One run over the recording to know the voice: loudness of every tick, what is voice and what is not, and what the
    detectors of the engine find. */
void Assistant::listen()
{
    AvdaParameters p = modeDefaults (base.mode);
    p.inputGainDb = base.inputGainDb;
    p.breathDb = 1.0;   // the breath detector only runs when it is asked for
    p.distance = 1.0;
    p.loudness = 0.0;
    p.lookaheadMs = 0.0;
    AvdaProcessor engine;
    engine.setParameters (p);
    const int tick = (int) std::lround (LoudnessModel::kTickSeconds * fs);
    engine.prepare (fs, tick, channels);
    EarLoudness ear;
    ear.prepare (fs);
    const auto samples = clean.empty() ? 0 : (int) clean[0].size();
    const int ticks = samples / tick;
    const double gain = dbToAmplitude (base.inputGainDb);
    std::vector<std::vector<float>> audio = clean;
    std::vector<float> telemetry ((std::size_t) tick * kTelNumColumns);
    std::vector<double> powers ((std::size_t) ticks, 0.0), breathLevels;
    std::array<KWeightingFilter, 2> weighting {};
    for (auto& k : weighting)
        k.prepare (fs);
    std::vector<std::uint8_t> usable ((std::size_t) ticks, 0), active ((std::size_t) ticks, 0);
    inputLoudness.assign ((std::size_t) ticks, -120.0);
    int clippedRun = 0;
    double breathing = 0.0, far = 0.0, voiced = 0.0;
    int breaths = 0;
    bool inBreath = false;
    double peak = 0.0;
    std::vector<double> deficits;
    for (int t = 0; t < ticks; ++t)
    {
        for (int i = 0; i < tick; ++i)
        {
            double f[2] {};
            for (int c = 0; c < channels; ++c)
            {
                f[c] = gain * clean[(std::size_t) c][(std::size_t) (t * tick + i)];
                const double k = weighting[(std::size_t) c].process (f[c]);
                powers[(std::size_t) t] += k * k / tick;
                peak = std::max (peak, std::abs (f[c]));
                clippedRun = std::abs (clean[(std::size_t) c][(std::size_t) (t * tick + i)]) >= 0.999f ? clippedRun + 1 : 0;
                found.clipped = found.clipped || clippedRun >= 3;
            }
            ear.push (f[0], f[1]);
        }
        const double l = ear.evaluate();
        if (t > 0)
            inputLoudness[(std::size_t) t - 1] = l; // the window is centred about one tick ago
        float* ch[2] {};
        for (int c = 0; c < channels; ++c)
            ch[c] = audio[(std::size_t) c].data() + t * tick;
        engine.process (ch, channels, tick, telemetry.data());
        const float* row = telemetry.data() + (std::size_t) (tick - 1) * kTelNumColumns;
        const bool pitched = row[kTelPeriodicity] >= 0.7f;
        active[(std::size_t) t] = row[kTelActivity] > 0.5f ? 1 : 0;
        usable[(std::size_t) t] = row[kTelActivity] > 0.5f && row[kTelConfPlosive] < 0.5f && (row[kTelLowLevel] < 0.5f || pitched) ? 1 : 0;
        if (row[kTelNucleus] > 0.5f)
        {
            voiced += LoudnessModel::kTickSeconds;
            if (t * LoudnessModel::kTickSeconds > kSettleSeconds)
            {
                deficits.push_back (row[kTelDistanceDeficit]);
                far += row[kTelDistanceDeficit] > 4.0f && row[kTelDistanceEffort] < 0.3f ? 1.0 : 0.0;
            }
        }
        const bool breath = row[kTelBreath] > 0.4f;
        if (breath)
        {
            breathing += LoudnessModel::kTickSeconds;
            breathLevels.push_back (powerToDb (powers[(std::size_t) t]));
            breaths += inBreath ? 0 : 1;
        }
        inBreath = breath;
    }
    found.voiceSeconds = voiced;
    found.peakDb = amplitudeToDb (peak);

    // Usual loudness of the voice, then what is voice and what is background at every tick.
    double usual = percentile (inputLoudness, 0.95) - 6.0;
    for (int pass = 0; pass < 6; ++pass)
    {
        double s = 0.0, w = 0.0;
        for (int t = 0; t < ticks; ++t)
            if (usable[(std::size_t) t])
            {
                const double k = LoudnessModel::presence (usual - inputLoudness[(std::size_t) t]);
                s += k * LoudnessModel::toSones (inputLoudness[(std::size_t) t]);
                w += k;
            }
        if (w > 0.0)
            usual = LoudnessModel::fromSones (s / w);
    }
    LoudnessMotion motion;
    voice.assign ((std::size_t) ticks, 0);
    quiet.assign ((std::size_t) ticks, 0);
    audibility.assign ((std::size_t) ticks, 0.0);
    int since = 1000;
    std::vector<double> quietPowers;
    for (int t = 0; t < ticks; ++t)
    {
        const auto i = (std::size_t) t;
        const double below = usual - inputLoudness[i];
        audibility[i] = LoudnessModel::audibility (below, motion.push (inputLoudness[i]));
        voice[i] = usable[i] && below < 16.0 ? 1 : 0;
        since = voice[i] ? 0 : since + 1;
        if (since > 15 && below > 18.0) // 150 ms after the last voice
        {
            quiet[i] = 1;
            quietPowers.push_back (powerToDb (powers[i]));
        }
    }
    inputLufs = TakeSolver::integratedLufs (powers);

    const double seconds = std::max (1.0, ticks * LoudnessModel::kTickSeconds), minutes = seconds / 60.0;
    const double voiceLevel = inputLufs + 0.691;
    if (! quietPowers.empty())
        found.backgroundDb = percentile (quietPowers, 0.4) - voiceLevel;
    if (! breathLevels.empty())
    {
        found.breathsPerMinute = breaths / minutes;
        found.breathDb = percentile (breathLevels, 0.5) - voiceLevel;
    }
    found.distanceShare = deficits.empty() ? 0.0 : far / (double) deficits.size();
    found.distanceDb = deficits.empty() ? 0.0 : percentile (deficits, 0.95);
    if (const auto& b = engine.getBlockTelemetry(); b.roomT60Confidence > 0.5f)
        found.roomT60 = b.roomT60;

    // How uneven the voice is as it stands (the spread of measure()).
    {
        double s = 0.0, q = 0.0, w = 0.0;
        for (int a = 0; a + 40 <= ticks; a += 5)
        {
            double n = 0.0;
            int k = 0;
            for (int t = a; t < a + 40; ++t)
                if (voice[(std::size_t) t])
                {
                    n += LoudnessModel::toSones (inputLoudness[(std::size_t) t]);
                    ++k;
                }
            if (k < 20)
                continue;
            const double l = LoudnessModel::fromSones (n / k);
            s += l;
            q += l * l;
            w += 1.0;
        }
        found.spreadDb = w > 1.0 ? std::sqrt (std::max (0.0, q / w - (s / w) * (s / w))) : 0.0;
    }

    // Phrases: stretches of voice with gaps shorter than 150 ms, at least 0.3 s long.
    std::vector<double> phrases;
    for (int t = 0; t < ticks;)
    {
        if (! voice[(std::size_t) t])
        {
            ++t;
            continue;
        }
        int end = t, last = t;
        double s = 0.0, w = 0.0;
        for (; end < ticks && end - last <= 15; ++end)
            if (voice[(std::size_t) end])
            {
                last = end;
                s += LoudnessModel::toSones (inputLoudness[(std::size_t) end]);
                w += 1.0;
            }
        if (w >= 30.0)
            phrases.push_back (LoudnessModel::fromSones (s / w));
        t = end;
    }
    found.phraseRangeDb = phrases.size() >= 3 ? percentile (phrases, 0.9) - percentile (phrases, 0.1) : 0.0;

    // The statistics and the rules of AUTO give what is not searched: de-ess, pops, side-chain filter, distance.
    VoiceStats stats;
    engine.getVoiceAnalyzer().readSnapshot (stats);
    const auto rules = recommendSettings (stats, base.mode);
    byRules = rules.parameters;
    byRules.inputGainDb = base.inputGainDb;
    found.popsPerMinute = rules.plosivesPerMinute;
    if (stats.sibilantTicks > 0)
        found.sibilanceDb = stats.sibilanceExcessSum / (double) stats.sibilantTicks;
    loudLevelDb = stats.activeTicks > 0 ? stats.levelPercentile (0.90) : -20.0;
    found.enoughVoice = found.voiceSeconds >= 3.0;

    needs = base;
    needs.kneeDb = std::max (base.kneeDb, 6.0);
    needs.deEssDb = rules.parameters.deEssDb;
    needs.sibilance = rules.parameters.sibilance;
    needs.plosive = rules.parameters.plosive;
    needs.plosiveCutDb = rules.parameters.plosiveCutDb;
    needs.sidechainHpfHz = rules.parameters.sidechainHpfHz;
    needs.articulation = modeDefaults (base.mode).articulation;
    needs.liftDb = 0.0;          // smart loudness lifts, with its guard
    needs.amount = 1.0;
    needs.syllableTarget = 0.5;
    needs.distance = rules.parameters.distance;
    needs.breathDb = 0.0;

    // Plain sentences.
    auto& out = found.lines;
    if (! found.enoughVoice)
    {
        out.push_back ("Too little voice in what was heard: play a passage with more singing or speech.");
        return;
    }
    if (found.spreadDb < kEvenDb)
        out.push_back (text ("The voice is already even: its loudness wanders by +-%.1f dB.", found.spreadDb));
    else if (found.phraseRangeDb >= 2.0)
        out.push_back (text ("Loudness wanders by +-%.1f dB; phrases differ by up to %.0f dB.", found.spreadDb, found.phraseRangeDb));
    else
        out.push_back (text ("Loudness wanders by +-%.1f dB, mostly inside the phrases.", found.spreadDb));
    if (found.backgroundDb > -119.0)
        out.push_back (found.backgroundDb > -40.0 ? text ("Background %.0f dB below the voice: it will be heard when the voice is lifted.", -found.backgroundDb)
                                                  : text ("Background %.0f dB below the voice: quiet.", -found.backgroundDb));
    if (found.breathsPerMinute >= 4.0 && found.breathDb > -27.0)
        out.push_back (text ("Breaths %.0f dB below the voice, about %.0f per minute.", -found.breathDb, found.breathsPerMinute));
    if (found.popsPerMinute > 1.0)
        out.push_back (text ("About %.0f pops per minute.", found.popsPerMinute));
    if (needs.deEssDb > 1.0)
        out.push_back (text ("Sibilants stand out: up to %.0f dB of de-essing.", needs.deEssDb));
    if (found.distanceShare > 0.05)
        out.push_back (text ("Part of the voice sounds farther from the microphone, up to %.0f dB lower.", found.distanceDb));
    if (found.roomT60 > 0.35)
        out.push_back (text ("The room is heard (about %.1f s): Room with LOOKAHEAD 20 ms can help.", found.roomT60));
    if (found.clipped)
        out.push_back ("The recording is clipped: lower the microphone gain, dynamics cannot repair it.");
}

//==================================================================================================
AvdaParameters Assistant::settingsAt (const Point& u) const
{
    std::array<double, kDims> v {};
    for (int d = 0; d < kDims; ++d)
    {
        const auto& r = kRanges[d];
        const double t = clamp01 (u[(std::size_t) d]);
        v[(std::size_t) d] = r.logarithmic ? r.lo * std::pow (r.hi / r.lo, t) : r.lo + t * (r.hi - r.lo);
    }
    AvdaParameters p = needs;
    p.ratio = v[1];
    p.thresholdDb = std::clamp (loudLevelDb - v[0] / std::max (1.0 - 1.0 / v[1], 0.05), -60.0, -6.0);
    p.attackMs = v[2];
    p.releaseMs = v[3];
    p.syllable = v[4] < 0.05 ? 0.0 : v[4];
    p.phraseMemory = v[5];
    p.peakCeilingDb = v[6];
    p.loudness = v[7] < 0.05 ? 0.0 : v[7];
    return p;
}

Assistant::Measures Assistant::measure (const AvdaParameters& p) const
{
    Measures m;
    const int tick = (int) std::lround (LoudnessModel::kTickSeconds * fs);
    const int ticks = (int) inputLoudness.size();
    if (ticks < 100)
        return m;
    AvdaProcessor engine;
    engine.setParameters (p);
    engine.prepare (fs, tick, channels);
    EarLoudness ear;
    ear.prepare (fs);
    auto audio = clean;
    std::array<KWeightingFilter, 2> weighting {};
    for (auto& k : weighting)
        k.prepare (fs);
    std::vector<double> loud ((std::size_t) ticks, -120.0), gains ((std::size_t) ticks, 0.0), powers ((std::size_t) ticks, 0.0), peaks ((std::size_t) ticks, 0.0);
    double reduction = 0.0;
    for (int t = 0; t < ticks; ++t)
    {
        float* ch[2] {};
        for (int c = 0; c < channels; ++c)
            ch[c] = audio[(std::size_t) c].data() + t * tick;
        engine.process (ch, channels, tick);
        const auto& b = engine.getBlockTelemetry();
        gains[(std::size_t) t] = b.totalGainDb + b.targetGainDb - b.noiseGuardDb;
        if (voice[(std::size_t) t])
            reduction += b.grBroadbandMax * p.amount;
        for (int i = 0; i < tick; ++i)
        {
            double f[2] {};
            for (int c = 0; c < channels; ++c)
            {
                f[c] = ch[c][i];
                const double k = weighting[(std::size_t) c].process (f[c]);
                powers[(std::size_t) t] += k * k / tick;
                peaks[(std::size_t) t] = std::max (peaks[(std::size_t) t], std::abs (f[c]));
            }
            ear.push (f[0], f[1]);
        }
        const double l = ear.evaluate();
        if (t > 0)
            loud[(std::size_t) t - 1] = l;
    }

    const int from = std::min ((int) (kSettleSeconds / LoudnessModel::kTickSeconds), ticks / 4), middle = (from + ticks) / 2;
    // Spread: loudness of 400 ms windows with at least half of voice, every 50 ms.
    std::array<double, 3> s {}, q {}, w {};
    for (int a = from; a + 40 <= ticks; a += 5)
    {
        double n = 0.0;
        int k = 0;
        for (int t = a; t < a + 40; ++t)
            if (voice[(std::size_t) t])
            {
                n += LoudnessModel::toSones (loud[(std::size_t) t]);
                ++k;
            }
        if (k < 20)
            continue;
        const double l = LoudnessModel::fromSones (n / k);
        for (const std::size_t h : { (std::size_t) 0, (std::size_t) (a + 20 < middle ? 1 : 2) })
        {
            s[h] += l;
            q[h] += l * l;
            w[h] += 1.0;
        }
    }
    if (w[0] < 20.0)
        return m;
    auto deviation = [&] (std::size_t h) { return w[h] > 1.0 ? std::sqrt (std::max (0.0, q[h] / w[h] - (s[h] / w[h]) * (s[h] / w[h]))) : 0.0; };
    m.spreadDb = deviation (0);
    m.halfSpreadDb = { deviation (1), deviation (2) };

    double voiceGain = 0.0, voiceTicks = 0.0, quietGain = 0.0, quietTicks = 0.0;
    std::array<double, 2> action {}, spoken {};
    for (int t = from; t < ticks; ++t)
    {
        const auto i = (std::size_t) t;
        const std::size_t half = t < middle ? 0 : 1;
        const double move = gains[i] - gains[i - 3], own = inputLoudness[i] - inputLoudness[i - 3];
        const double unexplained = std::max (0.0, std::abs (move) - (move * own < 0.0 ? kExplained * std::abs (own) : 0.0));
        action[half] += audibility[i] * unexplained / (3.0 * LoudnessModel::kNoticedDb);
        if (voice[i])
        {
            voiceGain += gains[i];
            voiceTicks += 1.0;
            spoken[half] += LoudnessModel::kTickSeconds;
        }
        else if (quiet[i])
        {
            quietGain += gains[i];
            quietTicks += 1.0;
        }
    }
    m.pumping = (action[0] + action[1]) / std::max (voiceTicks * LoudnessModel::kTickSeconds, 0.1);
    m.halfPumping = { action[0] / std::max (spoken[0], 0.1), action[1] / std::max (spoken[1], 0.1) };
    m.liftDb = quietTicks >= 20.0 && voiceTicks > 0.0 ? quietGain / quietTicks - voiceGain / voiceTicks : 0.0;
    m.loudnessLufs = TakeSolver::integratedLufs (std::span<const double> (powers).subspan ((std::size_t) from));
    std::vector<double> tops;
    for (int a = from; a + 5 <= ticks; a += 5)
        if (voice[(std::size_t) a + 2])
            tops.push_back (amplitudeToDb (*std::max_element (peaks.begin() + a, peaks.begin() + a + 5)));
    m.crestDb = percentile (tops, 0.95) - m.loudnessLufs;
    m.meanReductionDb = voiceTicks > 0.0 ? reduction / std::max (1.0, (double) std::count (voice.begin(), voice.end(), (std::uint8_t) 1)) : 0.0;
    m.valid = std::isfinite (m.loudnessLufs);
    return m;
}

double Assistant::cost (const Measures& m, int kind, int half) noexcept
{
    const auto& j = kJudges[kind];
    const double spread = half < 0 ? m.spreadDb : m.halfSpreadDb[(std::size_t) half];
    const double pumping = half < 0 ? m.pumping : m.halfPumping[(std::size_t) half];
    const double lift = std::max (0.0, m.liftDb - 1.0);
    return spread * spread + j.pumping * pumping + j.lift * lift * lift + j.reduction * m.meanReductionDb + j.crest * m.crestDb;
}

int Assistant::choose (const std::vector<Tried>& all, int kind)
{
    int best = -1;
    double least = 1.0e9;
    for (int i = 0; i < (int) all.size(); ++i)
    {
        const auto& m = all[(std::size_t) i].m;
        if (! m.valid)
            continue;
        // The whole and its worse half count alike: what only helps one passage is no setting for a voice.
        const double c = cost (m, kind, -1) + std::max (cost (m, kind, 0), cost (m, kind, 1));
        if (c < least)
        {
            least = c;
            best = i;
        }
    }
    return best;
}

AvdaParameters Assistant::finished (const Point& u, const Measures& m, int kind) const
{
    auto p = settingsAt (u);
    // Breaths come up when the voice is levelled: lowered a little more the firmer the hand.
    if (found.breathsPerMinute >= 4.0 && found.breathDb > -27.0)
        p.breathDb = std::clamp (0.6 * (found.breathDb + 27.0) + 2.0 * kind + std::max (0.0, m.liftDb), 2.0, 12.0);
    // The loudness stays where it was, so that the proposals are compared by ear and not by level.
    if (std::isfinite (inputLufs) && std::isfinite (m.loudnessLufs))
        p.outputGainDb = std::clamp (inputLufs - m.loudnessLufs, -18.0, 18.0);
    auto rounded = [] (double x, double step) { return std::round (x / step) * step; };
    p.thresholdDb = rounded (p.thresholdDb, 0.5);
    p.ratio = rounded (p.ratio, 0.1);
    p.attackMs = rounded (p.attackMs, p.attackMs < 10.0 ? 0.1 : 1.0);
    p.releaseMs = rounded (p.releaseMs, 5.0);
    p.syllable = rounded (p.syllable, 0.01);
    p.phraseMemory = rounded (p.phraseMemory, 0.01);
    p.loudness = rounded (p.loudness, 0.01);
    p.peakCeilingDb = rounded (p.peakCeilingDb, 0.5);
    p.breathDb = rounded (p.breathDb, 0.5);
    p.deEssDb = rounded (p.deEssDb, 0.5);
    p.outputGainDb = rounded (p.outputGainDb, 0.1);
    return p;
}

bool Assistant::run (int threads, const std::atomic<bool>& cancel)
{
    done = 0;
    listen();
    ++done;
    if (! found.enoughVoice)
        return ! cancel.load();

    auto measureAll = [&] (const std::vector<AvdaParameters>& list) {
        std::vector<Measures> out (list.size());
        std::atomic<int> next { 0 };
        auto work = [&] {
            for (int i; (i = next++) < (int) list.size();)
            {
                if (cancel.load())
                    return;
                out[(std::size_t) i] = measure (list[(std::size_t) i]);
                ++done;
            }
        };
        std::vector<std::thread> pool;
        for (int t = 1; t < std::max (1, threads); ++t)
            pool.emplace_back (work);
        work();
        for (auto& t : pool)
            t.join();
        return out;
    };

    AvdaParameters untouchedSettings = base;
    untouchedSettings.amount = 0.0;
    untouchedSettings.loudness = 0.0;
    std::vector<AvdaParameters> list { untouchedSettings, base };
    std::vector<Tried> tried;
    for (int i = 1; i <= kWide; ++i)
    {
        Tried t;
        for (int d = 0; d < kDims; ++d)
            t.at[(std::size_t) d] = halton (i, kPrimes[d]);
        tried.push_back (t);
        list.push_back (settingsAt (t.at));
    }
    auto results = measureAll (list);
    if (cancel.load())
        return false;
    dry = results[0];
    mine = results[1];
    for (std::size_t i = 0; i < tried.size(); ++i)
        tried[i].m = results[i + 2];

    // Around each pick, eight more within about a tenth of every range.
    std::vector<Tried> local;
    list.clear();
    for (int kind = 0; kind < kNumKinds; ++kind)
    {
        const int best = choose (tried, kind);
        if (best < 0)
            continue;
        for (int i = 1; i <= kLocal; ++i)
        {
            Tried t;
            for (int d = 0; d < kDims; ++d)
                t.at[(std::size_t) d] = clamp01 (tried[(std::size_t) best].at[(std::size_t) d] + 0.24 * (halton (100 + 10 * kind + i, kPrimes[d]) - 0.5));
            local.push_back (t);
            list.push_back (settingsAt (t.at));
        }
    }
    results = measureAll (list);
    if (cancel.load())
        return false;
    for (std::size_t i = 0; i < local.size(); ++i)
    {
        local[i].m = results[i];
        tried.push_back (local[i]);
    }

    for (int kind = 0; kind < kNumKinds; ++kind)
    {
        const int best = choose (tried, kind);
        if (best < 0)
            continue;
        const auto& t = tried[(std::size_t) best];
        bool worth = true;
        for (int half : { -1, 0, 1 })
            worth = worth && cost (t.m, kind, half) < kGain * cost (dry, kind, half);
        for (const auto& p : picks) // the same thing under another name
            worth = worth && ! (p.valid && std::abs (p.measures.spreadDb - t.m.spreadDb) < 0.1 && std::abs (p.measures.crestDb - t.m.crestDb) < 0.4
                                && std::abs (p.measures.pumping - t.m.pumping) < 0.1);
        if (! worth)
            continue;
        auto& pick = picks[(std::size_t) kind];
        pick.parameters = finished (t.at, t.m, kind);
        pick.measures = t.m;
        pick.valid = true;
    }
    if (std::none_of (picks.begin(), picks.end(), [] (const Proposal& p) { return p.valid; }))
        found.lines.push_back ("No setting was clearly better than the voice as it is: it can stay.");
    done = kWide + 3 * kLocal + 3;
    return true;
}

} // namespace zygote::dsp
