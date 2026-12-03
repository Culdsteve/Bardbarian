#!/usr/bin/env bash
# Renders the example loops with bardgen: one per style, MIDI + MP3 (+ WAV with --wav).
#   tools/render_demos.sh <path-to-bardgen> [out-dir] [--wav] [--kbps N]
set -euo pipefail
G="${1:?path to bardgen}"
OUT="${2:-demos}"
shift $(( $# >= 2 ? 2 : 1 ))
WAV=0; KBPS=192
while [ $# -gt 0 ]; do
  case "$1" in --wav) WAV=1 ;; --kbps) KBPS="$2"; shift ;; esac; shift
done
mkdir -p "$OUT"

# name | style | key | length (s) | seed | preset (optional)
while IFS='|' read -r name style key len seed preset; do
  [ -z "$name" ] && continue
  args=(--style "$style" --key "$key" --length "$len" --seed "$seed" --kbps "$KBPS"
        --mid "$OUT/$name.mid" --mp3 "$OUT/$name.mp3")
  [ "$WAV" = 1 ] && args+=(--wav "$OUT/$name.wav")
  [ -n "$preset" ] && args+=(--preset "$preset")
  "$G" "${args[@]}"
done <<'LIST'
01_Forge_March_Gm|forge|G|60|1982|
02_Riders_of_Wrath_Dm|wrath|D|45|666|
03_Wheel_of_Toil_Am|wheel|A|60|7|
04_Steel_Fanfare_Gm|fanfare|G|45|24|
05_Tender_Oath_Dm|tender|D|45|5|Tender Chamber
06_Funeral_Pyre_Cm|pyre|C|60|9|
07_Hyborian_Battle_Em|battle|E|30|13|Forged Steel (gritty)
LIST
ls -l "$OUT"
