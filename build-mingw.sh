#!/bin/sh
# Cross-compile the Windows exe from Linux/macOS with MinGW-w64 (apt install mingw-w64 cmake zip).
set -e
cd "$(dirname "$0")"
cmake -S . -B build-win -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.cmake
cmake --build build-win --parallel
NAME=PrivateCursorStudio-1.2.0-portable
rm -rf dist/$NAME && mkdir -p dist/$NAME
cp build-win/PrivateCursorStudio.exe dist/$NAME/
echo "Presence of this file enables portable mode." > dist/$NAME/portable.flag
cp README.md LICENSE dist/$NAME/ && cp docs/SECURITY.md docs/PRIVACY_SUMMARY.txt dist/$NAME/
(cd dist && zip -r $NAME.zip $NAME && sha256sum $NAME.zip > SHA256SUMS.txt)
echo "Built dist/$NAME.zip"
