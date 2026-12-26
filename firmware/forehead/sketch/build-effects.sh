#!/usr/bin/env bash
# Compiles Effects.h for the browser and puts it in index.html. Run it after changing the effects.
# Needs Zig, for its C++ compiler: brew install zig, or pip install ziglang.
set -euo pipefail
cd "$(dirname "$0")"
zig="${ZIG:-$(command -v zig || echo "python3 -m ziglang")}"
$zig c++ -target wasm32-wasi -mexec-model=reactor -std=c++20 -O3 -ffast-math -fno-exceptions -fno-rtti -s effects.cc -o effects.wasm
stamp=$(./effects-stamp.sh)
python3 - "$stamp" <<'P'
import base64, re, sys
page, code = open("index.html").read(), base64.b64encode(open("effects.wasm", "rb").read()).decode()
page, n = re.subn(r'(<script id="effects" type="text/plain">)[^<]*(</script>)', lambda m: m[1] + code + m[2], page)
assert n == 1, "no place for the effects in index.html"
page, n = re.subn(r"<!-- effects from [0-9a-f]* -->", "<!-- effects from " + sys.argv[1] + " -->", page)
assert n == 1, "no place for the stamp in index.html"
open("index.html", "w").write(page)
print(len(code) // 1024, "KB of effects in index.html")
P
rm effects.wasm
