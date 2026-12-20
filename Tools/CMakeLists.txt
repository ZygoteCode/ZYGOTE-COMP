# zygote_render: offline renderer driven by the Python measurement harness (Analysis/Python).
add_executable(zygote_render
    RenderTool/Main.cpp
    RenderTool/WavFile.cpp
)
target_link_libraries(zygote_render PRIVATE zygote_dsp)
zygote_apply_compiler_options(zygote_render)
set_target_properties(zygote_render PROPERTIES FOLDER "ZYGOTE")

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
