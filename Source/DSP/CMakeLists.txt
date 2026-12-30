# zygote_dsp: every piece of signal processing lives here, independent of JUCE and of any GUI.
# The plugin, the offline renderer and the tests all link this one library.

add_library(zygote_dsp STATIC
    Core/DspInfo.cpp
    Dynamics/BaselineCompressor.cpp
    AVDA/AvdaParameters.cpp
    AVDA/AvdaProcessor.cpp
    AVDA/VoiceAnalyzer.cpp
    Take/TakeSolver.cpp
    Take/TakeArchive.cpp
    Assistant/Assistant.cpp
)

target_include_directories(zygote_dsp PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_compile_features(zygote_dsp PUBLIC cxx_std_20)
zygote_apply_compiler_options(zygote_dsp)
set_target_properties(zygote_dsp PROPERTIES FOLDER "ZYGOTE")
