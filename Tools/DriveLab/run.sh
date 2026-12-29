#!/bin/bash
set -euo pipefail

cd "$(dirname "$0")/../.."
drive=Source/Nightspan/Drive
out=Saved/DriveLab
mkdir -p "$out"

# The same objects drive the scenario suite and both full city tours.
compile() {
    "${CXX:-clang++}" -std=c++20 -O2 -Wall -Wextra -Wpedantic -Wshadow -Werror -I"$drive" "$@"
}

objects=()
for source in "$drive"/*.cpp; do
    object="$out/$(basename "$source" .cpp).o"
    compile -c "$source" -o "$object"
    objects+=("$object")
done
compile Tools/DriveLab/main.cpp "${objects[@]}" -o "$out/DriveLab"
# With --ramps, run only the park checks.
if (( $# )); then
    exec "$out/DriveLab" "$@"
fi
compile Tools/DriveLab/tour.cpp "${objects[@]}" -o "$out/tour"

"$out/DriveLab"
"$out/tour"
"$out/tour" --kite
