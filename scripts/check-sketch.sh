#!/usr/bin/env bash
# Does a firmware do what its sketch does? Made-up performers play both the same way, and every sample and every dot is compared.
# It also catches a sketch with old effects in it. gloop.sh runs this for every build.
#   scripts/check-sketch.sh forehead
# Exit 1: they don't match. 3: it couldn't be checked. A firmware with no match folder has no sketch to compare with, and passes.
set -euo pipefail
cd "$(dirname "$0")/.."
name=${1:-}
[ -n "$name" ] && [ -f "firmware/$name/TheFirmware.h" ] || { echo "which one? $(ls firmware | tr '\n' ' ')" >&2; exit 3; }
[ -f "firmware/$name/match/run.sh" ] || { echo "$name has no sketch to compare with"; exit 0; }
source scripts/node.sh
SEEDS=${SEEDS:-1 2 3 4} "firmware/$name/match/run.sh"
