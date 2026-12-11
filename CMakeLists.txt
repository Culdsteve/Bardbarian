cmake_minimum_required(VERSION 3.22)

project(Bardbarian VERSION 3.5.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(BARD_BUILD_PLUGIN "Build the VST3 + Standalone plugin" ON)
option(BARD_BUILD_RENDER_TOOL "Build the headless demo render / self-test tool" OFF)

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
# JUCE 8: fetched automatically. Point FETCHCONTENT_SOURCE_DIR_JUCE at a local
# checkout to build offline.
# ---------------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# ---------------------------------------------------------------------------
# shine: fixed-point MP3 encoder (LGPL v2), vendored in ThirdParty/shine
# ---------------------------------------------------------------------------
add_library(shine_mp3 STATIC
    ThirdParty/shine/bitstream.c
    ThirdParty/shine/huffman.c
    ThirdParty/shine/l3bitstream.c
    ThirdParty/shine/l3loop.c
    ThirdParty/shine/l3mdct.c
    ThirdParty/shine/l3subband.c
    ThirdParty/shine/layer3.c
    ThirdParty/shine/reservoir.c
    ThirdParty/shine/tables.c)
target_include_directories(shine_mp3 PUBLIC ThirdParty/shine)
if(MSVC)
    target_compile_options(shine_mp3 PRIVATE /W0 /O2)
    target_compile_definitions(shine_mp3 PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(shine_mp3 PRIVATE -w -O2)
endif()

# ---------------------------------------------------------------------------
# Bardbarian orchestra: the hybrid orchestral synth and the score composer
# (plain C++17, no JUCE), shared by the plugin and the render tool.
# ---------------------------------------------------------------------------
add_library(BardOrchestra STATIC
    Source/Engine/OrchestraEngine.cpp
    Source/Engine/Composer.cpp
    Source/Engine/Score.cpp)
target_include_directories(BardOrchestra PUBLIC Source/Engine)
if(NOT MSVC)
    target_compile_options(BardOrchestra PRIVATE -O3)
endif()

set(BARD_ENGINE_SOURCES
    Source/Engine/Theory.cpp
    Source/Engine/Clip.cpp
    Source/Engine/NameGenerator.cpp
    Source/Engine/Generator.cpp
    Source/Engine/ExtraModes.cpp
    Source/Engine/ModeTables.cpp
    Source/Engine/HostedPresets.cpp
    Source/Engine/Transforms.cpp
    Source/Engine/HybridSynth.cpp
    Source/Engine/DrumKit.cpp
    Source/Engine/SynthPresets.cpp
    Source/Engine/Mixer.cpp
    Source/Engine/FxChain.cpp
    Source/Engine/ArpPlayer.cpp
    Source/Engine/Mp3Writer.cpp
    Source/Engine/OfflineRenderer.cpp)

# ---------------------------------------------------------------------------
# Plugin: VST3 + Standalone (+ AU on macOS)
# ---------------------------------------------------------------------------
if(BARD_BUILD_PLUGIN)
    set(BARD_FORMATS VST3 Standalone)
    if(APPLE)
        list(APPEND BARD_FORMATS AU)
    endif()

    juce_add_plugin(Bardbarian
        COMPANY_NAME "Bardbarian Audio"
        PRODUCT_NAME "Bardbarian"
        BUNDLE_ID "com.bardbarian.synth"
        PLUGIN_MANUFACTURER_CODE Bdba
        PLUGIN_CODE Bdb2
        FORMATS ${BARD_FORMATS}
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT TRUE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE
        COPY_PLUGIN_AFTER_BUILD FALSE
        VST3_CATEGORIES Instrument Synth Generator
        AU_MAIN_TYPE kAudioUnitType_MusicDevice
        DESCRIPTION "Epic barbarian arpeggio & motif generator with a hybrid orchestral synth")

    target_sources(Bardbarian PRIVATE
        ${BARD_ENGINE_SOURCES}
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/GUI/Themes.cpp
        Source/GUI/PianoRoll.cpp
        Source/GUI/Widgets.cpp
        Source/GUI/SynthPanel.cpp
        Source/GUI/FxPanel.cpp
        Source/GUI/PatternPanel.cpp
        Source/GUI/InstrumentPanel.cpp
        Source/GUI/BatchPanel.cpp)

    target_include_directories(Bardbarian PRIVATE Source)

    target_compile_definitions(Bardbarian PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_PLUGINHOST_VST3=1
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0
        JUCE_STANDALONE_FILTER_WINDOW_USE_KIOSK_MODE=0)

    target_link_libraries(Bardbarian
        PRIVATE
            BardOrchestra
            shine_mp3
            juce::juce_audio_utils
            juce::juce_audio_processors
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags)
endif()

# ---------------------------------------------------------------------------
# Render tool: renders the audio demos with the exact plugin engine and runs
# the engine self-test (used by CI).
# ---------------------------------------------------------------------------
if(BARD_BUILD_RENDER_TOOL)
    juce_add_console_app(BardbarianRender PRODUCT_NAME "BardbarianRender")
    target_sources(BardbarianRender PRIVATE ${BARD_ENGINE_SOURCES} Tools/RenderDemos.cpp)
    target_include_directories(BardbarianRender PRIVATE Source)
    target_compile_definitions(BardbarianRender PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(BardbarianRender
        PRIVATE BardOrchestra shine_mp3 juce::juce_audio_formats juce::juce_dsp juce::juce_audio_basics juce::juce_data_structures
        PUBLIC juce::juce_recommended_config_flags)
endif()
