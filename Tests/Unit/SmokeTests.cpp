#include "DSP/Core/DspInfo.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

TEST_CASE ("DSP library links and reports its version", "[smoke]")
{
    using zygote::dsp::DspInfo;
    const std::string expected = std::to_string (DspInfo::major) + "." + std::to_string (DspInfo::minor) + "."
                                 + std::to_string (DspInfo::patch);
    REQUIRE (expected == DspInfo::versionString());
}
