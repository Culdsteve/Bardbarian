#!/usr/bin/env bash
# Renders the six audio demos through the Bardbarian engine (48 kHz / 24-bit WAV + 320 kbps MP3).
#   tools/render_demos.sh <path-to-bardrender> <cue.mid> [out-dir] [preset]
set -euo pipefail

R="${1:?path to bardrender}"
MID="${2:?path to MIDI cue}"
OUT="${3:-demos}"
PRESET="${4:-Conan-Style Full Orchestra}"
mkdir -p "$OUT"

render() { "$R" --midi "$MID" --preset "$PRESET" --rate 48000 --bits 24 "$@"; }

# 1. One 8-bar loop, loop-ready: the warm-up pass's reverb/timpani tails wrap into
#    the start, so the file repeats seamlessly when looped in a game engine.
render --out "$OUT/01_Full_Mix_1x_Loop.wav" --loop-ready
# 2. Four passes back-to-back (cold start), then the natural hall tail.
render --out "$OUT/02_Full_Mix_4x_Loop.wav" --loops 4 --tail 4
# 3-6. Section solos: one pass from a cold start plus the natural tail.
render --out "$OUT/03_French_Horns_Solo.wav"      --solo horns    --tail 3
render --out "$OUT/04_Trumpets_Solo.wav"          --solo trumpets --tail 3
render --out "$OUT/05_Trombones_Tuba_Solo.wav"    --solo lowbrass --tail 3
render --out "$OUT/06_Timpani_Solo.wav"           --solo timpani  --tail 3

for f in "$OUT"/*.wav; do
  ffmpeg -nostdin -loglevel error -y -i "$f" -c:a libmp3lame -b:a 320k -ar 48000 "${f%.wav}.mp3"
done
ls -l "$OUT"
