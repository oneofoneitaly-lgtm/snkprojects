cmake_minimum_required(VERSION 3.22)
if(NOT COMMAND juce_add_plugin)
    message(FATAL_ERROR "Compila dalla cartella principale del repository (CMakeLists.txt in radice)")
endif()

juce_add_plugin(SNKBeat
    VERSION ${SNK_VERSION}
    COMPANY_NAME "SNK Projects"
    COMPANY_WEBSITE "https://snkstudio.it"
    COMPANY_COPYRIGHT "(c) SNK Projects"
    BUNDLE_ID "it.snkprojects.snkbeat"
    PLUGIN_MANUFACTURER_CODE Snkp
    PLUGIN_CODE SnkB
    PRODUCT_NAME "SNK Beat"
    DESCRIPTION "SNK Beat by SNK Projects"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth Generator
    FORMATS VST3 Standalone)

target_sources(SNKBeat PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(SNKBeat PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(SNKBeat
    PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if(SNK_SNAPSHOT)
    juce_add_console_app(SNKBeatSnapshot PRODUCT_NAME "SNKBeatSnapshot")
    target_sources(SNKBeatSnapshot PRIVATE tools/Snapshot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_compile_definitions(SNKBeatSnapshot PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_VersionString="1.0.0" JucePlugin_Name="SNK Beat")
    target_link_libraries(SNKBeatSnapshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_gui_basics juce::juce_audio_formats)
endif()
