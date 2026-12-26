# Arm's compiler, always the same version. For make-bin.sh. The same computer makes the same file every time. A Mac's came out 8 bytes
# different from Linux's, so the file to give people is the one that was tried on a real Gloop.
# It is fetched once, into build, and checked. Nothing is installed. ARM_GCC=<folder> uses one you have, at your own risk.
gcc_version=15.2.1-1.1
if [ -n "${ARM_GCC:-}" ]; then
  gcc_home=$ARM_GCC
else
  case "$(uname -s)-$(uname -m)" in
    Darwin-arm64) gcc_for=darwin-arm64 gcc_sum=574082d35e49a2bcbdc355836b2a3ae5e5bb3b9456c9f5e37177db2ab4aad870 ;;
    Darwin-x86_64) gcc_for=darwin-x64 gcc_sum=5be906a5194c3173e145a58048e5607ffff947773237802b93e55e23c415f1b6 ;;
    Linux-x86_64) gcc_for=linux-x64 gcc_sum=da6a49ad4003944b823c6c93702a8787c922ab34bd7e918ec0eaf6933a9b1ff6 ;;
    Linux-aarch64) gcc_for=linux-arm64 gcc_sum=67980c7990eba7bb7ffdf39699102effd70889f5ac427be19a8c8a6c5fab2972 ;;
    *) echo "error: there is no compiler to fetch for $(uname -s) $(uname -m)" >&2; exit 1 ;;
  esac
  gcc_home=$PWD/build/arm-gcc-$gcc_version
  if [ ! -x "$gcc_home/bin/arm-none-eabi-g++" ]; then
    echo "Fetching Arm's compiler, once: 300 MB, a minute or so"
    rm -rf build/arm-gcc-new
    mkdir -p build/arm-gcc-new
    curl -fsSL --retry 3 -o build/arm-gcc-new/it.tar.gz \
      "https://github.com/xpack-dev-tools/arm-none-eabi-gcc-xpack/releases/download/v$gcc_version/xpack-arm-none-eabi-gcc-$gcc_version-$gcc_for.tar.gz"
    gcc_got=$( { shasum -a 256 build/arm-gcc-new/it.tar.gz 2>/dev/null || sha256sum build/arm-gcc-new/it.tar.gz; } | cut -d' ' -f1)
    [ "$gcc_got" = "$gcc_sum" ] || { rm -rf build/arm-gcc-new; echo "error: what came isn't the compiler that was expected. Nothing was used" >&2; exit 1; }
    tar -xzf build/arm-gcc-new/it.tar.gz -C build/arm-gcc-new
    rm -rf "$gcc_home"
    mv "build/arm-gcc-new/xpack-arm-none-eabi-gcc-$gcc_version" "$gcc_home" # only ever there whole
    rm -rf build/arm-gcc-new
  fi
fi
PATH=$gcc_home/bin:$PATH
