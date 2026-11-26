#!/bin/sh
# Type-checks src/win against tools/winstub (declarations-only Windows/GDI+ subset). Works on any OS with g++.
# Catches errors in the app's own code (undeclared names, wrong signatures, bad overloads, const-correctness).
# It does NOT prove the real Windows SDK accepts every call - build on Windows (or CI) for that.
cd "$(dirname "$0")/.."
CXX="${CXX:-g++}"
rc=0
for f in src/win/*.cpp; do
  $CXX -std=c++17 -fsyntax-only -Wall -Wextra -Wshadow -Werror -DPCS_WINSTUB -Itools/winstub -Isrc "$f" 2>&1 || rc=1
done
[ $rc -eq 0 ] && echo "typecheck_win: all Windows-layer files type-check against the stub headers"
exit $rc
