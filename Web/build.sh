#!/bin/bash
# Builds Bardbarian Web (the engine as WebAssembly) into Web/site/. Needs Emscripten (emcc on the PATH).
#   Web/build.sh [path-to-JUCE-8.0.4]   (downloads JUCE 8.0.4 when no path is given)
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(dirname "$HERE")"
OBJ="$ROOT/build-web"
mkdir -p "$OBJ"
JUCE_SRC="$1"
if [ -z "$JUCE_SRC" ]; then
    JUCE_SRC="$OBJ/JUCE-src"
    [ -d "$JUCE_SRC/modules" ] || git clone --depth 1 --branch 8.0.4 https://github.com/juce-framework/JUCE.git "$JUCE_SRC"
fi
JUCE="$OBJ/juce-wasm"
if [ ! -f "$JUCE/.patched" ]; then
    rm -rf "$JUCE"; mkdir -p "$JUCE"
    cp -r "$JUCE_SRC/modules" "$JUCE/"
    bash "$HERE/patch-juce.sh" "$JUCE"
    touch "$JUCE/.patched"
fi
FLAGS="-std=c++17 -O2 -DNDEBUG -include $HERE/web-prefix.h -I$HERE -I$JUCE/modules -I$ROOT/Source -I$ROOT/ThirdParty/shine -fexceptions"
OBJS=()
compile() {   # source object [flags]
    if [ ! -f "$2" ] || [ "$1" -nt "$2" ] || [ "$HERE/WebAppConfig.h" -nt "$2" ] || [ "$HERE/web-prefix.h" -nt "$2" ]; then echo "  $(basename "$1")"; em++ $FLAGS -c "$1" -o "$2"; fi
    OBJS+=("$2")
}
for m in juce_core juce_events juce_data_structures juce_audio_basics juce_audio_formats juce_dsp; do
    compile "$JUCE/modules/$m/$m.cpp" "$OBJ/$m.o"
done
for e in Theory Clip NameGenerator Generator ExtraModes ModeTables Transforms HybridSynth DrumKit SynthPresets Mixer FxChain ArpPlayer Mp3Writer OfflineRenderer OrchestraEngine Composer Score; do
    compile "$ROOT/Source/Engine/$e.cpp" "$OBJ/eng_$e.o"
done
for c in "$ROOT"/ThirdParty/shine/*.c; do
    o="$OBJ/shine_$(basename "$c" .c).o"
    if [ ! -f "$o" ] || [ "$c" -nt "$o" ]; then echo "  $(basename "$c")"; emcc -O2 -I"$ROOT/ThirdParty/shine" -c "$c" -o "$o"; fi
    OBJS+=("$o")
done
compile "$HERE/JuceWasmGlue.cpp" "$OBJ/JuceWasmGlue.o"
compile "$HERE/BardWeb.cpp" "$OBJ/BardWeb.o"
mkdir -p "$HERE/site"
echo "  linking"
em++ -O2 -fexceptions "${OBJS[@]}" -o "$HERE/site/bardbarian.js" \
    -lembind -sMODULARIZE=1 -sEXPORT_NAME=BardbarianEngine -sENVIRONMENT=web,worker,node \
    -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=64MB -sSTACK_SIZE=1MB \
    -sEXPORTED_RUNTIME_METHODS=FS
cp "$HERE"/www/* "$HERE/site/"
echo "Built $HERE/site (open it through a web server, e.g. python3 -m http.server -d Web/site)"
