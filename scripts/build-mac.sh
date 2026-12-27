#!/usr/bin/env bash
# Makes the firmware files, checks them, builds Runr on this Mac, installs the AU and VST3, and has Apple's auval look at the AU.
#   scripts/build-mac.sh          for playing
#   scripts/build-mac.sh --log    for a play test: writes runr-log.txt in Downloads. Never give that build to anyone
# Needs Xcode's command line tools and cmake. It checks what the firmwares do first.
set -euo pipefail
PATH="$PATH:/opt/local/bin:/opt/homebrew/bin:/usr/local/bin"
cd "$(dirname "$0")/.."
[ "$(uname -s)" = Darwin ] || { echo "error: this is for macOS" >&2; exit 1; }
for tool in cmake clang auval codesign; do command -v "$tool" >/dev/null || { echo "error: '$tool' not found" >&2; exit 1; }; done
log=OFF
[ "${1:-}" != --log ] || log=ON
build=build/mac
[ "$log" = OFF ] || build=build/mac-log

echo "==> 1 of 5: the firmware files"
for f in firmware/*/; do scripts/make-firmware.sh "$(basename "$f")"; done

echo "==> 2 of 5: what each firmware does against its BEHAVIOUR.md, and ForeHead against its sketch"
for f in firmware/*/; do scripts/check-behaviour.sh "$(basename "$f")"; done
scripts/check-sketch.sh forehead

echo "==> 3 of 5: Runr's own check (the first build fetches JUCE and takes a few minutes)"
cmake -S plugin -B "$build" -DCMAKE_BUILD_TYPE=Release -DRUNR_LOG="$log" >/dev/null
cmake --build "$build" --target PluginCheck --parallel >"$build/build.log" 2>&1 || { tail -40 "$build/build.log"; echo "FAILED: it doesn't build"; exit 1; }
"$(find "$build" -type f -name PluginCheck -perm -u+x | head -1)" "$build/window.png" build/firmware/*.runr

echo "==> 4 of 5: building and installing"
cmake --build "$build" --target Runr_AU Runr_VST3 Runr_Standalone --parallel >"$build/build.log" 2>&1 || { tail -40 "$build/build.log"; echo "FAILED: the plugin doesn't build"; exit 1; }
for bundle in "$HOME/Library/Audio/Plug-Ins/Components/Gloop Firmware RUNR.component" "$HOME/Library/Audio/Plug-Ins/VST3/Gloop Firmware RUNR.vst3"; do
  [ -d "$bundle" ] || { echo "FAILED: not installed: $bundle"; exit 1; }
  codesign --verify "$bundle" 2>/dev/null || codesign --force --deep --sign - "$bundle"
done

echo "==> 5 of 5: auval"
rm -rf "$HOME/Library/Caches/AudioUnitCache"
killall -9 AudioComponentRegistrar 2>/dev/null || true
for _ in 1 2 3 4 5; do
  if auval -strict -v aumf Runr Rmlb >"$build/auval.log" 2>&1 && grep -q "AU VALIDATION SUCCEEDED" "$build/auval.log"; then
    echo "READY: $(git log -1 --format='%h %s')"
    exit 0
  fi
  sleep 3
done
tail -40 "$build/auval.log"
echo "FAILED: auval"
exit 1
