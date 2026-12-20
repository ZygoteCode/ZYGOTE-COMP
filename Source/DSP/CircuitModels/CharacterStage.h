#pragma once

#include "DSP/Core/OnePole.h"
#include "DSP/Spectral/Svf.h"

#include <cstdint>

namespace zygote::dsp
{
/** Optional circuit-INSPIRED colouration (docs/DSP_MATHEMATICS.md section 7). Not an emulation of
    any hardware unit: each model reproduces one documented physical tendency in its simplest
    explainable form, and is measured on its own (THD vs level and frequency, DC, bounds).

    FET-inspired   second-order (even) distortion that grows with gain reduction, the tendency of a
                   JFET used as a voltage-controlled resistor as it is driven towards pinch-off
                   (RESEARCH section 2, Siliconix AN105 / Vishay 70598):
                       y = x + d * k(GR) * (x^2 - <x^2>),  k(GR) = 0.05 + 0.25 * min(GR / 12 dB, 1)
                   <x^2> is a 5 Hz one-pole mean, so the added term carries no DC.
    Transformer-   saturation of the low-frequency content only, the tendency of core flux to grow
    inspired       as V/f (RESEARCH section 2):
                       y = x + d * (tanh(g * l) / g - l),  l = LP_200Hz(x),  g = 1 + 9 d
    d = drive in [0, 1]. With d = 0 both stages return x exactly (bit-identical). */
enum class CharacterType : std::uint8_t
{
    Off = 0,
    FetInspired,
    TransformerInspired,
    Count
};

const char* characterName (CharacterType type) noexcept;

class CharacterChannel
{
public:
    void prepare (double sampleRate) noexcept
    {
        meanSquare.setTimeConstant (1.0 / (2.0 * kPi * 5.0), sampleRate);
        lowBand.setParameters (200.0, 0.70710678118654752440, sampleRate);
        reset();
    }

    void reset() noexcept
    {
        meanSquare.reset();
        lowBand.reset();
    }

    /** fetDrive / transformerDrive in [0, 1]; grDb = current broadband gain reduction. */
    double process (double x, double fetDrive, double transformerDrive, double grDb) noexcept
    {
        const double ms = meanSquare.process (x * x);
        const double low = lowBand.process (x).lp;
        double y = x;
        if (fetDrive > 0.0)
        {
            const double k = 0.05 + 0.25 * std::min (std::max (grDb, 0.0) / 12.0, 1.0);
            y += fetDrive * k * (x * x - ms);
        }
        if (transformerDrive > 0.0)
        {
            const double g = 1.0 + 9.0 * transformerDrive;
            y += transformerDrive * (std::tanh (g * low) / g - low);
        }
        return y;
    }

private:
    OnePole meanSquare;
    Svf lowBand;
};

} // namespace zygote::dsp
