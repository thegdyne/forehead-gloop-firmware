#!/usr/bin/env bash
# A fingerprint of the effects' code. build-effects.sh leaves it in index.html, and match/run.sh looks if it is still the same.
set -euo pipefail
cd "$(dirname "$0")/.."
cat Effects.h Heat.h Crush.h Filter.h TapeEcho.h sketch/effects.cc $(find library -name '*.h' | LC_ALL=C sort) | tr -d '\r' | { shasum -a 256 2>/dev/null || sha256sum; } | cut -c1-16
