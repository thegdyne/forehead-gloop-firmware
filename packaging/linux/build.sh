#!/usr/bin/env bash
# Inside the container (scripts/package-linux.sh runs it).
set -euo pipefail
cd "$(dirname "$0")/../.."
source scripts/names.sh
build=build/linux-release made=build/linux-release/Runr_artefacts/Release deb="build/linux-release/deb" at="/opt/rumination-lab/$SLUG"
export CC=clang CXX=clang++
for f in firmware/*/; do scripts/make-firmware.sh "$(basename "$f")"; done
echo "Building the Linux files"
mkdir -p "$build" build/release
{ cmake -S plugin -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DRUNR_LOG=OFF ${JUCE_FOLDER:+"-DFETCHCONTENT_SOURCE_DIR_JUCE=$JUCE_FOLDER"} &&
  cmake --build "$build" --target PluginCheck Runr_VST3 Runr_Standalone; } >"$build/build.log" 2>&1 || { tail -40 "$build/build.log"; echo "FAILED: it doesn't build"; exit 1; }
xvfb-run -a "$build/PluginCheck_artefacts/Release/PluginCheck" "$build/window.png" build/firmware/*.runr
! grep -rq "runr-log.txt" "$made" || { echo "error: this build writes a log, which no release may" >&2; exit 1; }
rm -rf "$deb"
mkdir -p "$deb/DEBIAN" "$deb$at" "$deb/usr/bin" "$deb/usr/lib/vst3" "$deb/usr/share/applications" "$deb/usr/share/icons/hicolor/512x512/apps" "$deb/usr/share/doc/$SLUG"
cp "$made/Standalone/$PRODUCT" "$deb$at/$SLUG"
printf '#!/bin/sh\nexport LD_LIBRARY_PATH=/usr/lib/x86_64-linux-gnu/pipewire-0.3/jack${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}\nexec %s/%s "$@"\n' "$at" "$SLUG" > "$deb/usr/bin/$SLUG"
chmod 755 "$deb/usr/bin/$SLUG"
cp -r "$made/VST3/$PRODUCT.vst3" "$deb/usr/lib/vst3/"
cp packaging/icon.png "$deb/usr/share/icons/hicolor/512x512/apps/$SLUG.png"
cat plugin/NOTICES.txt LICENSE plugin/art/OFL.txt > "$deb/usr/share/doc/$SLUG/copyright"
cat > "$deb/usr/share/applications/$SLUG.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=$PRODUCT
Comment=Rumination Lab
Exec=/usr/bin/$SLUG
Icon=$SLUG
Categories=AudioVideo;Audio;
DESKTOP
cat > "$deb/DEBIAN/control" <<CONTROL
Package: $SLUG
Version: $VERSION
Architecture: amd64
Maintainer: Rumination Lab
Depends: libc6 (>= 2.38), libstdc++6, libasound2t64 | libasound2, libfreetype6, libfontconfig1, libcurl4t64 | libcurl4
Recommends: pipewire-jack | libjack-jackd2-0
Description: $PRODUCT standalone app and VST3
CONTROL
dpkg-deb --build --root-owner-group "$deb" "build/release/${SLUG}_${VERSION}_amd64.deb"
tar -C "$made/VST3" -czf "build/release/$SLUG-$VERSION-vst3-linux.tar.gz" "$PRODUCT.vst3"
echo "LINUX READY: build/release"
