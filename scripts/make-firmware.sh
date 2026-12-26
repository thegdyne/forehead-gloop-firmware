#!/usr/bin/env bash
# Makes a firmware into one file to drop onto Runr. Takes seconds, and needs only a C++ compiler.
#   scripts/make-firmware.sh forehead     makes build/firmware/forehead.runr
set -euo pipefail
cd "$(dirname "$0")/.."
name=${1:-}
[ -n "$name" ] && [ -f "firmware/$name/TheFirmware.h" ] || { echo "which one? $(ls firmware | tr '\n' ' ')" >&2; exit 1; }
out="build/firmware/$name.runr"
mkdir -p build/firmware
# hidden: two firmwares open at once, or the one inside Runr, mustn't borrow each other's code
flags=(-std=c++20 -O3 -DNDEBUG -Wall -Wextra -fPIC -fvisibility=hidden -fvisibility-inlines-hidden -Irunr "-Ifirmware/$name")
if [ "$(uname -s)" = Darwin ]; then flags+=(-dynamiclib -arch arm64 -arch x86_64 -mmacosx-version-min=11.0 "-Wl,-install_name,$name.runr")
else flags+=(-shared -static-libstdc++ -static-libgcc -Wl,-Bsymbolic -Wl,--exclude-libs,ALL); fi
"${CXX:-c++}" "${flags[@]}" runr/File.cpp -o "$out.new"
mv -f "$out.new" "$out"
echo "READY: $out"
