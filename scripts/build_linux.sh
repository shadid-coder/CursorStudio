#!/bin/sh
# Builds the Linux app and packages it:
#   dist/private-cursor-studio-<ver>-linux-x86_64.tar.gz   (portable: extract anywhere, run ./private-cursor-studio)
#   dist/private-cursor-studio_<ver>_<arch>.deb            (Debian/Ubuntu/Mint: sudo apt install ./file.deb)
# Needs: g++, pkg-config, libx11-dev libxext-dev libcairo2-dev, dpkg-deb (for the .deb).  CMake is optional.
set -e
cd "$(dirname "$0")/.."
VER=1.2.0
ARCH=$(dpkg --print-architecture 2>/dev/null || uname -m)
if command -v cmake >/dev/null 2>&1; then
  cmake -S . -B build-lx -DCMAKE_BUILD_TYPE=Release >/dev/null
  cmake --build build-lx -j"$(nproc)"
else
  sh scripts/build_linux_nocmake.sh
fi
BIN=build-lx/private-cursor-studio
strip "$BIN" 2>/dev/null || true
"$BIN" --selftest || { echo "selftest failed"; exit 1; }
mkdir -p dist
# ---- portable tar.gz
P=private-cursor-studio-$VER-linux-$(uname -m)
rm -rf "dist/$P" && mkdir -p "dist/$P"
cp "$BIN" "dist/$P/"
touch "dist/$P/portable.flag"
cp README.md LICENSE* "dist/$P/" 2>/dev/null || true
cp docs/PRIVACY_SUMMARY.txt "dist/$P/" 2>/dev/null || true
cp packaging/linux/private-cursor-studio.desktop packaging/linux/private-cursor-studio.png "dist/$P/"
tar -C dist -czf "dist/$P.tar.gz" "$P"
# ---- .deb
D=dist/deb-root
rm -rf "$D" && mkdir -p "$D/DEBIAN" "$D/usr/bin" "$D/usr/share/applications" "$D/usr/share/icons/hicolor/256x256/apps" "$D/usr/share/doc/private-cursor-studio"
cp "$BIN" "$D/usr/bin/"
chmod 755 "$D/usr/bin/private-cursor-studio"
cp packaging/linux/private-cursor-studio.desktop "$D/usr/share/applications/"
cp packaging/linux/private-cursor-studio.png "$D/usr/share/icons/hicolor/256x256/apps/"
cp README.md docs/PRIVACY_SUMMARY.txt "$D/usr/share/doc/private-cursor-studio/" 2>/dev/null || true
SIZE=$(du -sk "$D/usr" | cut -f1)
cat > "$D/DEBIAN/control" <<CTL
Package: private-cursor-studio
Version: $VER
Section: utils
Priority: optional
Architecture: $ARCH
Depends: libc6, libstdc++6, libx11-6, libxext6, libcairo2
Recommends: x11-utils
Installed-Size: $SIZE
Maintainer: Private Cursor Studio <noreply@localhost>
Description: Offline cursor highlighter for presentations and screen recording (X11)
 Cursor highlight, click ripples, spotlight, trail, click counter, drawing and an
 optional keystroke display. Fully offline: no network code, no telemetry, no root.
 Needs an X11 session with a compositing window manager.
CTL
if command -v dpkg-deb >/dev/null 2>&1; then
  dpkg-deb --build --root-owner-group "$D" "dist/private-cursor-studio_${VER}_${ARCH}.deb" >/dev/null
  echo "built dist/private-cursor-studio_${VER}_${ARCH}.deb"
fi
rm -rf "$D" "dist/$P"
( cd dist && sha256sum private-cursor-studio* > SHA256SUMS-linux.txt )
echo "built dist/$P.tar.gz"
