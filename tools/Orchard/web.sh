#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
cmake --preset mac
cmake --build --preset mac --target AssetsBuilder -j 8
Bin/Mac/AssetsBuilder -platform WebAssembly -source "$PWD/Assets/" \
  -target "$PWD/BuiltAssets/WebAssembly/Data/" -target-tree "$PWD/BuiltAssets/WebAssembly/Data.json" \
  -compressor-config "$PWD/o2/CompressToolsConfig.json"
cmake --preset wasm
cmake --build --preset wasm --target Game -j 8
node tools/Orchard/offline.cjs
cd Bin/WebAssembly
zip -9 -q BrainOrchard.zip Game.html Game.js Game.wasm Game.data
ls -lh Game.* BrainOrchard.zip
