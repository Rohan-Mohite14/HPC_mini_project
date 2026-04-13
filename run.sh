#!/bin/bash
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$SCRIPT_DIR/cpp/build"

echo "=== Building C++ maze solver ==="
mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"
cmake .. -DCMAKE_BUILD_TYPE=Release -Wno-dev > /dev/null
make -j"$(sysctl -n hw.logicalcpu)"

echo "=== Launching visualizer ==="
cd "$SCRIPT_DIR"
python3 python/visualizer.py
