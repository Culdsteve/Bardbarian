#pragma once
#define JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED 1
#define JUCE_STANDALONE_APPLICATION 1
#define JUCE_USE_CURL 0
#define JUCE_WEB_BROWSER 0
#define JUCE_MODULE_AVAILABLE_juce_core 1
#define JUCE_MODULE_AVAILABLE_juce_audio_basics 1
#define JUCE_MODULE_AVAILABLE_juce_data_structures 1
#define JUCE_MODULE_AVAILABLE_juce_events 1
#define JUCE_MODULE_AVAILABLE_juce_dsp 1
#define JUCE_MODULE_AVAILABLE_juce_audio_formats 1
#define JUCE_DISPLAY_SPLASH_SCREEN 0
// JUCE 8.0.4 sets no byte order for WebAssembly, so its file writers (zip, MIDI, WAV) wrote big-endian
// numbers. WebAssembly is little-endian.
#define JUCE_LITTLE_ENDIAN 1
