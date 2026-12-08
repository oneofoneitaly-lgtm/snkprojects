cmake_minimum_required(VERSION 3.22)
if(NOT DEFINED SNK_VERSION)
    set(SNK_VERSION 1.0.0)
endif()
project(SNKTune VERSION ${SNK_VERSION})

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    # runtime statico: il plugin funziona senza installare i Visual C++ Redistributable
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# JUCE: usa una cartella locale se indicata, altrimenti la scarica da GitHub
if(COMMAND juce_add_plugin)
    # JUCE gia' caricato dal CMakeLists principale
elseif(DEFINED JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory(${JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 7.0.12
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

juce_add_plugin(SNKTune
    COMPANY_NAME "SNK Projects"
    COMPANY_WEBSITE "https://snkstudio.it"
    COMPANY_COPYRIGHT "(c) SNK Projects"
    BUNDLE_ID "it.snkprojects.snktune"
    PLUGIN_MANUFACTURER_CODE Snkp
    PLUGIN_CODE SnkT
    PRODUCT_NAME "SNK Tune"
    DESCRIPTION "SNK Tune - autotune by SNK Projects"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Pitch Shift
    FORMATS VST3 Standalone)

target_sources(SNKTune PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(SNKTune PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(SNKTune
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# ------------------------------------------------------------------
# Strumento interno per generare lo screenshot di anteprima (non distribuito)
option(SNK_SNAPSHOT "Compila lo strumento screenshot" OFF)
if(SNK_SNAPSHOT)
    juce_add_console_app(SNKTuneSnapshot PRODUCT_NAME "SNKTuneSnapshot")
    target_sources(SNKTuneSnapshot PRIVATE tools/Snapshot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_compile_definitions(SNKTuneSnapshot PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_VersionString="1.0.0" JucePlugin_Name="SNK Tune")
    target_link_libraries(SNKTuneSnapshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_gui_basics)
endif()
