#!/bin/sh
# Build on Linux/WSL with mingw-w64 (apt install g++-mingw-w64-i686). Game is 32-bit, so build i686.
set -e
cd "$(dirname "$0")"
mkdir -p dist
i686-w64-mingw32-g++ -std=c++17 -O2 -s -shared -static -static-libgcc -static-libstdc++ \
  -o dist/dinput8.dll src/padonly.cpp src/dinput8.def -ldxguid -luser32 \
  -Wl,--enable-stdcall-fixup -Wl,--kill-at
cp src/BinaryDomainPadOnly.ini dist/
echo "Built dist/dinput8.dll"
