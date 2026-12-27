#!/usr/bin/env bash
# Does a firmware do what its BEHAVIOUR.md says? It is played as a hand plays the module, and measured. gloop.sh and the plugin builds run this.
#   scripts/check-behaviour.sh forehead
# Exit 1: they don't agree. 3: it couldn't be checked. A firmware with no BEHAVIOUR.md passes, and it says so.
set -euo pipefail
cd "$(dirname "$0")/.."
name=${1:-}
[ -n "$name" ] && [ -f "firmware/$name/TheFirmware.h" ] || { echo "which one? $(ls firmware | tr '\n' ' ')" >&2; exit 3; }
page=firmware/$name/BEHAVIOUR.md check=firmware/$name/behaviour/check.cpp
if [ ! -f "$page" ] && [ ! -f "$check" ]; then
  echo "$name has no BEHAVIOUR.md, so nobody has checked what its knobs do. firmware/example has one to copy"
  exit 0
fi
[ -f "$page" ] || { echo "FAIL  $page is missing"; exit 1; }
[ -f "$check" ] || { echo "FAIL  $check is missing, so nothing checks $page"; exit 1; }
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CXX:-c++}" -std=c++20 -O2 -Wall -Wextra -DRUNR_MODULE "$check" -o "$tmp/check" || { echo "It doesn't build. If something new was added, it has to be in $check and $page too"; exit 3; }
how=0
"$tmp/check" "$page" || how=$?
[ "$how" -le 1 ] || exit 3 # it fell over
# What changed on the page last, so that it can't be changed without being seen
if git rev-parse --verify -q HEAD >/dev/null 2>&1; then
  if ! git ls-files --error-unmatch "$page" >/dev/null 2>&1; then echo "BEHAVIOUR.md is new"
  elif [ -n "$(git status --porcelain -- "$page")" ]; then
    echo "BEHAVIOUR.md has been changed, and not committed:"
    git diff -U0 HEAD -- "$page" | grep -E '^[-+][-|]' | sed 's/^/  /' || true
  elif when=$(git log -1 --format='%ad, %h, %s' --date=format:'%d %b %H:%M' -- "$page") && [ -n "$when" ]; then
    echo "BEHAVIOUR.md last changed $when"
    [ "$(git log --format=%h -- "$page" | wc -l)" -lt 2 ] || git show --format= -U0 "$(git log -1 --format=%h -- "$page")" -- "$page" | grep -E '^[-+][-|]' | sed 's/^/  /' || true
  fi
fi
exit "$how"
