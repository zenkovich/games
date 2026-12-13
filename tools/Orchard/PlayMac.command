#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
if [[ ! -x Bin/Mac/Game || ! -f BuiltAssets/Mac/Data/Orchard.scn ]]; then
    cmake --preset mac
    cmake --build --preset mac --target Game -j 8
fi
cd Bin/Mac
exec ./Game
