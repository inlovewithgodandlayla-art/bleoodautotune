include(FetchContent)
FetchContent_Declare(juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        7.0.12
    GIT_SHALLOW    ON)
FetchContent_MakeAvailable(juce)

juce_add_plugin(BLEOODTUNE
    COMPANY_NAME               "Bleood"
    PRODUCT_NAME               "BLEOODTUNE"
    PLUGIN_MANUFACTURER_CODE   Bleo
    PLUGIN_CODE                Bltn
    FORMATS                    VST3
    VST3_CATEGORIES            Fx "Pitch Shift"
    IS_SYNTH                   FALSE
    NEEDS_MIDI_INPUT           FALSE
    NEEDS_MIDI_OUTPUT          FALSE
    IS_MIDI_EFFECT             FALSE
    COPY_PLUGIN_AFTER_BUILD    FALSE)

target_sources(BLEOODTUNE PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(BLEOODTUNE PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(BLEOODTUNE
    PRIVATE
        bleoodtune
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
