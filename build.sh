#!/bin/sh
# Builds the effect from source (needs the KWin 6 development headers).
set -e

cmake -B build -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build -j"$(nproc)"

echo
echo "Built: build/bin/kwin/effects/plugins/mercury.so"
echo "Install with: sudo cmake --install build"
