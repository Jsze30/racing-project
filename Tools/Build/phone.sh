#!/bin/bash
# Build the local controller into the app. No companion server to install or run.
set -euo pipefail
cd "$(dirname "$0")/../.."
export PATH="$HOME/.cargo/bin:/opt/homebrew/bin:$PATH"
export MACOSX_DEPLOYMENT_TARGET=14.0
# Keep this Mac's user name out of the panic messages inside the app.
export RUSTFLAGS="--remap-path-prefix=$HOME=~"
if ! command -v cargo >/dev/null; then
    echo "Building Nightspan requires the stable Rust toolchain on this Mac." >&2
    exit 1
fi
cargo build --manifest-path Source/Phone/Cargo.toml --release --locked --jobs 2 \
    --target-dir "$PWD/Intermediate/Phone"
