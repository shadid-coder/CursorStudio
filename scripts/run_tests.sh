#!/bin/sh
# Builds and runs the portable-core unit tests with g++ or clang++ (Linux/macOS/MSYS2).
# Uses sanitizers when available. Exit code != 0 on any failure.
set -e
cd "$(dirname "$0")/.."
CXX="${CXX:-g++}"
OUT="${OUT:-/tmp/pcs_tests}"
FLAGS="-std=c++17 -O1 -g -Wall -Wextra -Wpedantic -Wshadow -Werror"
SAN="-fsanitize=address,undefined -fno-sanitize-recover=undefined"
$CXX $FLAGS $SAN tests/*.cpp src/core/*.cpp -o "$OUT"
"$OUT"
