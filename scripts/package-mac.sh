#!/usr/bin/env bash
# Builds the Mac release, for Apple Silicon and Intel, checks it, and puts the zip in build/release.
set -euo pipefail
PATH="$PATH:/opt/local/bin:/opt/homebrew/bin:/usr/local/bin"
cd "$(dirname "$0")/.."
[ "$(uname -s)" = Darwin ] || { echo "error: this is for macOS" >&2; exit 1; }
source scripts/names.sh
grep -q "^VERSION=\"$VERSION\"" scripts/install-mac.sh || { echo "error: scripts/install-mac.sh has another version" >&2; exit 1; }
build=build/mac-release out=build/mac-release/zip zip="$PWD/build/release/${PRODUCT// /.}-$VERSION-macOS.zip"
for f in firmware/*/; do scripts/make-firmware.sh "$(basename "$f")"; done
cmake -S plugin -B "$build" -DCMAKE_BUILD_TYPE=Release -DRUNR_LOG=OFF "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" >/dev/null
echo "Building the Mac files, for both kinds of Mac"
cmake --build "$build" --target PluginCheck Runr_AU Runr_VST3 Runr_Standalone --parallel >"$build/build.log" 2>&1 || { tail -40 "$build/build.log"; echo "FAILED: it doesn't build"; exit 1; }
"$(find "$build" -type f -name PluginCheck -perm -u+x | head -1)" "$build/window.png" build/firmware/*.runr
killall -9 AudioComponentRegistrar 2>/dev/null || true
for try in 1 2 3 4 5; do # the build leaves this version installed, so Apple's own check can look at it
  auval -strict -v aumf Runr Rmlb >"$build/auval.log" 2>&1 && break
  [ "$try" -lt 5 ] || { tail -40 "$build/auval.log"; echo "FAILED: auval"; exit 1; }
  sleep 3
done
rm -rf "$out" "$zip"
mkdir -p "$out" build/release
for kind in "AU/$PRODUCT.component" "VST3/$PRODUCT.vst3" "Standalone/$PRODUCT.app"; do
  mkdir -p "$out/$(dirname "$kind")"
  ditto "$build/Runr_artefacts/Release/$kind" "$out/$kind"
  codesign --force --deep --sign - "$out/$kind"
  codesign --verify --deep "$out/$kind"
  binary="$out/$kind/Contents/MacOS/$PRODUCT"
  case "$(lipo -archs "$binary")" in "x86_64 arm64" | "arm64 x86_64") ;; *) echo "error: $kind isn't for both kinds of Mac" >&2; exit 1 ;; esac
  ! grep -q "runr-log.txt" "$binary" || { echo "error: $kind writes a log, which no release may" >&2; exit 1; }
done
cp LICENSE plugin/NOTICES.txt plugin/art/OFL.txt "$out/"
(cd "$out" && zip -qry "$zip" .)
echo "MAC READY: $zip"
