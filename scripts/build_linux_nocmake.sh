#!/bin/sh
# Builds the Linux app without CMake (g++ + pkg-config only). Output: build-lx/private-cursor-studio
set -e
cd "$(dirname "$0")/.."
mkdir -p build-lx
CXX=${CXX:-g++}
$CXX -std=c++17 -O2 -Wall -Wextra -Wshadow -Isrc/core $(pkg-config --cflags x11 xext cairo) \
  src/core/json.cpp src/core/settings.cpp src/core/store.cpp src/core/hotkey.cpp src/core/privacy.cpp \
  src/linux/main.cpp src/linux/lxapp.cpp src/linux/panel.cpp src/linux/draw.cpp src/linux/xsprite.cpp src/linux/keymap.cpp src/linux/selftest.cpp \
  $(pkg-config --libs x11 xext cairo) -o build-lx/private-cursor-studio
echo "built build-lx/private-cursor-studio"
