# zygote_render: offline renderer driven by the Python measurement harness (Analysis/Python).
add_executable(zygote_render
    RenderTool/Main.cpp
    RenderTool/WavFile.cpp
)
target_link_libraries(zygote_render PRIVATE zygote_dsp)
zygote_apply_compiler_options(zygote_render)
set_target_properties(zygote_render PROPERTIES FOLDER "ZYGOTE")

# zygote_assistant_exam: what the assistant chooses on 15 s of a voice, judged on the rest of it (run_m14_loudness.py --exam).
add_executable(zygote_assistant_exam AssistantExam/Main.cpp RenderTool/WavFile.cpp)
target_link_libraries(zygote_assistant_exam PRIVATE zygote_dsp)
zygote_apply_compiler_options(zygote_assistant_exam)
set_target_properties(zygote_assistant_exam PROPERTIES FOLDER "ZYGOTE")

# zygote_perf: CPU cost measurement of the DSP engine.
add_executable(zygote_perf PerfTool/Main.cpp)
target_link_libraries(zygote_perf PRIVATE zygote_dsp)
zygote_apply_compiler_options(zygote_perf)
set_target_properties(zygote_perf PROPERTIES FOLDER "ZYGOTE")

# zygote_ui_snapshot: renders the editor off-screen to a PNG (UI review without a host).
if (ZYGOTE_BUILD_PLUGIN)
    add_executable(zygote_ui_snapshot UISnapshot/Main.cpp)
    target_link_libraries(zygote_ui_snapshot PRIVATE zygote_plugin_shared)
    set_target_properties(zygote_ui_snapshot PROPERTIES FOLDER "ZYGOTE")
endif()

# zygote_bench_host: renders audio files through any installed VST3 plug-in (comparison with other
# processors, Analysis/Python/run_m13_competitors.py). A development tool: not shipped, not tested by ctest.
if (ZYGOTE_BUILD_PLUGIN)
    add_executable(zygote_bench_host BenchHost/Main.cpp)
    # Modal loops on: the host pumps the message thread after preparing a plug-in (some finish loading there).
    target_compile_definitions(zygote_bench_host PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(zygote_bench_host PRIVATE
        juce::juce_audio_processors juce::juce_audio_formats juce::juce_recommended_config_flags)
    set_target_properties(zygote_bench_host PROPERTIES FOLDER "ZYGOTE")
endif()
