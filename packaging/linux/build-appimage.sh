#!/usr/bin/env bash
# Builds a portable Inkling-x86_64.AppImage that runs on practically any
# distribution from the last years (build it on the oldest one you target,
# e.g. Ubuntu 22.04, so the glibc requirement stays low).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${WORK:-$ROOT/build-appimage}"
mkdir -p "$WORK" && cd "$WORK"

cmake -S "$ROOT" -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
DESTDIR="$WORK/AppDir" cmake --install build

fetch() { [ -f "$1" ] || { curl -fL -o "$1" "$2"; chmod +x "$1"; }; }
fetch linuxdeploy-x86_64.AppImage https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage
fetch linuxdeploy-plugin-qt-x86_64.AppImage https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage

# Wayland and X11 platform plugins are both bundled.
export EXTRA_PLATFORM_PLUGINS="libqwayland.so;libqxcb.so"
export EXTRA_QT_MODULES="waylandcompositor"
./linuxdeploy-x86_64.AppImage --appdir AppDir \
    --desktop-file "$ROOT/packaging/linux/inkling.desktop" \
    --icon-file "$ROOT/resources/icons/inkling-256.png" --icon-filename inkling \
    --plugin qt --output appimage
echo "AppImage ready in $WORK"
