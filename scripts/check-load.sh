#!/usr/bin/env bash
# How hard would the real Gloop have to work? Plays a .bin on an imitation of the board, and says what share of the chip's time each
# sound takes. Over 100% crackles. It fails if anything is over 85%, because it is an estimate and usually reads low. gloop.sh runs this for every build.
#   scripts/check-load.sh forehead some/file.bin
# LIMIT=70 for another limit. ONLY="DEEP SPACE" for only the ones with that in their name.
# A firmware says what to try in its own Load.h. Without one it is switched on, records and loops.
set -euo pipefail
cd "$(dirname "$0")/.."
name=${1:-} file=${2:-build/firmware/${1:-}.bin}
[ -n "$name" ] && [ -f "firmware/$name/TheFirmware.h" ] || { echo "which one? $(ls firmware | tr '\n' ' ')" >&2; exit 1; }
[ -f "$file" ] || { echo "error: no such file: $file" >&2; exit 1; }
mkdir -p build/load
"${CXX:-c++}" -std=c++20 -O2 "-Ifirmware/$name" -Igloop/load/any -Irunr gloop/load/load.cpp -o "build/load/$name" -pthread
"build/load/$name" "$file"
