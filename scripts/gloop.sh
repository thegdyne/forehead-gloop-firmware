#!/usr/bin/env bash
# The one to run for every build for the real Gloop. It checks the firmware against its BEHAVIOUR.md and its sketch, makes the .bin, plays it on an imitation of
# the board, and puts the file in Downloads. No file unless it behaves, matches, fits, starts, sounds, and leaves the chip room to spare. Everything it needs is fetched the first time, into build.
#   scripts/gloop.sh forehead
# What it found goes in a .txt beside the .bin.
set -euo pipefail
cd "$(dirname "$0")/.."
name=${1:-}
[ -n "$name" ] && [ -f "firmware/$name/TheFirmware.h" ] || { echo "which one? $(ls firmware | tr '\n' ' ')" >&2; exit 1; }
for tool in git make curl tar c++; do
  command -v "$tool" >/dev/null || { echo "error: this needs $tool. On a Mac: xcode-select --install" >&2; exit 1; }
done
downloads=${OUT:-$HOME/Downloads}
file=$downloads/$name-gloop.bin report=$downloads/$name-gloop.txt
mkdir -p build "$downloads"
rm -f "$file" "$report" # so an old one is never taken for this one
stop() { echo "NOT READY: $1. There is no file to flash." | tee -a "$report"; exit 1; }
{ echo "$name, $(git rev-parse --short=7 HEAD 2>/dev/null || echo unknown)$([ -z "$(git status --porcelain 2>/dev/null)" ] || echo ", with changes"), $(date '+%Y-%m-%d %H:%M')"; echo; } | tee "$report"
echo "1 of 4: does it do what BEHAVIOUR.md says?"
how=0
scripts/check-behaviour.sh "$name" 2>&1 | tee -a "$report" || how=${PIPESTATUS[0]}
case $how in
  0) ;;
  1) stop "it doesn't do what its BEHAVIOUR.md says" ;;
  *) stop "its behaviour couldn't be checked" ;;
esac
echo
echo "2 of 4: does it do what the sketch does?"
how=0
scripts/check-sketch.sh "$name" 2>&1 | tee -a "$report" || how=${PIPESTATUS[0]}
case $how in
  0) ;;
  1) stop "the firmware and its sketch don't do the same thing" ;;
  *) stop "the check against the sketch couldn't do its job, so nothing is known about the firmware" ;;
esac
echo
echo "3 of 4: making it"
scripts/make-bin.sh "$name" 2>&1 | tee -a "$report" || stop "it couldn't be made"
echo
echo "4 of 4: playing it. A few minutes"
how=0
scripts/check-load.sh "$name" 2>&1 | tee -a "$report" || how=${PIPESTATUS[0]}
case $how in
  0) ;;
  1) stop "something above is too heavy, silent or broken" ;;
  *) stop "the check itself couldn't do its job, so nothing is known about the firmware" ;;
esac
cp "build/firmware/$name.bin" "$file.part"
mv "$file.part" "$file"
{ shasum -a 256 "$file" 2>/dev/null || sha256sum "$file"; } | cut -c1-16 | sed 's/^/Its fingerprint: /' | tee -a "$report"
echo "READY TO FLASH: $file" | tee -a "$report"
