#!/usr/bin/env bash
# Build xFile cho Ubuntu.
# Cần: sudo apt install build-essential cmake libgtk-3-dev
set -euo pipefail
cd "$(dirname "$0")"

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel

echo
echo "Đã build: $(pwd)/build/xFile"
