cmake_minimum_required(VERSION 3.22)
if(NOT COMMAND juce_add_plugin)
    message(FATAL_ERROR "Compila dalla cartella principale del repository (CMakeLists.txt in radice)")
endif()

juce_add_plugin(SNKMelody
    VERSION ${SNK_VERSION}
    COMPANY_NAME "SNK Projects"
    COMPANY_WEBSITE "https://snkstudio.it"
    COMPANY_COPYRIGHT "(c) SNK Projects"
    BUNDLE_ID "it.snkprojects.snkmelody"
    PLUGIN_MANUFACTURER_CODE Snkp
    PLUGIN_CODE SnkY
    PRODUCT_NAME "SNK Melody"
    DESCRIPTION "SNK Melody by SNK Projects"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth Generator
    FORMATS VST3 Standalone)

target_sources(SNKMelody PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(SNKMelody PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(SNKMelody
    PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if(SNK_SNAPSHOT)
    juce_add_console_app(SNKMelodySnapshot PRODUCT_NAME "SNKMelodySnapshot")
    target_sources(SNKMelodySnapshot PRIVATE tools/Snapshot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_compile_definitions(SNKMelodySnapshot PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_VersionString="1.0.0" JucePlugin_Name="SNK Melody")
    target_link_libraries(SNKMelodySnapshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_gui_basics juce::juce_audio_formats)
endif()
