#!/bin/sh
# Builds bcpd for the TC002, installs it to /data/bcp over adb and restarts it (settings are kept)
# (c) 2025 Honza Skýpala
# WTFPL license applies
#
# Usage: tools/tc002_deploy.sh <clock IP address>
# Needs cmake, ninja, zig and adb; the clock needs the res image with the bootstrap. See docs/tc002.md.

set -eu

[ $# -eq 1 ] || { sed -n '5,6p' "$0" | sed 's/^# //'; exit 2; }
DEVICE=$1:5555
cd "$(dirname "$0")/.."

cmake -S devices/tc002 -B .pio/tc002/arm -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/zig-armv7.cmake >/dev/null
cmake --build .pio/tc002/arm --target bcpd

adb connect "$DEVICE" >/dev/null
adb -s "$DEVICE" shell mkdir -p /data/bcp
adb -s "$DEVICE" push .pio/tc002/arm/bcpd /data/bcp/bcpd.new
# the running daemon keeps its old file; the new one waits until the old one has stopped
adb -s "$DEVICE" shell 'chmod 755 /data/bcp/bcpd.new && mv /data/bcp/bcpd.new /data/bcp/bcpd &&
    if [ -s /tmp/bcpd.pid ]; then
        p=$(cat /tmp/bcpd.pid)
        case $(ls -l /proc/$p/exe 2>/dev/null) in *bcpd*) kill $p ;; esac
    fi &&
    /data/bcp/bcpd --from-bootstrap'
echo "Installed; log: adb -s $DEVICE shell cat /tmp/bcpd.log"
