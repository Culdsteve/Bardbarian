#!/bin/bash
# JUCE 8.0.4's juce_core / juce_data_structures miss two WebAssembly branches; add them to a JUCE copy.
set -e
J="$1/modules"
sed -i 's/^       #if JUCE_LINUX || JUCE_BSD\(\r\?\)$/       #if JUCE_LINUX || JUCE_BSD || JUCE_WASM\1/' "$J/juce_core/native/juce_ThreadPriorities_native.h"
sed -i 's/^   #elif JUCE_LINUX || JUCE_BSD || JUCE_ANDROID\(\r\?\)$/   #elif JUCE_LINUX || JUCE_BSD || JUCE_ANDROID || JUCE_WASM\1/' "$J/juce_data_structures/app_properties/juce_PropertiesFile.cpp"
grep -q "JUCE_BSD || JUCE_WASM" "$J/juce_core/native/juce_ThreadPriorities_native.h"
grep -q "JUCE_ANDROID || JUCE_WASM" "$J/juce_data_structures/app_properties/juce_PropertiesFile.cpp"
echo "JUCE patched for WebAssembly"
