#!/usr/bin/env bash
# How hard would the real Gloop have to work? Plays a firmware's .bin on an imitation of the board, every effect and every pair of them,
# and says what share of the chip's time each takes. Over 100% crackles. It fails if anything is over 90%, because it can be 10 out.
#   scripts/check-load.sh forehead                  makes the .bin first (needs Arm's compiler, see make-bin.sh)
#   scripts/check-load.sh forehead some/file.bin    checks one you have already
# LIMIT=80 for another limit. ONLY="DEEP SPACE" for only the ones with that in their name.
# A firmware says what to try in its own Load.h. Without one, there is nothing to check.
set -euo pipefail
cd "$(dirname "$0")/.."
name=${1:-} file=${2:-}
[ -n "$name" ] && [ -f "firmware/$name/Load.h" ] || { echo "which one? $(for f in firmware/*/Load.h; do basename "$(dirname "$f")"; done | tr '\n' ' ')" >&2; exit 1; }
[ -n "$file" ] || { scripts/make-bin.sh "$name"; file=build/firmware/$name.bin; }
[ -f "$file" ] || { echo "error: no such file: $file" >&2; exit 1; }
mkdir -p build/load
"${CXX:-c++}" -std=c++20 -O2 "-Ifirmware/$name" -Irunr gloop/load/load.cpp -o "build/load/$name" -pthread
echo "Checking $file. A minute or two."
"build/load/$name" "$file"
