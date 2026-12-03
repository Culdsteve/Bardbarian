cmake_minimum_required(VERSION 3.22)

project(Bardbarian VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# BARD_CLI_ONLY=ON builds only the engine and the bardgen command-line tool (no JUCE download).
option(BARD_CLI_ONLY "Build only the engine and bardgen" OFF)

if(APPLE)
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
endif()

if(MSVC)
    # static runtime: the plugin needs no VC++ redistributable
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# ---------------------------------------------------------------------------
# shine: fixed-point MP3 encoder (LGPL), vendored in ThirdParty/shine
# ---------------------------------------------------------------------------
file(GLOB SHINE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/shine/lib/*.c)
add_library(shine STATIC ${SHINE_SOURCES})
target_include_directories(shine PUBLIC ThirdParty/shine/lib)
if(MSVC)
    target_compile_options(shine PRIVATE /W0 /O2)
    target_compile_definitions(shine PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(shine PRIVATE -w -O2)
endif()

# ---------------------------------------------------------------------------
# Engine: synth, composer, score/MIDI, offline render, WAV/MP3 (plain C++17)
# ---------------------------------------------------------------------------
add_library(BardEngine STATIC
    Source/Engine/OrchestraEngine.cpp
    Source/Engine/Composer.cpp
    Source/Engine/Score.cpp
    Source/Engine/AudioExport.cpp)
target_include_directories(BardEngine PUBLIC Source/Engine)
target_link_libraries(BardEngine PUBLIC shine)
if(NOT MSVC)
    target_compile_options(BardEngine PRIVATE -O3)
endif()

add_executable(bardgen Source/Cli/Main.cpp)
target_link_libraries(bardgen PRIVATE BardEngine)

if(BARD_CLI_ONLY)
    return()
endif()

# ---------------------------------------------------------------------------
# JUCE: fetched automatically. Point FETCHCONTENT_SOURCE_DIR_JUCE at a local
# checkout to build offline.
# ---------------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# ---------------------------------------------------------------------------
# Plugin: VST3 (+ AU on macOS) + Standalone
# ---------------------------------------------------------------------------
set(BARD_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND BARD_FORMATS AU)
endif()

juce_add_plugin(Bardbarian
    PRODUCT_NAME "Bardbarian"
    COMPANY_NAME "Bardbarian Audio"
    BUNDLE_ID "com.bardbarian.synth"
    PLUGIN_MANUFACTURER_CODE Bdba
    PLUGIN_CODE Bdb2
    FORMATS ${BARD_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth Generator
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    MICROPHONE_PERMISSION_ENABLED FALSE)

target_sources(Bardbarian PRIVATE
    Source/Plugin/PluginProcessor.cpp
    Source/Plugin/PluginEditor.cpp
    Source/Plugin/ScoreView.cpp)

target_compile_definitions(Bardbarian PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Bardbarian
    PRIVATE
        BardEngine
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
