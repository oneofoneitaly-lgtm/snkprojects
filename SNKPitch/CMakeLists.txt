cmake_minimum_required(VERSION 3.22)
if(NOT COMMAND juce_add_plugin)
    message(FATAL_ERROR "Compila dalla cartella principale del repository (CMakeLists.txt in radice)")
endif()

juce_add_plugin(SNKPitch
    VERSION ${SNK_VERSION}
    COMPANY_NAME "SNK Projects"
    COMPANY_WEBSITE "https://snkstudio.it"
    COMPANY_COPYRIGHT "(c) SNK Projects"
    BUNDLE_ID "it.snkprojects.snkpitch"
    PLUGIN_MANUFACTURER_CODE Snkp
    PLUGIN_CODE SnkP
    PRODUCT_NAME "SNK Pitch"
    DESCRIPTION "SNK Pitch by SNK Projects"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Pitch Shift
    FORMATS VST3 Standalone)

target_sources(SNKPitch PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(SNKPitch PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(SNKPitch
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if(SNK_SNAPSHOT)
    juce_add_console_app(SNKPitchSnapshot PRODUCT_NAME "SNKPitchSnapshot")
    target_sources(SNKPitchSnapshot PRIVATE tools/Snapshot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_compile_definitions(SNKPitchSnapshot PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_VersionString="1.0.0" JucePlugin_Name="SNK Pitch")
    target_link_libraries(SNKPitchSnapshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_gui_basics)
endif()
