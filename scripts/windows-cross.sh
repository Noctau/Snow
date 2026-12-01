#!/bin/bash
# Cross-build on macOS/Linux with llvm-mingw and NSIS 3 on PATH.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build dist
target=x86_64-w64-mingw32
"$target-windres" -I . src/windows/Snow.rc -O coff -o build/Snow.res.o
"$target-clang++" -std=c++17 -O2 -Wall -static -municode -mwindows -D_WIN32_WINNT=0x0A00 \
    src/world.cpp src/snowballs.cpp src/paint.cpp src/windows/main.cpp build/Snow.res.o \
    -lgdiplus -ldwmapi -lshcore -lwtsapi32 -lcomdlg32 -lgdi32 -lshlwapi -lshell32 -ladvapi32 -lole32 -luuid \
    -Wl,--no-insert-timestamp -s -o build/Snow.exe
makensis -V2 "-DROOT=$PWD" scripts/windows.nsi
