#!/bin/sh
# Builds a TC002 res image (mtd3) from a stock res dump with the BCP bootstrap library added (nothing is flashed)
# (c) 2025 Honza Skýpala
# WTFPL license applies
#
# Usage: tools/tc002_build_res.sh <stock mtd3 dump> <output image> [work dir]
# Needs zig, squashfs (mksquashfs, unsquashfs) and python3 (tools/tc002_build_boot.sh). See docs/tc002.md.

set -eu

[ $# -ge 2 ] || { sed -n '5,6p' "$0" | sed 's/^# //'; exit 2; }
STOCK=$1
OUT=$2
WORK=${3:-${TMPDIR:-/tmp}/tc002-res}
REPO=$(cd "$(dirname "$0")/.." && pwd)
LIMIT=$((8 * 1024 * 1024))

for tool in zig mksquashfs unsquashfs python3; do
    command -v $tool >/dev/null || { echo "missing tool: $tool" >&2; exit 1; }
done
umask 0
rm -rf "$WORK"
mkdir -p "$WORK"

# ---- Bootstrap library ----

sh "$REPO/tools/tc002_build_boot.sh" "$WORK/libbcpboot.so" "$WORK/boot"

# ---- res image ----

echo "== unpack $STOCK"
unsquashfs -no-xattrs -d "$WORK/root" "$STOCK" >/dev/null
CFG=$WORK/root/etc/EasyUI.cfg
grep -q '"startupLibPath":"/res/lib/libzkgui.so"' "$CFG" ||
    { echo "EasyUI.cfg does not start /res/lib/libzkgui.so; refusing to guess" >&2; exit 1; }

echo "== add the bootstrap, point EasyUI.cfg at it"
cp "$WORK/libbcpboot.so" "$WORK/root/lib/"
chmod 0770 "$WORK/root/lib/libbcpboot.so"   # same mode as the stock files
sed 's|"startupLibPath":"/res/lib/libzkgui.so"|"startupLibPath":"/res/lib/libbcpboot.so"|' "$CFG" > "$WORK/EasyUI.cfg"
cat "$WORK/EasyUI.cfg" > "$CFG"   # keeps the file mode

echo "== repack"
mksquashfs "$WORK/root" "$OUT" -comp xz -b 131072 -no-xattrs -force-uid 1000 -force-gid 1000 -noappend -quiet >/dev/null
SIZE=$(wc -c < "$OUT" | tr -d ' ')
[ "$SIZE" -le "$LIMIT" ] || { echo "image is $SIZE bytes, the res partition has $LIMIT" >&2; exit 1; }

# ---- Verification ----

echo "== compare with the stock image (only EasyUI.cfg, libbcpboot.so and the lib directory may differ)"
unsquashfs -lln "$STOCK" | awk '{print $1, $2, $3, $6}' | sort -k4 > "$WORK/stock.lst"
unsquashfs -lln "$OUT" | awk '{print $1, $2, $3, $6}' | sort -k4 > "$WORK/new.lst"
diff "$WORK/stock.lst" "$WORK/new.lst" | grep '^[<>]' > "$WORK/list.diff" || true
cat "$WORK/list.diff"
if grep -v -E 'squashfs-root/(etc/EasyUI\.cfg|lib|lib/libbcpboot\.so)$' "$WORK/list.diff" | grep -q .; then
    echo "unexpected difference in the file list" >&2
    exit 1
fi
unsquashfs -no-xattrs -d "$WORK/check" "$OUT" >/dev/null
unsquashfs -no-xattrs -d "$WORK/stock" "$STOCK" >/dev/null
diff "$WORK/stock/etc/EasyUI.cfg" "$WORK/check/etc/EasyUI.cfg" || true
diff -r -x EasyUI.cfg -x libbcpboot.so "$WORK/stock" "$WORK/check" ||
    { echo "file contents differ from the stock image" >&2; exit 1; }
cmp "$WORK/libbcpboot.so" "$WORK/check/lib/libbcpboot.so"

echo "== $OUT: $SIZE bytes of $LIMIT, md5 $(md5 -q "$OUT" 2>/dev/null || md5sum "$OUT" | cut -d' ' -f1)"
