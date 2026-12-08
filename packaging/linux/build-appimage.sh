#!/usr/bin/env bash
# Builds a portable Inkling-x86_64.AppImage that runs on practically any
# distribution from the last years (build it on the oldest one you target,
# e.g. Ubuntu 22.04, so the glibc requirement stays low).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${WORK:-$ROOT/build-appimage}"
mkdir -p "$WORK" && cd "$WORK"
rm -rf AppDir   # never mix in files from an earlier build

cmake -S "$ROOT" -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
DESTDIR="$WORK/AppDir" cmake --install build
# Spell checking dictionaries, found by the app in usr/share/inkling/dictionaries.
"$ROOT/packaging/fetch-dictionaries.sh" "$WORK/AppDir/usr/share/inkling/dictionaries"

fetch() { [ -f "$1" ] || { curl -fL -o "$1" "$2"; chmod +x "$1"; }; }
fetch linuxdeploy-x86_64.AppImage https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage
fetch linuxdeploy-plugin-qt-x86_64.AppImage https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage

# Wayland and X11 platform plugins are both bundled. The Wayland one is
# libqwayland.so in recent Qt and libqwayland-{generic,egl}.so before that.
QT_PLUGINS="$(qmake6 -query QT_INSTALL_PLUGINS 2>/dev/null || qmake -query QT_INSTALL_PLUGINS)"
PLATFORMS="libqxcb.so"
for p in libqwayland.so libqwayland-generic.so libqwayland-egl.so; do
    if [ -f "$QT_PLUGINS/platforms/$p" ]; then PLATFORMS="$PLATFORMS;$p"; fi
done
export EXTRA_PLATFORM_PLUGINS="$PLATFORMS"
export EXTRA_QT_MODULES="waylandcompositor"
if [ -n "${VERSION:-}" ]; then
    # Release builds: a fixed name, and where to look for newer versions
    # (AppImageUpdate, AppImageLauncher), matched by the .zsync next to it.
    export LDAI_OUTPUT="Inkling-$VERSION-Linux-x86_64.AppImage"
    export LDAI_UPDATE_INFORMATION="gh-releases-zsync|Amariless|Inkling-releases|latest|Inkling-*-Linux-x86_64.AppImage.zsync"
fi
# Qt opens OpenSSL at run time, so it is not found as a dependency, and not
# every system has the version Qt was built for: without it there are no updates.
mkdir -p AppDir/usr/plugins/tls
cp "$QT_PLUGINS/tls/libqopensslbackend.so" AppDir/usr/plugins/tls/
SSL=()
for lib in libssl.so.3 libcrypto.so.3; do
    path="$(ldconfig -p | awk -v l="$lib" '$1 == l && /x86-64/ {print $NF; exit}')"
    [ -n "$path" ] || { echo "$lib not found (install OpenSSL 3)" >&2; exit 1; }
    SSL+=(--library "$path")
done
./linuxdeploy-x86_64.AppImage --appdir AppDir \
    --desktop-file "$ROOT/packaging/linux/inkling.desktop" \
    --icon-file "$ROOT/resources/icons/inkling-256.png" --icon-filename inkling \
    "${SSL[@]}" \
    --plugin qt --output appimage
echo "AppImage ready in $WORK"
