include(Catch)

# ------------------------------------------------------------------------------
#  DSP tests: unit + regression + performance tests of the JUCE-independent library
# ------------------------------------------------------------------------------
add_executable(zygote_tests
    Support/AllocationCounter.cpp
    Unit/SmokeTests.cpp
    Unit/PrimitivesTests.cpp
    Unit/BaselineTests.cpp
    Unit/AvdaTests.cpp
    Unit/AutoAdaptationTests.cpp
    Unit/CharacterTests.cpp
    Unit/SyllableDistanceTests.cpp
    Unit/PitchTrackerTests.cpp
    Unit/BreathTests.cpp
)
target_include_directories(zygote_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(zygote_tests PRIVATE zygote_dsp Catch2::Catch2WithMain)
zygote_apply_compiler_options(zygote_tests)
set_target_properties(zygote_tests PROPERTIES FOLDER "ZYGOTE/Tests")
catch_discover_tests(zygote_tests DISCOVERY_MODE PRE_TEST)

# ------------------------------------------------------------------------------
#  Module test executables for components developed in parallel (header-only, no zygote_dsp
#  link, so a half-edited library source never blocks them). Merged into zygote_tests when the
#  components are integrated.
# ------------------------------------------------------------------------------
foreach(module loudness dereverb)
    if (module STREQUAL "loudness")
        set(module_source Unit/LoudnessTests.cpp)
    else()
        set(module_source Unit/DereverbTests.cpp)
    endif()
    add_executable(zygote_tests_${module} Support/AllocationCounter.cpp ${module_source})
    target_include_directories(zygote_tests_${module} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/Source")
    target_compile_features(zygote_tests_${module} PRIVATE cxx_std_20)
    target_link_libraries(zygote_tests_${module} PRIVATE Catch2::Catch2WithMain)
    zygote_apply_compiler_options(zygote_tests_${module})
    set_target_properties(zygote_tests_${module} PROPERTIES FOLDER "ZYGOTE/Tests")
endforeach()

# ------------------------------------------------------------------------------
#  Plugin integration tests: processor, parameters, state, bus layouts (JUCE side)
# ------------------------------------------------------------------------------
if (ZYGOTE_BUILD_PLUGIN)
    add_executable(zygote_plugin_tests
        Integration/PluginProcessorTests.cpp
        Integration/PresetTests.cpp
        Integration/AutoControllerTests.cpp
    )
    target_link_libraries(zygote_plugin_tests PRIVATE zygote_plugin_shared Catch2::Catch2WithMain)
    set_target_properties(zygote_plugin_tests PROPERTIES FOLDER "ZYGOTE/Tests")
    catch_discover_tests(zygote_plugin_tests DISCOVERY_MODE PRE_TEST)

    # Real VST3 hosting of the built bundle (JUCE's VST3 host implementation).
    add_executable(zygote_vst3_host_tests Integration/Vst3HostTests.cpp)
    target_compile_definitions(zygote_vst3_host_tests PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=0
        ZYGOTE_VST3_PATH="${CMAKE_BINARY_DIR}/Source/ZygoteComp_artefacts/$<CONFIG>/VST3/ZYGOTE COMP.vst3")
    target_link_libraries(zygote_vst3_host_tests PRIVATE
        juce::juce_audio_processors juce::juce_recommended_config_flags Catch2::Catch2WithMain)
    add_dependencies(zygote_vst3_host_tests ZygoteComp_VST3)
    set_target_properties(zygote_vst3_host_tests PROPERTIES FOLDER "ZYGOTE/Tests")
    catch_discover_tests(zygote_vst3_host_tests DISCOVERY_MODE PRE_TEST)
endif()



