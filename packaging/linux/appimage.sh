#!/bin/sh
# Builds the game on Linux and packs it as one file.
# Run it on the oldest system the game should work on; so far that is Ubuntu 22.04.
#
# usage: packaging/linux/appimage.sh [build folder]
#
# RUNTIME can name a copy of the AppImage project's starter program; else it is downloaded.
set -eu

SOURCE=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${1:-build-linux}
URL=https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-x86_64
# The address always has the newest one. If that is another by now, try it, then change this.
SHA256=617aa77314d57c8b8e4fae9c3f0b35af7b30d5529cb69e98f64f92510ed98a46

[ "$(uname -m)" = x86_64 ] || { echo "This packs for x86_64 only." >&2; exit 1; }

# SDL3 from source, so that it is the same everywhere. It opens the system's own libraries
# for picture and sound while running, and does without those that are not there.
cmake -S "$SOURCE" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_DISABLE_FIND_PACKAGE_SDL3=ON -DSDL_X11_XTEST=OFF -DREFERENCE=OFF \
    -DCMAKE_C_FLAGS="-ffile-prefix-map=$(pwd)=." # keeps your folders' names out of it
cmake --build "$BUILD" --target VampireHuntersSojourn
BUILD=$(cd "$BUILD" && pwd)
APPDIR=$BUILD/AppDir
rm -rf "$APPDIR"
DESTDIR=$APPDIR cmake --install "$BUILD" --prefix /usr --component game --strip
ln -s usr/bin/VampireHuntersSojourn "$APPDIR/AppRun"
ln -s usr/share/applications/VampireHuntersSojourn.desktop "$APPDIR/"
ln -s usr/share/icons/hicolor/256x256/apps/VampireHuntersSojourn.png "$APPDIR/"
ln -s VampireHuntersSojourn.png "$APPDIR/.DirIcon"

if find "$APPDIR" \( -iname '*.nes' -o -iname '*.zip' \) | grep -q .; then
    echo "A ROM got into the package." >&2
    exit 1
fi

if [ -z "${RUNTIME:-}" ]; then
    RUNTIME=$BUILD/runtime-x86_64
    [ -f "$RUNTIME" ] || curl -fL -o "$RUNTIME" "$URL"
fi
echo "$SHA256  $RUNTIME" | sha256sum -c - || { echo "See SHA256 in $0." >&2; exit 1; }

# No version in the name, so that the file can keep it when a newer one takes its place.
OUT=$BUILD/VampireHuntersSojourn-Linux-x64.AppImage
rm -f "$BUILD/files.squashfs"
mksquashfs "$APPDIR" "$BUILD/files.squashfs" -root-owned -noappend -comp zstd -quiet -no-progress
cat "$RUNTIME" "$BUILD/files.squashfs" > "$OUT"
rm "$BUILD/files.squashfs"
chmod +x "$OUT"
echo "$OUT"
