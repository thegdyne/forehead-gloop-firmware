#!/usr/bin/env bash
# Does the C++ do what the sketch does? Plays both the same way and compares them. Needs node and a C++ compiler.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CXX:-c++}" -std=c++20 -O2 -Wall -Wextra "$here/match.cpp" -o "$tmp/match"
bad=0
for seed in ${SEEDS:-1 2 3 4 5 6}; do
  node "$here/play.mjs" "$here/../../sketch/index.html" "$tmp/play" "$seed" "${SECONDS_EACH:-60}"
  printf 'Performer %s: ' "$seed"
  "$tmp/match" "$tmp/play" || bad=1
done
exit $bad
