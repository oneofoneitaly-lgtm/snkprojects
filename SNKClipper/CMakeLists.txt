cmake_minimum_required(VERSION 3.22)
if(NOT COMMAND juce_add_plugin)
    message(FATAL_ERROR "Compila dalla cartella principale del repository (CMakeLists.txt in radice)")
endif()

juce_add_plugin(SNKClipper
    VERSION ${SNK_VERSION}
    COMPANY_NAME "SNK Projects"
    COMPANY_WEBSITE "https://snkstudio.it"
    COMPANY_COPYRIGHT "(c) SNK Projects"
    BUNDLE_ID "it.snkprojects.snkclipper"
    PLUGIN_MANUFACTURER_CODE Snkp
    PLUGIN_CODE SnkC
    PRODUCT_NAME "SNK Clipper"
    DESCRIPTION "SNK Clipper by SNK Projects"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Distortion Dynamics
    FORMATS VST3 Standalone)

target_sources(SNKClipper PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(SNKClipper PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(SNKClipper
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if(SNK_SNAPSHOT)
    juce_add_console_app(SNKClipperSnapshot PRODUCT_NAME "SNKClipperSnapshot")
    target_sources(SNKClipperSnapshot PRIVATE tools/Snapshot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_compile_definitions(SNKClipperSnapshot PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_VersionString="1.0.0" JucePlugin_Name="SNK Clipper")
    target_link_libraries(SNKClipperSnapshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_gui_basics)
endif()
