# ------------------------------------------------------------------------------
#  Shared plugin code
#  An INTERFACE library holding the processor, editor, parameter and preset sources, so that the
#  plugin target and the integration tests compile exactly the same code.
# ------------------------------------------------------------------------------
add_library(zygote_plugin_shared INTERFACE)

# Factory presets are embedded in the binary so the plugin never depends on installed files.
file(GLOB_RECURSE ZYGOTE_FACTORY_PRESET_FILES CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/Presets/Factory/*.json")
if (ZYGOTE_FACTORY_PRESET_FILES)
    juce_add_binary_data(zygote_factory_presets
        HEADER_NAME ZygoteFactoryPresets.h
        NAMESPACE ZygoteFactoryPresets
        SOURCES ${ZYGOTE_FACTORY_PRESET_FILES})
    set_target_properties(zygote_factory_presets PROPERTIES FOLDER "ZYGOTE")
    target_link_libraries(zygote_plugin_shared INTERFACE zygote_factory_presets)
endif()

target_sources(zygote_plugin_shared INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/PluginProcessor/PluginProcessor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/PluginEditor/PluginEditor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Parameters/ParameterLayout.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Presets/PresetManager.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Utilities/AutoController.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Utilities/EditHistory.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Utilities/TakeController.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Utilities/AssistantController.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Utilities/BackgroundThread.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/UI/PresetBar.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/UI/ZygoteLookAndFeel.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/UI/Meters.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/UI/Controls.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/UI/TakePanel.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/UI/AssistantPanel.cpp"
)

target_include_directories(zygote_plugin_shared INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")

target_compile_definitions(zygote_plugin_shared INTERFACE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_MODAL_LOOPS_PERMITTED=0
    ZYGOTE_VERSION_STRING="${PROJECT_VERSION}"
)

target_link_libraries(zygote_plugin_shared INTERFACE
    zygote_dsp
    juce::juce_audio_utils
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
)

# ------------------------------------------------------------------------------
#  Plugin target
# ------------------------------------------------------------------------------
juce_add_plugin(ZygoteComp
    COMPANY_NAME                "ZygoteCode"
    COMPANY_WEBSITE             "https://github.com/ZygoteCode/ZYGOTE-COMP"
    BUNDLE_ID                   "com.zygotecode.zygotecomp"
    PLUGIN_MANUFACTURER_CODE    Zygt
    PLUGIN_CODE                 ZgCp
    PRODUCT_NAME                "ZYGOTE COMP"
    PLUGIN_NAME                 "ZYGOTE COMP"
    DESCRIPTION                 "Adaptive vocal dynamics processor"
    VERSION                     "${PROJECT_VERSION}"
    FORMATS                     VST3 Standalone
    VST3_CATEGORIES             Fx Dynamics
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     ${ZYGOTE_COPY_PLUGIN}
    VST3_AUTO_MANIFEST          TRUE
)

target_link_libraries(ZygoteComp PRIVATE zygote_plugin_shared)
set_target_properties(ZygoteComp PROPERTIES FOLDER "ZYGOTE")
