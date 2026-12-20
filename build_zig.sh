#!/bin/sh
# Cross-builds CutsceneFGAutoToggle.asi from Linux or macOS with Zig (https://ziglang.org), or: pip install ziglang
set -e
mkdir -p build
ZIG="${ZIG:-zig}"
$ZIG cc -target x86_64-windows-gnu -O2 -shared -Wall -Wextra \
    -o build/CutsceneFGAutoToggle.asi src/CutsceneFGAutoToggle.c -luser32 -lkernel32
