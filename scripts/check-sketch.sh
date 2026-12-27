#!/usr/bin/env bash
# Does a firmware do what its sketch does, and do its knobs behave in a hand? Made-up performers play both the same way, and every sample and
# every dot is compared. Then hands.cpp turns every knob on every page, as a hand would.
# It also catches a sketch with old effects in it. gloop.sh runs this for every build.
#   scripts/check-sketch.sh forehead
# Exit 1: they don't match, or a knob misbehaves. 3: it couldn't be checked. A firmware with no match folder has no sketch to compare with, and passes.
set -euo pipefail
cd "$(dirname "$0")/.."
name=${1:-}
[ -n "$name" ] && [ -f "firmware/$name/TheFirmware.h" ] || { echo "which one? $(ls firmware | tr '\n' ' ')" >&2; exit 3; }
[ -f "firmware/$name/match/run.sh" ] || { echo "$name has no sketch to compare with"; exit 0; }
source scripts/node.sh
SEEDS=${SEEDS:-1 2 3 4} "firmware/$name/match/run.sh"
if [ -f "firmware/$name/match/hands.cpp" ]; then
  tmp=$(mktemp -d)
  trap 'rm -rf "$tmp"' EXIT
  "${CXX:-c++}" -std=c++20 -O2 -Wall -Wextra "firmware/$name/match/hands.cpp" -o "$tmp/hands" || exit 3
  how=0
  "$tmp/hands" || how=$?
  [ "$how" -le 1 ] || exit 3 # it fell over
  exit "$how"
fi
