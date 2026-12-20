#pragma once

#include "DSP/Core/MathUtils.h"
#include "DSP/Core/OnePole.h"
#include "DSP/Spectral/Fft.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

namespace zygote::dsp
{
/** Real-time late-reverberation suppressor: STFT spectral enhancement with the statistical
    late-reverberation model of Lebart, Boucher & Denbigh (Acta Acustica 87, 2001). Meant for a voice
    that has moved away from the microphone: the level is restored elsewhere in the chain, this
    component removes part of the room.

    Model. The room impulse response is taken as exponentially decaying noise,
    h(t) = b(t) e^(-delta t), delta = 3 ln 10 / T60. Its tail after T_l is then the tail of the
    signal heard T_l earlier, attenuated by exp(-2 delta T_l) in power:
        lambda_late(k, l) = exp(-2 delta T_l) lambda_y(k, l - N_l),   T_l = N_l * hop / fs,
    where lambda_y is the recursively smoothed power spectrum of the observed signal (time constant
    10 ms, channel-average power). Gain per bin (Wiener-like, oversubtraction beta = 1):
        G = max(G_min, 1 - beta lambda_late / lambda_y),   G_min = 10^(-depth / 20),
        depth = amount * 18 dB.
    beta = 1 already drives a free decay with the right T60 onto the floor (there the ratio is 1);
    a larger beta would deepen the attenuation of steady sound computed below.

    Choices:
      - T_l = 64 ms (a whole number of hops: 24 at 48/96/192 kHz, 22 = 63.85 ms at
        44.1/88.2/176.4 kHz). Above the 50 ms early/late limit used for speech (C50/D50, ISO 3382-1),
        so the early reflections that fuse with the direct sound are left alone, and short enough to
        catch most of the audible tail. The price grows as T_l shrinks: the model assumes a
        reverberation-dominated signal, so for steady sound lambda_late / lambda_y tends to
        exp(-2 delta T_l) and steady direct sound is attenuated by 1 - beta exp(-2 delta T_l):
        -0.47 dB at T60 = 0.3 s, -2.26 dB at 0.6 s, -4.63 dB at 1.0 s, -8.9 dB at 2.0 s (never more
        than the depth). The first T_l of every onset is not attenuated (lambda_late still comes from
        the quieter past).
      - Musical noise: the gain follows the realised tail, which fluctuates around the model's
        expectation (slowly for decaying harmonics), so three smoothing stages are used:
        (1) lambda_late and lambda_y are smoothed across frequency (5 taps 1 2 3 2 1 / 9, about
        +-190 Hz since the bin spacing is fs / N = 86 - 94 Hz at every rate) before their ratio is
        taken, which lowers the variance of the ratio; (2) the gain is smoothed across frequency
        (3 taps 1/4 1/2 1/4), spreading isolated peaks; (3) the gain is smoothed across time (one
        pole, 10 ms, both directions), except that a bin whose current power exceeds 4 x (6 dB) its
        smoothed power is an onset and may rise at once, so attacks are not dulled while random dips
        inside a tail cannot open the gain from frame to frame. The floor G_min is applied after the
        smoothing, so amount = 0 gives G = 1 exactly.
      - Stereo-linked: one mask from the channel-average power spectrum, applied to every channel.

    STFT: weighted overlap-add, sqrt-Hann analysis and synthesis windows (periodic), 75 % overlap,
    synthesis window normalised so that the overlapped window products sum to 1. Frame N = 512 at
    44.1/48 kHz, 1024 at 88.2/96 kHz, 2048 at 176.4/192 kHz (nearest power of two to 512 * fs / 48 kHz,
    clamped to 64 .. 4096), hop N / 4. Latency: N samples (10.7 - 11.6 ms), constant per rate. With
    G = 1 in every bin the inverse transform is skipped (it would return the windowed frame), so
    amount = 0 is the delayed input to rounding. NaN/Inf input samples are replaced by 0 and finite
    ones limited to +-1e8 before analysis, so the recursive state cannot be poisoned.

    Cost per hop: per channel one real forward and one real inverse N-point FFT (about 12k flops
    each at N = 512) plus 3N window / overlap-add operations; shared, about 45 flops per bin. At
    48 kHz that is about 500 flops (250 multiply-adds) per stereo sample, 280 flops per mono sample;
    the cost per sample grows only with log2 N at higher rates. Storage (allocated in prepare()):
    about 110 kB at 48 kHz stereo, 450 kB at 192 kHz. */
class LateReverbSuppressor
{
public:
    static constexpr int kMaxChannels = 2;
    static constexpr double kMaxDepthDb = 18.0;
    static constexpr double kLateStartSeconds = 0.064;
    static constexpr double kOverSubtraction = 1.0;
    static constexpr double kDefaultT60 = 0.5, kMinT60 = 0.05, kMaxT60 = 10.0;

    /** Allocates every buffer; call outside the audio callback. maxChannels is clamped to 1 .. 2. */
    void prepare (double sampleRate, int maxChannels)
    {
        fs = sampleRate > 0.0 ? sampleRate : 48000.0;
        channels = std::clamp (maxChannels, 1, kMaxChannels);
        fftSize = frameSizeForRate (fs);
        hop = fftSize / 4;
        bins = fftSize / 2 + 1;
        fft.prepare (fftSize);

        const auto n = (std::size_t) fftSize;
        analysis.assign (n, 0.0);
        synthesis.assign (n, 0.0);
        for (int i = 0; i < fftSize; ++i)
            analysis[(std::size_t) i] = std::sin (kPi * (double) i / (double) fftSize); // sqrt(periodic Hann)
        for (int i = 0; i < fftSize; ++i)
        {
            double sum = 0.0;
            for (int m = 0; m < 4; ++m)
            {
                const double w = analysis[(std::size_t) ((i + m * hop) % fftSize)];
                sum += w * w;
            }
            synthesis[(std::size_t) i] = analysis[(std::size_t) i] / sum;
        }

        lateFrames = std::max (1, (int) std::lround (kLateStartSeconds * fs / hop));
        lateSeconds = (double) lateFrames * hop / fs;
        const double hopRate = fs / hop;
        psdCoefficient = onePoleCoefficient (kPsdTauSeconds, hopRate);
        gainCoefficient = onePoleCoefficient (kGainTauSeconds, hopRate);

        const auto nb = (std::size_t) bins;
        const auto nc = (std::size_t) channels;
        input.assign (nc * n, 0.0);
        output.assign (nc * n, 0.0);
        frames.assign (nc * n, 0.0);
        spectra.assign (nc * nb, Fft::Complex {});
        power.assign (nb, 0.0);
        psd.assign (nb, 0.0);
        history.assign ((std::size_t) lateFrames * nb, 0.0);
        lateEstimate.assign (nb, 0.0);
        rawGain.assign (nb, 1.0);
        smoothGain.assign (nb, 1.0);
        gain.assign (nb, 1.0);
        onset.assign (nb, 0);
        updateLateDecay();
        reset();
    }

    /** Clears the signal history (the parameters are kept). */
    void reset() noexcept
    {
        std::fill (input.begin(), input.end(), 0.0);
        std::fill (output.begin(), output.end(), 0.0);
        std::fill (frames.begin(), frames.end(), 0.0);
        std::fill (spectra.begin(), spectra.end(), Fft::Complex {});
        std::fill (power.begin(), power.end(), 0.0);
        std::fill (psd.begin(), psd.end(), 0.0);
        std::fill (history.begin(), history.end(), 0.0);
        std::fill (lateEstimate.begin(), lateEstimate.end(), 0.0);
        std::fill (rawGain.begin(), rawGain.end(), 1.0);
        std::fill (smoothGain.begin(), smoothGain.end(), 1.0);
        std::fill (gain.begin(), gain.end(), 1.0);
        std::fill (onset.begin(), onset.end(), (unsigned char) 0);
        position = hopCounter = historyIndex = 0;
        suppressionDb = 0.0;
    }

    /** Processing delay in samples (= frame size N), constant for a given sample rate. */
    [[nodiscard]] int latencySamples() const noexcept { return fftSize; }
    [[nodiscard]] int frameSize() const noexcept { return fftSize; }
    [[nodiscard]] int hopSize() const noexcept { return hop; }
    /** T_l actually used (whole number of hops). */
    [[nodiscard]] double lateStartSeconds() const noexcept { return lateSeconds; }

    /** 0 = identity (delayed input), 1 = up to kMaxDepthDb of attenuation per bin. */
    void setAmount (double newAmount) noexcept
    {
        amountValue = clamp01 (sanitise (newAmount));
        gainFloor = dbToAmplitude (-kMaxDepthDb * amountValue);
    }

    /** Reverberation time used by the model (clamped to 0.05 .. 10 s). */
    void setT60 (double seconds) noexcept
    {
        if (std::isfinite (seconds))
            t60 = std::clamp (seconds, kMinT60, kMaxT60);
        updateLateDecay();
    }

    [[nodiscard]] double amount() const noexcept { return amountValue; }
    [[nodiscard]] double t60Seconds() const noexcept { return t60; }

    /** Processes one sample frame in place (frame[0 .. numChannels-1]). The FFT work runs inside
        this call whenever a hop completes. Channels beyond the prepared count are left untouched;
        keep numChannels constant between resets. */
    void process (double* frame, int numChannels) noexcept
    {
        if (fftSize == 0 || frame == nullptr)
            return;
        const int active = std::clamp (numChannels, 0, channels);
        const auto pos = (std::size_t) position;
        for (int c = 0; c < channels; ++c)
        {
            double* in = input.data() + (std::size_t) c * (std::size_t) fftSize;
            double* out = output.data() + (std::size_t) c * (std::size_t) fftSize;
            if (c < active)
            {
                const double x = frame[c];
                frame[c] = out[pos];
                in[pos] = std::isfinite (x) ? std::clamp (x, -kInputLimit, kInputLimit) : 0.0;
            }
            else
            {
                in[pos] = 0.0;
            }
            out[pos] = 0.0;
        }
        position = (position + 1 == fftSize) ? 0 : position + 1;
        if (++hopCounter == hop)
        {
            hopCounter = 0;
            if (active > 0)
                processHop (active);
        }
    }

    /** Energy-weighted attenuation of the last processed frame in dB (>= 0, 0 for silence). */
    [[nodiscard]] double meanSuppressionDb() const noexcept { return suppressionDb; }

    /** Frame size used at a given sample rate. */
    [[nodiscard]] static int frameSizeForRate (double sampleRate) noexcept
    {
        const double exact = std::log2 (std::max (sampleRate, 1000.0) * 512.0 / 48000.0);
        return 1 << std::clamp ((int) std::lround (exact), 6, 12);
    }

private:
    static constexpr double kPsdTauSeconds = 0.010;
    static constexpr double kGainTauSeconds = 0.010;
    static constexpr double kOnsetRatio = 4.0;
    static constexpr double kPowerFloor = 1.0e-30;
    static constexpr double kInputLimit = 1.0e8; // keeps squared spectra far from overflow

    void updateLateDecay() noexcept
    {
        const double delta = 3.0 * std::log (10.0) / t60;
        lateDecay = std::exp (-2.0 * delta * lateSeconds);
    }

    void processHop (int active) noexcept
    {
        const int n = fftSize;
        const int split = n - position; // the oldest sample sits at `position`

        // 1. Analysis of every active channel.
        for (int c = 0; c < active; ++c)
        {
            const double* in = input.data() + (std::size_t) c * (std::size_t) n;
            double* f = frames.data() + (std::size_t) c * (std::size_t) n;
            for (int j = 0; j < split; ++j)
                f[j] = in[position + j] * analysis[(std::size_t) j];
            for (int j = split; j < n; ++j)
                f[j] = in[j - split] * analysis[(std::size_t) j];
            fft.forwardReal (f, spectra.data() + (std::size_t) c * (std::size_t) bins);
        }

        // 2. Channel-average power, smoothed spectrum lambda_y, late-reverberation estimate.
        const double channelNorm = 1.0 / active;
        double* late = history.data() + (std::size_t) historyIndex * (std::size_t) bins; // lambda_y(l - N_l)
        for (int k = 0; k < bins; ++k)
        {
            double p = 0.0;
            for (int c = 0; c < active; ++c)
            {
                const Fft::Complex& z = spectra[(std::size_t) (c * bins + k)];
                p += z.real() * z.real() + z.imag() * z.imag();
            }
            p *= channelNorm;

            const auto kk = (std::size_t) k;
            const double previous = psd[kk];
            double lambdaY = p + psdCoefficient * (previous - p);
            if (lambdaY < kPowerFloor)
                lambdaY = 0.0; // keeps the recursion out of the subnormal range in silence
            psd[kk] = lambdaY;
            power[kk] = p;
            onset[kk] = (unsigned char) (p > kOnsetRatio * previous ? 1 : 0);

            lateEstimate[kk] = lateDecay * late[k];
            late[k] = lambdaY; // read back N_l hops from now
        }
        historyIndex = (historyIndex + 1 == lateFrames) ? 0 : historyIndex + 1;

        // 3. Ratio of the frequency-smoothed estimates (5 taps 1 2 3 2 1 / 9, mirrored at the
        //    edges), raw gain with oversubtraction, clamped to [G_min, 1].
        for (int k = 0; k < bins; ++k)
        {
            const auto k0 = (std::size_t) k;
            const auto l1 = (std::size_t) (k >= 1 ? k - 1 : 1 - k);
            const auto l2 = (std::size_t) (k >= 2 ? k - 2 : 2 - k);
            const auto r1 = (std::size_t) (k + 1 < bins ? k + 1 : 2 * (bins - 1) - (k + 1));
            const auto r2 = (std::size_t) (k + 2 < bins ? k + 2 : 2 * (bins - 1) - (k + 2));
            const double lateSmooth = 3.0 * lateEstimate[k0] + 2.0 * (lateEstimate[l1] + lateEstimate[r1]) + lateEstimate[l2] + lateEstimate[r2];
            const double psdSmooth = 3.0 * psd[k0] + 2.0 * (psd[l1] + psd[r1]) + psd[l2] + psd[r2];
            const double ratio = lateSmooth / std::max (psdSmooth, kPowerFloor); // the 1/9 cancels
            rawGain[k0] = std::clamp (1.0 - kOverSubtraction * ratio, gainFloor, 1.0);
        }

        // 4. Gain smoothing across frequency and time, then the floor.
        bool unity = true;
        for (int k = 0; k < bins; ++k)
        {
            const auto kk = (std::size_t) k;
            const double left = rawGain[(std::size_t) (k > 0 ? k - 1 : 1)];
            const double right = rawGain[(std::size_t) (k + 1 < bins ? k + 1 : bins - 2)];
            const double target = 0.5 * rawGain[kk] + 0.25 * (left + right);
            double& s = smoothGain[kk];
            s = (target > s && onset[kk] != 0) ? target : target + gainCoefficient * (s - target);
            const double g = std::max (gainFloor, s);
            gain[kk] = g;
            unity = unity && g == 1.0;
        }

        // 5. Synthesis and overlap-add (output slot `position` is the next sample to leave).
        for (int c = 0; c < active; ++c)
        {
            double* f = frames.data() + (std::size_t) c * (std::size_t) n;
            if (! unity)
            {
                Fft::Complex* spectrum = spectra.data() + (std::size_t) c * (std::size_t) bins;
                for (int k = 0; k < bins; ++k)
                    spectrum[k] *= gain[(std::size_t) k];
                fft.inverseReal (spectrum, f);
            }
            double* out = output.data() + (std::size_t) c * (std::size_t) n;
            for (int j = 0; j < split; ++j)
                out[position + j] += f[j] * synthesis[(std::size_t) j];
            for (int j = split; j < n; ++j)
                out[j - split] += f[j] * synthesis[(std::size_t) j];
        }

        // 6. Meter.
        double weighted = 0.0, total = 0.0;
        for (int k = 0; k < bins; ++k)
        {
            const auto kk = (std::size_t) k;
            weighted += gain[kk] * gain[kk] * power[kk];
            total += power[kk];
        }
        suppressionDb = total > kPowerFloor * bins ? std::max (0.0, -powerToDb (weighted / total)) : 0.0;
    }

    double fs = 48000.0;
    int channels = 0, fftSize = 0, hop = 0, bins = 0, lateFrames = 1;
    double lateSeconds = 0.0;
    double psdCoefficient = 0.0, gainCoefficient = 0.0;

    double amountValue = 0.0, gainFloor = 1.0;
    double t60 = kDefaultT60, lateDecay = 0.0;

    Fft fft;
    std::vector<double> analysis, synthesis;
    std::vector<double> input, output, frames;
    std::vector<Fft::Complex> spectra;
    std::vector<double> power, psd, history, lateEstimate, rawGain, smoothGain, gain;
    std::vector<unsigned char> onset;
    int position = 0, hopCounter = 0, historyIndex = 0;
    double suppressionDb = 0.0;
};

} // namespace zygote::dsp
