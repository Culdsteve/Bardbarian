#!/usr/bin/env bash
# Builds the macOS installer package (VST3 + AU + Standalone app).
#   packaging/macos/build_pkg.sh <artefacts-dir> <version> <out.pkg> <extras-dir>
#
# Signing / notarization (all optional; without them the package is built unsigned and
# the bundles are ad-hoc signed):
#   MACOS_DEV_ID_APP        "Developer ID Application: Name (TEAMID)"  (in the active keychain)
#   MACOS_DEV_ID_INSTALLER  "Developer ID Installer: Name (TEAMID)"
#   APPLE_ID, APPLE_TEAM_ID, APPLE_APP_PASSWORD   -> notarytool + stapler
set -euo pipefail
# macOS ships bash 3.2, where "${arr[@]}" of an empty array trips set -u; hence ${arr[@]+"${arr[@]}"} below.

ART="${1:?artefacts dir}"
VERSION="${2:?version}"
OUT_PKG="${3:?output pkg path}"
EXTRAS="${4:?extras dir}"
NAME="Bardbarian"

STAGE="$(mktemp -d)"
mkdir -p "$STAGE/vst3" "$STAGE/au" "$STAGE/app" "$STAGE/extras" "$STAGE/pkgs"
cp -R "$ART/VST3/$NAME.vst3" "$STAGE/vst3/"
cp -R "$ART/AU/$NAME.component" "$STAGE/au/"
cp -R "$ART/Standalone/$NAME.app" "$STAGE/app/"
cp "$EXTRAS"/* "$STAGE/extras/"

if [ -n "${MACOS_DEV_ID_APP:-}" ]; then
  SIGN_ID="$MACOS_DEV_ID_APP"; SIGN_OPTS=(--options runtime --timestamp)
else
  SIGN_ID="-"; SIGN_OPTS=()
  echo "::warning::MACOS_DEV_ID_APP not set - bundles are ad-hoc signed only"
fi
for b in "$STAGE/vst3/$NAME.vst3" "$STAGE/au/$NAME.component" "$STAGE/app/$NAME.app"; do
  codesign --force --deep --sign "$SIGN_ID" ${SIGN_OPTS[@]+"${SIGN_OPTS[@]}"} "$b"
  codesign --verify --deep --strict "$b"
done

component_pkg() { # root install-location identifier output
  local root="$1" loc="$2" id="$3" out="$4" plist="$STAGE/$3.plist"
  pkgbuild --analyze --root "$root" "$plist"
  # never relocate bundles to wherever an older copy happens to live
  /usr/libexec/PlistBuddy -c "Set :0:BundleIsRelocatable false" "$plist" 2>/dev/null || true
  pkgbuild --root "$root" --component-plist "$plist" --install-location "$loc" \
           --identifier "$id" --version "$VERSION" "$out"
}
component_pkg "$STAGE/vst3" "/Library/Audio/Plug-Ins/VST3"       com.bardbarian.synth.vst3 "$STAGE/pkgs/vst3.pkg"
component_pkg "$STAGE/au"   "/Library/Audio/Plug-Ins/Components" com.bardbarian.synth.au   "$STAGE/pkgs/au.pkg"
component_pkg "$STAGE/app"  "/Applications"                      com.bardbarian.synth.app  "$STAGE/pkgs/app.pkg"
pkgbuild --root "$STAGE/extras" --install-location "/Users/Shared/Bardbarian" \
         --identifier com.bardbarian.synth.extras --version "$VERSION" "$STAGE/pkgs/extras.pkg"

cat > "$STAGE/distribution.xml" <<EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>$NAME $VERSION</title>
  <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <domains enable_localSystem="true"/>
  <choices-outline>
    <line choice="vst3"/><line choice="au"/><line choice="app"/><line choice="extras"/>
  </choices-outline>
  <choice id="vst3" title="VST3 plugin"><pkg-ref id="com.bardbarian.synth.vst3"/></choice>
  <choice id="au" title="Audio Unit plugin"><pkg-ref id="com.bardbarian.synth.au"/></choice>
  <choice id="app" title="Standalone application"><pkg-ref id="com.bardbarian.synth.app"/></choice>
  <choice id="extras" title="Example MIDI loops and README (/Users/Shared/Bardbarian)"><pkg-ref id="com.bardbarian.synth.extras"/></choice>
  <pkg-ref id="com.bardbarian.synth.vst3" version="$VERSION">vst3.pkg</pkg-ref>
  <pkg-ref id="com.bardbarian.synth.au" version="$VERSION">au.pkg</pkg-ref>
  <pkg-ref id="com.bardbarian.synth.app" version="$VERSION">app.pkg</pkg-ref>
  <pkg-ref id="com.bardbarian.synth.extras" version="$VERSION">extras.pkg</pkg-ref>
</installer-gui-script>
EOF

PB_SIGN=()
if [ -n "${MACOS_DEV_ID_INSTALLER:-}" ]; then PB_SIGN=(--sign "$MACOS_DEV_ID_INSTALLER" --timestamp); fi
productbuild --distribution "$STAGE/distribution.xml" --package-path "$STAGE/pkgs" ${PB_SIGN[@]+"${PB_SIGN[@]}"} "$OUT_PKG"

if [ -n "${MACOS_DEV_ID_INSTALLER:-}" ] && [ -n "${APPLE_ID:-}" ] && [ -n "${APPLE_TEAM_ID:-}" ] && [ -n "${APPLE_APP_PASSWORD:-}" ]; then
  xcrun notarytool submit "$OUT_PKG" --apple-id "$APPLE_ID" --team-id "$APPLE_TEAM_ID" \
        --password "$APPLE_APP_PASSWORD" --wait
  xcrun stapler staple "$OUT_PKG"
  xcrun stapler validate "$OUT_PKG"
  pkgutil --check-signature "$OUT_PKG"
else
  echo "::warning::Installer not signed/notarized (Developer ID secrets not configured)"
fi
echo "built $OUT_PKG"
