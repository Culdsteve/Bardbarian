#!/usr/bin/env bash
# Installs Bardbarian for the current user (no root needed).
#   ./install.sh                -> ~/.vst3 and ~/.local/bin
#   sudo ./install.sh --system  -> /usr/local/lib/vst3 and /usr/local/bin
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
if [ "${1:-}" = "--system" ]; then VST3=/usr/local/lib/vst3; BIN=/usr/local/bin
else VST3="$HOME/.vst3"; BIN="$HOME/.local/bin"; fi
mkdir -p "$VST3" "$BIN"
rm -rf "$VST3/Bardbarian.vst3"
cp -R "$HERE/Bardbarian.vst3" "$VST3/"
install -m 755 "$HERE/Bardbarian" "$BIN/bardbarian"
install -m 755 "$HERE/bardgen" "$BIN/bardgen"
echo "Installed VST3 to $VST3, standalone 'bardbarian' and 'bardgen' to $BIN"
