#!/usr/bin/env bash
# The one to run for every build for the real Gloop: makes the .bin, checks that the chip can keep up, and puts the file in Downloads.
# If it is too big or too heavy it says so, and there is no file.
#   scripts/gloop.sh forehead
# What it found goes in a .txt beside the .bin.
set -euo pipefail
cd "$(dirname "$0")/.."
name=${1:-}
[ -n "$name" ] && [ -f "firmware/$name/TheFirmware.h" ] || { echo "which one? $(ls firmware | tr '\n' ' ')" >&2; exit 1; }
if ! command -v arm-none-eabi-g++ >/dev/null; then
  echo "This needs Arm's compiler, once. On a Mac: brew install --cask gcc-arm-embedded" >&2
  exit 1
fi
downloads=${OUT:-$HOME/Downloads}
file=$downloads/$name-gloop.bin
mkdir -p build "$downloads"
rm -f "$file" # so an old one is never taken for this one
report=build/$name-gloop.txt
{ echo "$name, $(git rev-parse --short=7 HEAD 2>/dev/null || echo unknown)$([ -z "$(git status --porcelain 2>/dev/null)" ] || echo ", with changes"), $(date '+%Y-%m-%d %H:%M')"; echo; } | tee "$report"
echo "1 of 2: making it. The first time takes a few minutes."
scripts/make-bin.sh "$name" 2>&1 | tee -a "$report"
echo "2 of 2: checking the load"
ok=1
scripts/check-load.sh "$name" 2>&1 | tee -a "$report" || ok=0
cp "$report" "$downloads/$name-gloop.txt"
if [ "$ok" = 1 ]; then
  cp "build/firmware/$name.bin" "$file"
  echo "READY TO FLASH: $file"
else
  echo "NOT READY: something above is too heavy, so there is no file to flash." >&2
  exit 1
fi
