#include "DSP/Assistant/Assistant.h"

#include "DSP/AVDA/AvdaProcessor.h"
#include "DSP/Loudness/EarLoudness.h"
#include "DSP/Loudness/LoudnessModel.h"
#include "DSP/Take/TakeSolver.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

namespace zygote::dsp
{
namespace
{
    /** Everything of a kind but how much. The amount is the reduction of the 90th percentile of the level: the least and
        the most that are tried, the one that suits most voices, and how far the one found on 15 s is followed from there
        (what paid on the rest of the takes of 27 voices). Attack and release are those of the mode, scaled: the measures
        say nothing about them. */
    struct Recipe
    {
        double ratio, syllable, memory, ceilingDb, loudness, times;
        double leastDb, mostDb, usualDb, trust;
    };
    constexpr Recipe kRecipes[Assistant::kNumKinds] = { { 4.0, 0.00, 0.65, 14.0, 0.7, 1.4, 1.0, 7.0, 2.5, 0.25 },
                                                        { 4.5, 0.30, 0.65, 13.0, 1.0, 1.0, 2.0, 10.0, 5.2, 0.6 },
                                                        { 4.5, 0.35, 0.65, 8.0, 1.0, 0.7, 3.0, 12.0, 6.6, 0.7 } };

    /** Prices of the three judges, in dB^2 of spread: per step of pumping and second, per dB^2 of background brought up, per
        dB of mean gain reduction, per dB of crest. A design choice: no listening test stands behind them. */
    struct Judge
    {
        double pumping, lift, reduction, crest;
    };
    constexpr Judge kJudges[Assistant::kNumKinds] = { { 6.0, 0.40, 0.50, 0.0 }, { 3.0, 0.15, 0.10, 0.0 }, { 2.0, 0.10, 0.0, 0.8 } };
    constexpr double kEvenDb = 1.6;         // spread of a voice that needs no levelling
    constexpr double kWorth = 0.97;         // a proposal costs at most this much of the untouched voice
    constexpr double kUnheardDb = 50.0;     // a background this far below the voice is not heard
    constexpr double kMostPopsPerMinute = 30.0;
    constexpr double kExplained = 0.8;      // share of the voice's own change that a gain may take back unheard
    constexpr int kOwnTicks = 10;           // ... within 100 ms: a gain follows the voice with a delay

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

    /** Where between lo and hi the parabola that fits the points best is lowest; the lowest point itself when they do not
        bend upwards, `otherwise` without points. */
    double lowestOfParabola (const std::vector<double>& x, const std::vector<double>& y, double lo, double hi, double otherwise)
    {
        if (x.empty())
            return otherwise;
        const double at = x[(std::size_t) (std::min_element (y.begin(), y.end()) - y.begin())];
        if (x.size() < 4)
            return at;
        // Least squares for y = a + b x + c x^2.
        double s[5] {}, t[3] {};
        for (std::size_t i = 0; i < x.size(); ++i)
        {
            double p = 1.0;
            for (int k = 0; k < 5; ++k, p *= x[i])
            {
                s[k] += p;
                if (k < 3)
                    t[k] += p * y[i];
            }
        }
        auto det = [] (double a, double b, double c, double d, double e, double f, double g, double h, double i) {
            return a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
        };
        const double whole = det (s[0], s[1], s[2], s[1], s[2], s[3], s[2], s[3], s[4]);
        if (std::abs (whole) < 1.0e-12)
            return at;
        const double b = det (s[0], t[0], s[2], s[1], t[1], s[3], s[2], t[2], s[4]) / whole,
                     c = det (s[0], s[1], t[0], s[1], s[2], t[1], s[2], s[3], t[2]) / whole;
        return c > 1.0e-6 ? std::clamp (-0.5 * b / c, lo, hi) : at;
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
    return std::min (1.0, (double) done.load (std::memory_order_relaxed) / (double) toDo.load (std::memory_order_relaxed));
}

void Assistant::forgetAudio()
{
    clean.clear();
    clean.shrink_to_fit();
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
    users = base = settings;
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
    const auto engineOwner = std::make_unique<AvdaProcessor>();
    auto& engine = *engineOwner;
    engine.setParameters (p);
    const int tick = (int) std::lround (LoudnessModel::kTickSeconds * fs);
    engine.prepare (fs, tick, channels);
    EarLoudness ear;
    ear.prepare (fs);
    const auto samples = clean.empty() ? 0 : (int) clean[0].size();
    const int ticks = samples / tick;
    const double gain = dbToAmplitude (base.inputGainDb);
    std::array<std::vector<float>, 2> audio;
    for (auto& a : audio)
        a.resize ((std::size_t) tick);
    std::vector<float> telemetry ((std::size_t) tick * kTelNumColumns);
    std::vector<double> powers ((std::size_t) ticks, 0.0), breathLevels;
    std::array<KWeightingFilter, 2> weighting {};
    for (auto& k : weighting)
        k.prepare (fs);
    std::vector<std::uint8_t> usable ((std::size_t) ticks, 0);
    inputLoudness.assign ((std::size_t) ticks, -120.0);
    std::array<int, 2> clippedRun {};
    double far = 0.0, voiced = 0.0;
    int breaths = 0;
    bool inBreath = false;
    std::vector<double> deficits;
    // Twice round: the first time the detectors learn the voice and its background, the second time they are read.
    for (int step = -ticks; step < ticks; ++step)
    {
        const int t = step < 0 ? step + ticks : step;
        if (isCancelled())
            return;
        if (step == 0)
        {
            engine.resetVoiceStatistics();
            std::fill (powers.begin(), powers.end(), 0.0);
        }
        for (int i = 0; i < tick; ++i)
        {
            double f[2] {};
            for (int c = 0; c < channels; ++c)
            {
                f[c] = gain * clean[(std::size_t) c][(std::size_t) (t * tick + i)];
                const double k = weighting[(std::size_t) c].process (f[c]);
                powers[(std::size_t) t] += k * k / tick;
                auto& run = clippedRun[(std::size_t) c];
                run = std::abs (clean[(std::size_t) c][(std::size_t) (t * tick + i)]) >= 0.999f ? run + 1 : 0;
                found.clipped = found.clipped || run >= 3;
            }
            ear.push (f[0], f[1]);
        }
        const double l = ear.evaluate();
        float* ch[2] {};
        for (int c = 0; c < channels; ++c)
        {
            ch[c] = audio[(std::size_t) c].data();
            std::copy_n (clean[(std::size_t) c].begin() + t * tick, tick, ch[c]);
        }
        engine.process (ch, channels, tick, telemetry.data());
        if (step < 0)
            continue;
        if (t > 0)
            inputLoudness[(std::size_t) t - 1] = l; // the window is centred about one tick ago
        const float* row = telemetry.data() + (std::size_t) (tick - 1) * kTelNumColumns;
        const bool pitched = row[kTelPeriodicity] >= 0.7f;
        usable[(std::size_t) t] = row[kTelActivity] > 0.5f && row[kTelConfPlosive] < 0.5f && (row[kTelLowLevel] < 0.5f || pitched) ? 1 : 0;
        if (row[kTelNucleus] > 0.5f)
        {
            voiced += LoudnessModel::kTickSeconds;
            deficits.push_back (row[kTelDistanceDeficit]);
            far += row[kTelDistanceDeficit] > 4.0f && row[kTelDistanceEffort] < 0.3f ? 1.0 : 0.0;
        }
        const bool breath = row[kTelBreath] > 0.4f;
        if (breath)
        {
            breathLevels.push_back (powerToDb (powers[(std::size_t) t]));
            breaths += inBreath ? 0 : 1;
        }
        inBreath = breath;
    }
    found.voiceSeconds = voiced;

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
    loudLevelDb = stats.activeTicks > 0 ? stats.levelPercentile (0.90) : -20.0;
    found.enoughVoice = found.voiceSeconds >= 3.0;

    needs = base;
    needs.kneeDb = std::max (base.kneeDb, 6.0);
    needs.deEssDb = rules.parameters.deEssDb;
    needs.sibilance = rules.parameters.sibilance;
    // Nobody pops more often than every other second: a low voice is taken for pops there, and gets the mode's protection.
    if (found.popsPerMinute > kMostPopsPerMinute)
        found.popsPerMinute = 0.0;
    const auto& pops = found.popsPerMinute > 0.0 ? rules.parameters : modeDefaults (base.mode);
    needs.plosive = pops.plosive;
    needs.plosiveCutDb = pops.plosiveCutDb;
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
        out.push_back (found.backgroundDb > -40.0 ? text ("Background %.0f dB below the voice: heard when the voice is lifted.", -found.backgroundDb)
                                                  : text ("Background %.0f dB below the voice: quiet.", -found.backgroundDb));
    if (found.breathsPerMinute >= 4.0 && found.breathDb > -27.0)
        out.push_back (text ("Breaths %.0f dB below the voice.", -found.breathDb));
    if (found.popsPerMinute > 1.0)
        out.push_back (text ("About %.0f pops per minute.", found.popsPerMinute));
    if (needs.deEssDb > 1.0)
        out.push_back (text ("Sibilants stand out: up to %.0f dB of de-essing.", needs.deEssDb));
    if (found.distanceShare > 0.05)
        out.push_back (text ("Some passages sound as if farther from the microphone, up to %.0f dB lower.", found.distanceDb));
    if (found.roomT60 > 0.35)
        out.push_back (text ("The room is heard (about %.1f s): ROOM with LOOKAHEAD 20 ms can help.", found.roomT60));
    if (found.clipped)
        out.push_back ("The recording is clipped: lower the microphone gain, dynamics cannot repair it.");
    if (found.phraseRangeDb >= 5.0)
        out.push_back ("READ TAKE (page TAKE) can bring the phrases together from their first syllable.");
}

//==================================================================================================
double Assistant::usualAmount (int kind) noexcept { return kRecipes[kind].usualDb; }

AvdaParameters Assistant::settingsFor (int kind, double reductionDb) const
{
    const auto& r = kRecipes[kind];
    const auto mode = modeDefaults (base.mode);
    AvdaParameters p = needs;
    p.ratio = r.ratio;
    p.thresholdDb = std::clamp (loudLevelDb - reductionDb / (1.0 - 1.0 / r.ratio), -60.0, -6.0);
    p.attackMs = std::clamp (mode.attackMs * r.times, 2.0, 30.0);
    p.releaseMs = std::clamp (mode.releaseMs * r.times, 50.0, 400.0);
    p.peakCeilingDb = r.ceilingDb;
    p.syllable = r.syllable;
    p.phraseMemory = r.memory;
    p.loudness = r.loudness;
    return p;
}

Assistant::Measures Assistant::measure (const AvdaParameters& p) const
{
    Measures m;
    const int tick = (int) std::lround (LoudnessModel::kTickSeconds * fs);
    const int ticks = (int) inputLoudness.size();
    if (ticks < 100 || clean.empty())
        return m;
    const auto engine = std::make_unique<AvdaProcessor>();
    engine->setParameters (p);
    engine->prepare (fs, tick, channels);
    EarLoudness ear;
    ear.prepare (fs);
    std::array<std::vector<float>, 2> audio;
    for (auto& a : audio)
        a.resize ((std::size_t) tick);
    std::array<KWeightingFilter, 2> weighting {};
    for (auto& k : weighting)
        k.prepare (fs);
    std::vector<double> loud ((std::size_t) ticks, -120.0), gains ((std::size_t) ticks, 0.0), powers ((std::size_t) ticks, 0.0), peaks ((std::size_t) ticks, 0.0);
    std::vector<double> breathing ((std::size_t) ticks, 0.0);
    double reduction = 0.0;
    // The recording is heard in a circle: its last seconds first, so that the engine knows the voice as it does in use.
    for (int step = -std::min (ticks, (int) (kWarmSeconds / LoudnessModel::kTickSeconds)); step < ticks; ++step)
    {
        const int t = step < 0 ? step + ticks : step;
        const auto now = (std::size_t) t;
        if (isCancelled())
            return m;
        float* ch[2] {};
        for (int c = 0; c < channels; ++c)
        {
            ch[c] = audio[(std::size_t) c].data();
            std::copy_n (clean[(std::size_t) c].begin() + t * tick, tick, ch[c]);
        }
        engine->process (ch, channels, tick);
        double power = 0.0, top = 0.0;
        for (int i = 0; i < tick; ++i)
        {
            double f[2] {};
            for (int c = 0; c < channels; ++c)
            {
                f[c] = ch[c][i];
                const double k = weighting[(std::size_t) c].process (f[c]);
                power += k * k / tick;
                top = std::max (top, std::abs (f[c]));
            }
            ear.push (f[0], f[1]);
        }
        const double l = ear.evaluate();
        if (step < 0)
            continue;
        const auto& b = engine->getBlockTelemetry();
        gains[now] = b.totalGainDb + b.targetGainDb - b.noiseGuardDb;
        breathing[now] = b.grBreathMax;
        powers[now] = power;
        peaks[now] = top;
        if (voice[now])
            reduction += b.grBroadbandMax * p.amount;
        if (t > 0)
            loud[now - 1] = l;
    }

    // Spread: loudness of 400 ms windows with at least half of voice, every 50 ms.
    double s = 0.0, q = 0.0, w = 0.0;
    for (int a = 0; a + 40 <= ticks; a += 5)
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
        s += l;
        q += l * l;
        w += 1.0;
    }
    if (w < 20.0)
        return m;
    m.spreadDb = std::sqrt (std::max (0.0, q / w - (s / w) * (s / w)));

    double voiceGain = 0.0, voiceTicks = 0.0, quietGain = 0.0, quietTicks = 0.0, action = 0.0;
    for (int t = 0; t < ticks; ++t)
    {
        const auto i = (std::size_t) t;
        if (t >= kOwnTicks)
        {
            // Lowered breaths are meant to be lowered: only the gain on the voice is judged.
            const double move = gains[i] + breathing[i] - gains[i - 3] - breathing[i - 3];
            double own = 0.0; // the largest change the other way that the voice made in the last 100 ms
            for (int k = 1; k <= kOwnTicks; ++k)
                own = std::max (own, move < 0.0 ? inputLoudness[i] - inputLoudness[i - (std::size_t) k] : inputLoudness[i - (std::size_t) k] - inputLoudness[i]);
            action += audibility[i] * std::max (0.0, std::abs (move) - kExplained * own) / (3.0 * LoudnessModel::kNoticedDb);
        }
        if (voice[i])
        {
            voiceGain += gains[i];
            voiceTicks += 1.0;
        }
        else if (quiet[i])
        {
            quietGain += gains[i];
            quietTicks += 1.0;
        }
    }
    m.pumping = action / std::max (voiceTicks * LoudnessModel::kTickSeconds, 0.1);
    m.liftDb = quietTicks >= 20.0 && voiceTicks > 0.0 ? quietGain / quietTicks - voiceGain / voiceTicks : 0.0;
    m.loudnessLufs = TakeSolver::integratedLufs (powers);
    std::vector<double> tops;
    for (int a = 0; a + 5 <= ticks; a += 5)
        if (voice[(std::size_t) a + 2])
            tops.push_back (amplitudeToDb (*std::max_element (peaks.begin() + a, peaks.begin() + a + 5)));
    m.crestDb = percentile (tops, 0.95) - m.loudnessLufs;
    m.meanReductionDb = voiceTicks > 0.0 ? reduction / std::max (1.0, (double) std::count (voice.begin(), voice.end(), (std::uint8_t) 1)) : 0.0;
    m.valid = std::isfinite (m.loudnessLufs);
    return m;
}

double Assistant::cost (const Measures& m, int kind) const noexcept
{
    if (! m.valid)
        return 1.0e9;
    const auto& j = kJudges[kind];
    // A background that stays further below the voice than kUnheardDb may come up.
    const double lift = std::max (0.0, std::min (m.liftDb, found.backgroundDb + m.liftDb + kUnheardDb));
    return m.spreadDb * m.spreadDb + j.pumping * m.pumping + j.lift * lift * lift + j.reduction * m.meanReductionDb + j.crest * m.crestDb;
}

AvdaParameters Assistant::finished (AvdaParameters p, const Measures& m, int kind) const
{
    // Breaths come up when the voice is levelled: lowered a little more the firmer the hand.
    if (found.breathsPerMinute >= 4.0 && found.breathDb > -27.0)
        p.breathDb = std::clamp (0.6 * (found.breathDb + 27.0) + 2.0 * kind + std::max (0.0, m.liftDb), 2.0, 12.0);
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
    return p;
}

AvdaParameters Assistant::merged (const AvdaParameters& t, const Measures& m) const
{
    AvdaParameters p = users;
    p.thresholdDb = t.thresholdDb;
    p.ratio = t.ratio;
    p.kneeDb = t.kneeDb;
    p.attackMs = t.attackMs;
    p.releaseMs = t.releaseMs;
    p.peakCeilingDb = t.peakCeilingDb;
    p.amount = t.amount;
    p.articulation = t.articulation;
    p.sibilance = t.sibilance;
    p.deEssDb = t.deEssDb;
    p.plosive = t.plosive;
    p.plosiveCutDb = t.plosiveCutDb;
    p.phraseMemory = t.phraseMemory;
    p.liftDb = t.liftDb;
    p.sidechainHpfHz = t.sidechainHpfHz;
    p.syllable = t.syllable;
    p.syllableTarget = t.syllableTarget;
    p.distance = t.distance;
    p.breathDb = t.breathDb;
    p.loudness = t.loudness;
    p.mix = t.mix;
    // The loudness stays where it is now, so that the choices are compared by ear and not by level. AUTO GAIN and a
    // loudness target see to that by themselves.
    if (! users.autoGain && users.loudnessTarget == 0 && mine.valid && m.valid)
        p.outputGainDb = std::clamp (std::round (10.0 * (mine.loudnessLufs + users.outputGainDb - m.loudnessLufs)) / 10.0, -24.0, 24.0);
    return p;
}

bool Assistant::run (const Parallel& parallel, const std::atomic<bool>& cancel, int amounts)
{
    const int n = std::max (3, amounts);
    stop = &cancel;
    done = 0;
    toDo = 1 + 2 + kNumKinds * (n + 2); // listening counts as one
    listen();
    ++done;
    if (cancel.load() || ! found.enoughVoice)
    {
        stop = nullptr;
        return ! cancel.load();
    }

    auto measureAll = [&] (const std::vector<AvdaParameters>& list) {
        std::vector<Measures> out (list.size());
        parallel ((int) list.size(), [&] (int i) {
            out[(std::size_t) i] = measure (list[(std::size_t) i]);
            ++done;
        });
        return out;
    };

    AvdaParameters asIs = base, nothing = base;
    asIs.mix = users.mix;
    nothing.amount = nothing.loudness = nothing.drive = 0.0;
    nothing.character = CharacterType::Off;
    std::vector<AvdaParameters> list { nothing, asIs };
    auto amountAt = [n] (int kind, int i) { return kRecipes[kind].leastDb + (kRecipes[kind].mostDb - kRecipes[kind].leastDb) * i / (n - 1.0); };
    for (int kind = 0; kind < kNumKinds; ++kind)
        for (int i = 0; i < n; ++i)
            list.push_back (settingsFor (kind, amountAt (kind, i)));
    auto results = measureAll (list);
    dry = results[0];
    mine = results[1];

    std::vector<AvdaParameters> last;
    for (int kind = 0; kind < kNumKinds; ++kind)
    {
        const auto& r = kRecipes[kind];
        std::vector<double> x, y;
        for (int i = 0; i < n; ++i)
            if (const auto& m = results[(std::size_t) (2 + kind * n + i)]; m.valid)
            {
                x.push_back (amountAt (kind, i));
                y.push_back (cost (m, kind));
            }
        const double amount = r.usualDb + r.trust * (lowestOfParabola (x, y, r.leastDb, r.mostDb, r.usualDb) - r.usualDb);
        const int nearest = std::clamp ((int) std::lround ((amount - r.leastDb) / (r.mostDb - r.leastDb) * (n - 1)), 0, n - 1);
        last.push_back (finished (settingsFor (kind, amount), results[(std::size_t) (2 + kind * n + nearest)], kind));
    }

    // The three choices as they will be set, measured once more: the numbers shown are theirs. Distance compensation, if
    // the diagnosis turned it on, has to prove itself: each is also tried without it.
    list = last;
    if (needs.distance > base.distance)
        for (const auto& p : last)
        {
            list.push_back (p);
            list.back().distance = base.distance;
        }
    else
        toDo -= kNumKinds;
    results = measureAll (list);
    for (int kind = 0; kind < kNumKinds && list.size() > last.size(); ++kind)
        if (const auto i = (std::size_t) kind; cost (results[i], kind) > 0.98 * cost (results[i + last.size()], kind))
        {
            list[i] = list[i + last.size()];
            results[i] = results[i + last.size()];
        }
    stop = nullptr;
    if (cancel.load())
        return false;

    for (int kind = 0; kind < kNumKinds; ++kind)
    {
        auto& pick = picks[(std::size_t) kind];
        const auto& m = results[(std::size_t) kind];
        if (! m.valid || cost (m, kind) > kWorth * cost (dry, kind))
        {
            pick.note = "Nothing of this kind beats the voice as it is.";
            continue;
        }
        for (int other = 0; other < kind; ++other)
            if (const auto& p = picks[(std::size_t) other]; p.valid && std::abs (p.measures.spreadDb - m.spreadDb) < 0.1
                                                            && std::abs (p.measures.crestDb - m.crestDb) < 0.4 && std::abs (p.measures.pumping - m.pumping) < 0.1)
                pick.note = std::string ("Here it comes out the same as ") + kindName (other) + ".";
        if (! pick.note.empty())
            continue;
        pick.parameters = merged (list[(std::size_t) kind], m);
        pick.measures = m;
        pick.valid = true;
    }
    if (std::none_of (picks.begin(), picks.end(), [] (const Proposal& p) { return p.valid; }))
        found.lines.push_back ("No setting was clearly better than the voice as it is: it can stay.");
    return true;
}

} // namespace zygote::dsp
