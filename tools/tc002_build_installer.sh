#!/bin/sh
# Builds the TC002 installer for macOS, Windows and Linux with bcpd, the bootstrap library and the AWTRIX NG app inside
# (c) 2025 Honza Skýpala
# WTFPL license applies
#
# Usage: tools/tc002_build_installer.sh <version> [output dir]
# Needs cmake, ninja, zig, python3, go and zip. Output: .pio/tc002/installer by default.

set -eu

[ $# -ge 1 ] || { sed -n '5,6p' "$0" | sed 's/^# //'; exit 2; }
VERSION=$1
REPO=$(cd "$(dirname "$0")/.." && pwd)
OUT=${2:-$REPO/.pio/tc002/installer}
case $OUT in
    /*) ;;
    *) OUT=$PWD/$OUT ;; # the build and archive steps below change the directory
esac
BUILD=$REPO/.pio/tc002/release
PAYLOAD=$REPO/tools/tc002-installer/payload
NAME=bcp-clock-tc002-installer

for tool in cmake ninja zig python3 go zip; do
    command -v $tool >/dev/null || { echo "missing tool: $tool" >&2; exit 1; }
done
cleanup() { rm -f "$PAYLOAD/bcpd" "$PAYLOAD/libbcpboot.so" "$PAYLOAD/bcp.ax" "$PAYLOAD/bcp-config.ax"; }
trap cleanup EXIT

echo "== bcpd $VERSION"
cmake -S "$REPO/devices/tc002" -B "$BUILD" -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/zig-armv7.cmake \
    -DBCP_VERSION="$VERSION" >/dev/null
cmake --build "$BUILD" --target bcpd
cp "$BUILD/bcpd" "$PAYLOAD/bcpd"
sh "$REPO/tools/tc002_build_boot.sh" "$PAYLOAD/libbcpboot.so" "$BUILD/boot"
cp "$REPO/devices/tc002/awtrix/bcp.ax" "$REPO/devices/tc002/awtrix/bcp-config.ax" "$PAYLOAD/"

echo "== installer tests"
(cd "$REPO/tools/tc002-installer" && go test ./...)

rm -rf "$OUT"
mkdir -p "$OUT/work"
build() { # <GOOS> <GOARCH> <file>
    echo "== $1/$2"
    (cd "$REPO/tools/tc002-installer" &&
        CGO_ENABLED=0 GOOS=$1 GOARCH=$2 go build -trimpath -ldflags "-s -w -X main.version=$VERSION" -o "$3" .)
}
for arch in arm64:arm64 amd64:x64; do
    goarch=${arch%%:*}
    label=${arch##*:}
    mkdir -p "$OUT/work/macos-$label"
    build darwin "$goarch" "$OUT/work/macos-$label/$NAME"
    (cd "$OUT/work/macos-$label" && zip -q -X "$OUT/$NAME-$VERSION-macos-$label.zip" "$NAME")
    mkdir -p "$OUT/work/linux-$label"
    build linux "$goarch" "$OUT/work/linux-$label/$NAME"
    # no macOS metadata (xattrs, AppleDouble ._ files) in the archive: GNU tar warns about it on Linux
    COPYFILE_DISABLE=1 tar --no-xattrs -C "$OUT/work/linux-$label" -czf "$OUT/$NAME-$VERSION-linux-$label.tar.gz" "$NAME"
done
build windows amd64 "$OUT/$NAME-$VERSION-windows-x64.exe"
rm -rf "$OUT/work"
ls -l "$OUT"
