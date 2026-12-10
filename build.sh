#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
: "${CXX:=x86_64-w64-mingw32-clang++}"
: "${WINDRES:=x86_64-w64-mingw32-windres}"
mkdir -p build package
flags=(-std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00)
for unit in app displays driver probe projector; do
    "$CXX" "${flags[@]}" -c "src/$unit.cpp" -o "build/$unit.o"
done
(cd src && "$WINDRES" app.rc ../build/resources.o)
"$CXX" -static -s -Wl,--no-insert-timestamp -municode -mwindows build/{app,displays,driver,probe,projector,resources}.o -o package/EdgeMonitor.exe \
    -ld3d11 -ldxgi -luuid -lruntimeobject -lole32 -lsetupapi -lnewdev -lshell32 -lwtsapi32 -ladvapi32 -luser32 -lgdi32 -lkernel32
