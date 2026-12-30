#pragma once

#include "DSP/Take/TakeStore.h"

#include <cstdint>
#include <vector>

namespace zygote::dsp
{
/** A take as bytes, for the saved session: a small header, the settings of the readings, then one column after the
    other (levels in hundredths of a dB as differences from the tick before, the rest in coarser steps), so that a
    general compressor finds the repetitions. About 28 bytes per tick before compression. */
struct TakeArchive
{
    [[nodiscard]] static std::vector<std::uint8_t> write (const TakeStore& take);
    /** False (and an empty take) when the bytes are not a take. */
    [[nodiscard]] static bool read (const std::uint8_t* data, std::size_t size, TakeStore& take);
};

} // namespace zygote::dsp
