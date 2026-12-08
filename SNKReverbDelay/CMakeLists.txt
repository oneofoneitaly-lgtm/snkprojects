cmake_minimum_required(VERSION 3.22)
if(NOT COMMAND juce_add_plugin)
    message(FATAL_ERROR "Compila dalla cartella principale del repository (CMakeLists.txt in radice)")
endif()

juce_add_plugin(SNKReverbDelay
    VERSION ${SNK_VERSION}
    COMPANY_NAME "SNK Projects"
    COMPANY_WEBSITE "https://snkstudio.it"
    COMPANY_COPYRIGHT "(c) SNK Projects"
    BUNDLE_ID "it.snkprojects.snkreverbdelay"
    PLUGIN_MANUFACTURER_CODE Snkp
    PLUGIN_CODE SnkR
    PRODUCT_NAME "SNK Reverb Delay"
    PLUGIN_NAME "SNK Reverb & Delay"
    DESCRIPTION "SNK Reverb & Delay by SNK Projects"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Reverb Delay
    FORMATS VST3 Standalone)

target_sources(SNKReverbDelay PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(SNKReverbDelay PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(SNKReverbDelay
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if(SNK_SNAPSHOT)
    juce_add_console_app(SNKReverbDelaySnapshot PRODUCT_NAME "SNKReverbDelaySnapshot")
    target_sources(SNKReverbDelaySnapshot PRIVATE tools/Snapshot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_compile_definitions(SNKReverbDelaySnapshot PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_VersionString="1.0.0" JucePlugin_Name="SNK Reverb & Delay")
    target_link_libraries(SNKReverbDelaySnapshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_gui_basics)
endif()
