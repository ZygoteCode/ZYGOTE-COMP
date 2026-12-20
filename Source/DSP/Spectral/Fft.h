#pragma once

#include "DSP/Core/MathUtils.h"

#include <cmath>
#include <complex>
#include <cstddef>
#include <utility>
#include <vector>

namespace zygote::dsp
{
/** Iterative radix-2 FFT (decimation in time) for sizes N = 2^k, 16 <= N <= 4096.

    Conventions (double precision throughout):
        forward   X[k] = sum_n x[n] e^(-2 pi i k n / N)          (unscaled)
        inverse   x[n] = (1 / N) sum_k X[k] e^(+2 pi i k n / N)
    so inverse(forward(x)) == x up to rounding.

    prepare() allocates the twiddle table (N/2 entries, each one computed directly with cos/sin, no
    recurrence, so every entry carries a single rounding) and the bit-reversal permutation. The
    transforms themselves allocate nothing, take no locks and are noexcept.

    Real-signal helpers (the classic "two real halves in one complex transform" packing): the N real
    samples are packed as N/2 complex values z[n] = x[2n] + i x[2n+1], transformed with the
    N/2-point FFT, which reuses the same tables (twiddle stride 2; the N/2-point bit reversal is the
    N-point one shifted right by one bit), and split into the N/2 + 1 non-negative-frequency bins:
        E[k] = (Z[k] + conj Z[N/2-k]) / 2,   O[k] = (Z[k] - conj Z[N/2-k]) / 2i,
        X[k] = E[k] + W^k O[k],   W = e^(-2 pi i / N),   k = 0 .. N/2.
    inverseReal() runs the same steps backwards. Each real transform costs about half a complex
    N-point transform: (N/4) log2(N/2) butterflies plus N/4 split steps. */
class Fft
{
public:
    using Complex = std::complex<double>;
    static constexpr int kMinSize = 16, kMaxSize = 4096;

    /** Prepares an N-point transform. N is rounded up to a power of two and clamped to
        [kMinSize, kMaxSize]. Allocates; call outside the audio callback. */
    void prepare (int size)
    {
        int n = kMinSize, bits = 4;
        while (n < size && n < kMaxSize)
        {
            n <<= 1;
            ++bits;
        }
        fftSize = n;

        twiddles.resize ((std::size_t) (n / 2));
        for (int k = 0; k < n / 2; ++k)
        {
            const double phase = 2.0 * kPi * (double) k / (double) n;
            twiddles[(std::size_t) k] = Complex (std::cos (phase), -std::sin (phase));
        }

        bitReversed.resize ((std::size_t) n);
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < bits; ++b)
                if ((i >> b) & 1)
                    r |= 1 << (bits - 1 - b);
            bitReversed[(std::size_t) i] = r;
        }

        work.assign ((std::size_t) (n / 2), Complex {});
    }

    /** Transform size N (0 before prepare()). */
    [[nodiscard]] int size() const noexcept { return fftSize; }

    /** In-place complex forward transform of N values. */
    void forward (Complex* data) const noexcept { transform<false> (data, fftSize); }

    /** In-place complex inverse transform of N values, including the 1/N scaling. */
    void inverse (Complex* data) const noexcept
    {
        transform<true> (data, fftSize);
        const double scale = 1.0 / (double) fftSize;
        for (int i = 0; i < fftSize; ++i)
            data[i] *= scale;
    }

    /** Forward transform of N real samples into the N/2 + 1 bins X[0 .. N/2] (X[0] and X[N/2] have
        zero imaginary part). `input` is left untouched; `output` must hold N/2 + 1 values and must
        not overlap `input`. */
    void forwardReal (const double* input, Complex* output) const noexcept
    {
        const int m = fftSize / 2;
        for (int i = 0; i < m; ++i)
            output[i] = Complex (input[2 * i], input[2 * i + 1]);

        transform<false> (output, m);

        const double z0r = output[0].real(), z0i = output[0].imag();
        output[0] = Complex (z0r + z0i, 0.0);
        output[m] = Complex (z0r - z0i, 0.0);

        // Pairs (k, m - k); k == m / 2 maps onto itself and yields conj(Z[m/2]) both times.
        for (int k = 1; k <= m / 2; ++k)
        {
            const Complex a = output[k], b = output[m - k];
            const double er = 0.5 * (a.real() + b.real()), ei = 0.5 * (a.imag() - b.imag());
            // O = (a - conj b) / 2i = ((ai + bi) - i (ar - br)) / 2
            const double orr = 0.5 * (a.imag() + b.imag()), oi = -0.5 * (a.real() - b.real());
            const Complex& w = twiddles[(std::size_t) k];
            const double tr = w.real() * orr - w.imag() * oi;
            const double ti = w.real() * oi + w.imag() * orr;
            output[k]     = Complex (er + tr, ei + ti);   //       E + W^k O
            output[m - k] = Complex (er - tr, ti - ei);   // conj (E - W^k O)
        }
    }

    /** Inverse of forwardReal(): N/2 + 1 bins (Hermitian half spectrum) to N real samples, including
        the 1/N scaling. The imaginary parts of X[0] and X[N/2] are ignored. Uses an internal
        scratch buffer (hence non-const); `input` is left untouched. */
    void inverseReal (const Complex* input, double* output) noexcept
    {
        const int m = fftSize / 2;
        {
            const double x0 = input[0].real(), xm = input[m].real();
            work[0] = Complex (0.5 * (x0 + xm), 0.5 * (x0 - xm));
        }
        for (int k = 1; k < m; ++k)
        {
            const Complex a = input[k], b = input[m - k];
            const double er = 0.5 * (a.real() + b.real()), ei = 0.5 * (a.imag() - b.imag());
            const double dr = 0.5 * (a.real() - b.real()), di = 0.5 * (a.imag() + b.imag());
            // O = (dr + i di) conj(W^k);  Z = E + i O
            const Complex& w = twiddles[(std::size_t) k];
            const double orr = dr * w.real() + di * w.imag();
            const double oi  = di * w.real() - dr * w.imag();
            work[(std::size_t) k] = Complex (er - oi, ei + orr);
        }

        transform<true> (work.data(), m);

        const double scale = 1.0 / (double) m;
        for (int i = 0; i < m; ++i)
        {
            output[2 * i]     = work[(std::size_t) i].real() * scale;
            output[2 * i + 1] = work[(std::size_t) i].imag() * scale;
        }
    }

private:
    /** Unscaled in-place transform of n = fftSize or n = fftSize / 2 values. */
    template <bool Inverse>
    void transform (Complex* data, int n) const noexcept
    {
        const int shift = (n == fftSize) ? 0 : 1;
        for (int i = 0; i < n; ++i)
        {
            const int j = bitReversed[(std::size_t) i] >> shift;
            if (i < j)
                std::swap (data[i], data[j]);
        }

        // First stage (length 2): the only twiddle is 1.
        for (int i = 0; i + 1 < n; i += 2)
        {
            const Complex a = data[i], b = data[i + 1];
            data[i]     = a + b;
            data[i + 1] = a - b;
        }

        for (int len = 4; len <= n; len <<= 1)
        {
            const int half = len >> 1;
            const int step = fftSize / len; // W_len^k = W_N^(k N / len)
            for (int start = 0; start < n; start += len)
            {
                Complex* a = data + start;
                Complex* b = a + half;
                for (int k = 0; k < half; ++k)
                {
                    const Complex& w = twiddles[(std::size_t) (k * step)];
                    const double wr = w.real();
                    double wi = w.imag();
                    if constexpr (Inverse)
                        wi = -wi;
                    const double br = b[k].real() * wr - b[k].imag() * wi;
                    const double bi = b[k].real() * wi + b[k].imag() * wr;
                    const double ar = a[k].real(), ai = a[k].imag();
                    a[k] = Complex (ar + br, ai + bi);
                    b[k] = Complex (ar - br, ai - bi);
                }
            }
        }
    }

    int fftSize = 0;
    std::vector<Complex> twiddles;
    std::vector<int> bitReversed;
    std::vector<Complex> work;
};

} // namespace zygote::dsp
