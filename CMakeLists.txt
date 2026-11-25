cmake_minimum_required(VERSION 3.22)

project(Bardbarian VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(APPLE)
    # Universal binary (Apple Silicon + Intel) unless the caller overrides it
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
# Synthesis engine (plain C++17, shared by plugin and renderer)
# ---------------------------------------------------------------------------
add_library(BardEngine STATIC Source/Engine/OrchestraEngine.cpp)
target_include_directories(BardEngine PUBLIC Source/Engine)
if(NOT MSVC)
    target_compile_options(BardEngine PRIVATE -O3)
endif()

# ---------------------------------------------------------------------------
# Plugin: VST3 + AU (macOS) + Standalone
# ---------------------------------------------------------------------------
set(BARD_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND BARD_FORMATS AU)
endif()

juce_add_plugin(Bardbarian
    PRODUCT_NAME "Bardbarian Orchestra"
    COMPANY_NAME "Bardbarian Audio"
    BUNDLE_ID "com.bardbarian.orchestra"
    PLUGIN_MANUFACTURER_CODE Bdba
    PLUGIN_CODE Bdbo
    FORMATS ${BARD_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    MICROPHONE_PERMISSION_ENABLED FALSE)

target_sources(Bardbarian PRIVATE
    Source/Plugin/PluginProcessor.cpp
    Source/Plugin/PluginEditor.cpp)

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

# ---------------------------------------------------------------------------
# Offline renderer: plays a MIDI file through the same engine into a WAV
# ---------------------------------------------------------------------------
juce_add_console_app(bardrender PRODUCT_NAME "bardrender")
target_sources(bardrender PRIVATE Source/Renderer/Main.cpp)
target_compile_definitions(bardrender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(bardrender
    PRIVATE
        BardEngine
        juce::juce_audio_basics
        juce::juce_audio_formats
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
