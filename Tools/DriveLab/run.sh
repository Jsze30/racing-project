#!/bin/bash
set -euo pipefail

cd "$(dirname "$0")/../.."
drive=Source/Nightspan/Drive
out=Saved/DriveLab
mkdir -p "$out"

objects=()
for source in "$drive"/*.cpp Tools/DriveLab/main.cpp; do
    object="$out/$(basename "$source" .cpp).o"
    clang++ -std=c++20 -O2 -I"$drive" -c "$source" -o "$object"
    objects+=("$object")
done
clang++ "${objects[@]}" -o "$out/DriveLab"
exec "$out/DriveLab"
