#pragma once
// Force-included into every file of the WebAssembly build (JUCE 8.0.4 misses these includes on wasm).
#include <iterator>
#include <type_traits>
#include <emscripten.h>
#include "WebAppConfig.h"
