#pragma once

#include "DSP/Core/MathUtils.h"
#include "DSP/Core/MinStatistics.h"
#include "DSP/Spectral/Svf.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace zygote::dsp
{
/** Blind, deterministic reverberation-time (T60) estimator working on the free decays that follow
    sound offsets. Principle as in the online estimator of Lebart, Boucher & Denbigh (Acta Acustica
    87, 2001): find stretches where the energy envelope falls, fit the log-energy slope by linear
    regression, convert the slope to T60.

    Signal path (double precision, fixed-size storage, nothing allocated anywhere):
      1. speech band 300 Hz - 4 kHz: two cascaded TPT high-pass and two low-pass sections (Q 0.707),
         so low-frequency rumble and room modes and the air-absorbed top octaves do not dominate;
      2. energy of non-overlapping 10 ms frames, in dB;
      3. noise floor: running minimum of the frame levels over 4 s (minimum statistics, see
         MinStatistics);
      4. falls ("runs"): a run starts at a level peak and lasts while no frame rises more than 3 dB
         above the lowest level of the run [heuristic]; a run is evaluated when it ends;
      5. evaluation of a run whose start lies >= 20 dB above the floor:
         a) regression path: fit region = the contiguous frames from the first one 5 dB below the
            start down to max(start - 25 dB, floor + 10 dB) (the -5 .. -25 dB range of the ISO 3382
            T20 evaluation, applied to frame levels), minus trailing frames that rise again (the
            next onset). Accepted when it holds >= 6 frames, the fall from the knee (last frame
            within 3 dB of the start) to the end of the region lasts >= 100 ms, the fitted span is
            >= 8 dB and the residual RMS is <= 1.5 dB [heuristic thresholds]. T60 = -60 / slope
            (slope in dB/s);
         b) fast-fall path: a run too short for the regression whose level falls from the knee to
            floor + 10 dB, over >= 15 dB, at an average rate that implies T60 <= 0.3 s is taken as
            evidence of a dry room: T60 = 60 * duration / fall, floored at 0.15 s [heuristic]. The
            fall must reach the floor: the sharp drop of the direct sound at an offset (close
            microphone, room tail >= 20 dB down) then cannot pass for a short T60, because a real
            tail still needs a long time to reach the floor;
         c) two-slope decays (a close talker in a reverberant room): the direct sound drops at an
            offset by about the direct-to-reverberant ratio, then the room tail decays at the room's
            rate. Paths a) and b) see the sharp first slope and read a dry room (measured: 0.15 s for
            a 0.45 s room with the talker at 8 cm, so the reduction did almost nothing once the
            talker moved away). The late part of the fall, from 15 dB below the start down to
            floor + 6 dB, is fitted separately; when it is accepted (>= 5 frames, >= 5 dB, residual
            <= 1.5 dB) and implies a T60 more than 1.5 times that of a) or b), or a) and b) found
            nothing, the late slope is taken: it belongs to the room [heuristic thresholds];
      6. aggregation: the 25th percentile of the last 24 accepted segment values [heuristic]. A
         sound can die away more slowly than the room (gradual speech offsets) but not faster, so
         the low end of the distribution belongs to the room;
      7. smoothing in the log domain, 30 % of the way per accepted segment, clamp to 0.15 - 2 s.

    t60Seconds() starts at 0.5 s and moves only when a segment is accepted. confidence() is the
    product of an amount-of-evidence term (smoothstep of the number of segments held, 1 .. 8) and a
    consistency term (spread of the 10th - 40th percentiles relative to the 25th: full below 0.25,
    zero above 0.75). One broadband value for the speech band; feed it the channel average.

    Measured on synthetic rooms (exponentially decaying noise impulse responses, speech-like bursts,
    6 signal seeds, 44.1 and 48 kHz) after 15 s, T60 = 0.3 - 1.5 s: within about 10 % at a
    direct-to-reverberant ratio (DRR) of 0 dB, within 16 % for DRR -6 .. +6 dB. The low percentile
    biases it slightly short (typically -5 .. -8 %). Known limit: with a close microphone (DRR
    around +12 dB) the drop of the direct sound steepens the fitted decays and the estimate reads up
    to about 20 % short.

    Cost: about 60 flops (30 multiply-adds) per sample for the band filters and the frame energy,
    plus a few hundred operations per 10 ms frame. */
class ReverbTimeEstimator
{
public:
    static constexpr double kDefaultT60 = 0.5, kMinT60 = 0.15, kMaxT60 = 2.0;
    static constexpr int kHistory = 24;
    static constexpr int kMaxRunFrames = 300;

    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate > 0.0 ? sampleRate : 48000.0;
        frameLength = std::max (1, (int) std::lround (kFrameSeconds * fs));
        frameSeconds = (double) frameLength / fs;
        constexpr double q = 0.70710678118654752440;
        hp1.setParameters (kBandLowHz, q, fs);
        hp2.setParameters (kBandLowHz, q, fs);
        lp1.setParameters (kBandHighHz, q, fs);
        lp2.setParameters (kBandHighHz, q, fs);
        floorTracker.prepare (1.0 / frameSeconds, kFloorWindowSeconds);
        reset();
    }

    void reset() noexcept
    {
        hp1.reset();
        hp2.reset();
        lp1.reset();
        lp2.reset();
        floorTracker.reset();
        energy = 0.0;
        frameCount = 0;
        runLevels.fill (0.0);
        runLength = 0;
        runMin = 0.0;
        segments.fill (0.0);
        segmentCount = segmentWrite = 0;
        accepted = 0;
        t60 = kDefaultT60;
        confidenceValue = 0.0;
    }

    /** Feeds one (mono) input sample. Real-time safe. */
    void push (double monoSample) noexcept
    {
        const double x = std::clamp (sanitise (monoSample), -kInputLimit, kInputLimit);
        const double band = lp2.process (lp1.process (hp2.process (hp1.process (x).hp).hp).lp).lp;
        energy += band * band;
        if (++frameCount >= frameLength)
        {
            const double levelDb = powerToDb (energy / (double) frameLength);
            energy = 0.0;
            frameCount = 0;
            processFrame (levelDb);
        }
    }

    /** Current estimate in seconds (0.5 s until the first accepted decay). */
    [[nodiscard]] double t60Seconds() const noexcept { return t60; }

    /** 0 .. 1: how much consistent evidence supports the estimate. */
    [[nodiscard]] double confidence() const noexcept { return confidenceValue; }

    /** Number of decays accepted since the last reset(). */
    [[nodiscard]] int decayCount() const noexcept { return accepted; }

private:
    static constexpr double kFrameSeconds = 0.010;
    static constexpr double kBandLowHz = 300.0, kBandHighHz = 4000.0;
    static constexpr double kFloorWindowSeconds = 4.0;
    static constexpr double kInputLimit = 1.0e4;
    static constexpr double kRiseToleranceDb = 3.0;
    static constexpr double kMinStartAboveFloorDb = 20.0;
    static constexpr double kFitStartDb = 5.0, kFitEndDb = 25.0, kFitAboveFloorDb = 7.0;
    static constexpr double kKneeDb = 3.0;
    static constexpr int kMinFitFrames = 6;
    static constexpr double kMinFallSeconds = 0.080;
    static constexpr double kMinFitSpanDb = 6.0, kMaxResidualDb = 1.5;
    static constexpr double kMinFastFallDb = 15.0, kFastFallMaxT60 = 0.3;
    static constexpr double kPercentile = 0.25, kSmoothing = 0.3;
    static constexpr double kLateDropDb = 15.0, kLateAboveFloorDb = 6.0, kMinLateSpanDb = 5.0, kTwoSlopeRatio = 1.5;
    static constexpr int kMinLateFrames = 5;

    /** Least-squares line through run frames [first, last]: slope in dB per frame and residual RMS. */
    void fitLine (int first, int last, double& slope, double& rms) const noexcept
    {
        const int count = last - first + 1;
        double meanX = 0.0, meanY = 0.0;
        for (int i = first; i <= last; ++i)
        {
            meanX += i;
            meanY += level (i);
        }
        meanX /= count;
        meanY /= count;
        double sxx = 0.0, sxy = 0.0;
        for (int i = first; i <= last; ++i)
        {
            const double dx = i - meanX;
            sxx += dx * dx;
            sxy += dx * (level (i) - meanY);
        }
        slope = sxy / std::max (sxx, 1.0e-12);
        double residual = 0.0;
        for (int i = first; i <= last; ++i)
        {
            const double e = level (i) - (meanY + slope * (i - meanX));
            residual += e * e;
        }
        rms = std::sqrt (residual / std::max (count - 2, 1));
    }

    /** T60 of the late part of the fall (path c), or 0 when it is not usable. */
    [[nodiscard]] double lateSlopeT60 (double start, double floorDb) const noexcept
    {
        int first = -1;
        for (int i = 1; i < runLength; ++i)
            if (level (i) <= start - kLateDropDb)
            {
                first = i;
                break;
            }
        if (first < 0)
            return 0.0;
        const double lower = floorDb + kLateAboveFloorDb;
        int last = first - 1;
        for (int i = first; i < runLength && level (i) >= lower; ++i)
            last = i;
        while (last > first && level (last) > level (last - 1))
            --last;
        if (last - first + 1 < kMinLateFrames)
            return 0.0;
        double slope = 0.0, rms = 0.0;
        fitLine (first, last, slope, rms);
        const double span = -slope * (last - first);
        if (slope < 0.0 && span >= kMinLateSpanDb && rms <= kMaxResidualDb)
            return 60.0 * frameSeconds / std::max (-slope, 1.0e-12);
        return 0.0;
    }

    void processFrame (double levelDb) noexcept
    {
        const double floorDb = floorTracker.process (levelDb);
        if (runLength == 0)
        {
            startRun (levelDb);
            return;
        }
        const double start = runLevels[0];
        if (levelDb >= start && runMin > start - kRiseToleranceDb)
        {
            startRun (levelDb); // no real fall yet: the run starts at the newest peak
            return;
        }
        if (levelDb > runMin + kRiseToleranceDb || runLength == kMaxRunFrames)
        {
            evaluateRun (floorDb);
            startRun (levelDb);
            return;
        }
        runLevels[(std::size_t) runLength++] = levelDb;
        runMin = std::min (runMin, levelDb);
    }

    void startRun (double levelDb) noexcept
    {
        runLevels[0] = levelDb;
        runLength = 1;
        runMin = levelDb;
    }

    [[nodiscard]] double level (int i) const noexcept { return runLevels[(std::size_t) i]; }

    void evaluateRun (double floorDb) noexcept
    {
        const double start = level (0);
        if (start < floorDb + kMinStartAboveFloorDb)
            return;

        int first = -1;
        for (int i = 1; i < runLength; ++i)
            if (level (i) <= start - kFitStartDb)
            {
                first = i;
                break;
            }
        if (first < 0)
            return;

        int knee = 0;
        for (int i = first - 1; i > 0; --i)
            if (level (i) >= start - kKneeDb)
            {
                knee = i;
                break;
            }

        const double lower = std::max (start - kFitEndDb, floorDb + kFitAboveFloorDb);
        int last = first - 1;
        for (int i = first; i < runLength && level (i) >= lower; ++i)
            last = i;
        while (last > first && level (last) > level (last - 1))
            --last; // trailing frames that rise again belong to the next onset

        double segment = 0.0;
        const int count = last - first + 1;
        if (count >= kMinFitFrames && (double) (last - knee) * frameSeconds >= kMinFallSeconds)
        {
            double slope = 0.0, rms = 0.0; // dB per frame; count >= 6 keeps every divisor non-zero
            fitLine (first, last, slope, rms);
            const double span = -slope * (last - first);
            if (slope < 0.0 && span >= kMinFitSpanDb && rms <= kMaxResidualDb)
                segment = 60.0 * frameSeconds / std::max (-slope, 1.0e-12);
        }
        else
        {
            const double floorLimit = floorDb + kFitAboveFloorDb;
            for (int i = knee + 1; i < runLength; ++i)
                if (level (i) <= floorLimit)
                {
                    const double fall = level (knee) - floorLimit;
                    const double implied = 60.0 * (double) (i - knee) * frameSeconds / std::max (fall, 1.0e-9);
                    if (fall >= kMinFastFallDb && implied <= kFastFallMaxT60)
                        segment = std::max (kMinT60, implied);
                    break;
                }
        }

        const double late = lateSlopeT60 (start, floorDb);
        if (late > 0.0 && (segment <= 0.0 || late > kTwoSlopeRatio * segment))
            segment = late;

        if (segment > 0.0)
            addSegment (segment);
    }

    void addSegment (double value) noexcept
    {
        segments[(std::size_t) segmentWrite] = std::clamp (value, kMinT60, 2.0 * kMaxT60);
        segmentWrite = (segmentWrite + 1) % kHistory;
        segmentCount = std::min (segmentCount + 1, kHistory);
        ++accepted;

        std::array<double, kHistory> sorted {};
        for (int i = 0; i < segmentCount; ++i)
        {
            const double v = segments[(std::size_t) i];
            int j = i;
            for (; j > 0 && sorted[(std::size_t) (j - 1)] > v; --j)
                sorted[(std::size_t) j] = sorted[(std::size_t) (j - 1)];
            sorted[(std::size_t) j] = v;
        }

        const double target = percentile (sorted, kPercentile);
        const double logT60 = std::log (t60) + kSmoothing * (std::log (target) - std::log (t60));
        t60 = std::clamp (std::exp (logT60), kMinT60, kMaxT60);

        const double spread = (percentile (sorted, 0.40) - percentile (sorted, 0.10)) / std::max (target, kMinT60);
        confidenceValue = smoothstep ((double) segmentCount, 1.0, 8.0) * (1.0 - smoothstep (spread, 0.25, 0.75));
    }

    /** Linear interpolation between the order statistics of the first segmentCount sorted values. */
    [[nodiscard]] double percentile (const std::array<double, kHistory>& sorted, double p) const noexcept
    {
        const double pos = p * (segmentCount - 1);
        const int i = (int) pos;
        const int j = std::min (i + 1, segmentCount - 1);
        const double frac = pos - i;
        return sorted[(std::size_t) i] + frac * (sorted[(std::size_t) j] - sorted[(std::size_t) i]);
    }

    double fs = 48000.0;
    int frameLength = 480;
    double frameSeconds = 0.010;
    Svf hp1, hp2, lp1, lp2;
    MinStatistics floorTracker;

    double energy = 0.0;
    int frameCount = 0;

    std::array<double, kMaxRunFrames> runLevels {};
    int runLength = 0;
    double runMin = 0.0;

    std::array<double, kHistory> segments {};
    int segmentCount = 0, segmentWrite = 0, accepted = 0;
    double t60 = kDefaultT60;
    double confidenceValue = 0.0;
};

} // namespace zygote::dsp
