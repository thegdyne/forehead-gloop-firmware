# Node, always the same one, to play a sketch without a browser. For the match check. Fetched once, into build, and checked. Nothing is installed.
node_version=22.12.0
case "$(uname -s)-$(uname -m)" in
  Darwin-arm64) node_for=node-bin-darwin-arm64 node_sum=506f4f3045698d54387de2c99913dc0ad4b4ca525d46c219b11934c65570813f76755014187f7e81040860b9a85983b1bdc9b353648e4804c8cbcc2b8e947c0c ;;
  Darwin-x86_64) node_for=node-darwin-x64 node_sum=4bfe1e4439d2e5a605558e68c8e0e09c15207b3c66e9dfef3a99ca5a42d2af08f825d6068e21cbe5f76c1bc58303cbab758835fde62d18ae07f8c6ecb5a637a7 ;;
  Linux-x86_64) node_for=node-linux-x64 node_sum=e2486b173c8953f21d785a379b9bc1cae6c5f5392e3c727325b2b2396b49a7ab57a1fb8d115fadf9de30ebe8bdb5260922395a648bfc5db9bc8652f951720169 ;;
  Linux-aarch64) node_for=node-linux-arm64 node_sum=0efa0c04aff514c31b7fbe59210a9d75c9b95f3e8ef118d2d4fafe20af714374ca361a8b14abfe9ff5a0d60b1ddd606d1ca7f04e8f9557b58823bbafcb900e2b ;;
  *) echo "error: there is no Node to fetch for $(uname -s) $(uname -m)" >&2; exit 3 ;;
esac
node_home=$PWD/build/node-$node_version
if [ ! -x "$node_home/bin/node" ]; then
  echo "Fetching Node, once"
  rm -rf build/node-new
  mkdir -p build/node-new
  curl -fsSL --retry 3 -o build/node-new/it.tgz "https://registry.npmjs.org/$node_for/-/$node_for-$node_version.tgz" || { echo "error: Node couldn't be fetched" >&2; exit 3; }
  node_got=$( { shasum -a 512 build/node-new/it.tgz 2>/dev/null || sha512sum build/node-new/it.tgz; } | cut -d' ' -f1)
  [ "$node_got" = "$node_sum" ] || { rm -rf build/node-new; echo "error: what came isn't the Node that was expected. Nothing was used" >&2; exit 3; }
  tar -xzf build/node-new/it.tgz -C build/node-new
  chmod +x build/node-new/package/bin/node
  rm -rf "$node_home"
  mv build/node-new/package "$node_home" # only ever there whole
  rm -rf build/node-new
fi
PATH=$node_home/bin:$PATH
