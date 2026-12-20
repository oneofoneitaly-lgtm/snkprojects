# SNK Projects - compila tutti i plugin con una sola copia di JUCE
cmake_minimum_required(VERSION 3.22)
if(NOT DEFINED SNK_VERSION)
    set(SNK_VERSION 1.0.0)
endif()
project(SNKProjects VERSION ${SNK_VERSION})

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

if(DEFINED JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory(${JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 7.0.12
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

add_subdirectory(SNKTune)
add_subdirectory(SNKVocalChain)
add_subdirectory(SNKReverbDelay)
add_subdirectory(SNKMaster)
add_subdirectory(SNKVocalFx)
add_subdirectory(SNKClipper)
add_subdirectory(SNKPitch)
add_subdirectory(SNKGateClean)
add_subdirectory(SNKVocalSuite)
add_subdirectory(SNKFlow)
add_subdirectory(SNKMelody)
add_subdirectory(SNKTapeStop)
add_subdirectory(SNKAir)
add_subdirectory(SNKBeat)
