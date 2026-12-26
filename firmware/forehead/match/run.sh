#!/usr/bin/env bash
# Does the C++ do what the sketch does? Plays both the same way and compares them. Needs node and a C++ compiler: scripts/check-sketch.sh fetches
# a node. Exit 1: they don't match. 3: it couldn't be checked.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
stamp=$("$here/../sketch/effects-stamp.sh")
if ! grep -q "<!-- effects from $stamp -->" "$here/../sketch/index.html"; then
  echo "NO MATCH: the effects have changed since they were put in the sketch. Run firmware/forehead/sketch/build-effects.sh"
  exit 1
fi
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# contract=off: a Mac otherwise rounds some sums once where the browser rounds twice, and an edge can land a dot along
"${CXX:-c++}" -std=c++20 -O2 -ffp-contract=off -Wall -Wextra "$here/match.cpp" -o "$tmp/match" || exit 3
bad=0
for seed in ${SEEDS:-1 2 3 4 5 6}; do
  node "$here/play.mjs" "$here/../sketch/index.html" "$tmp/play" "$seed" "${SECONDS_EACH:-60}" || exit 3
  printf 'Performer %s: ' "$seed"
  how=0
  "$tmp/match" "$tmp/play" || how=$?
  [ "$how" -le 1 ] || exit 3 # it fell over
  [ "$how" = 0 ] || bad=1
done
exit $bad
