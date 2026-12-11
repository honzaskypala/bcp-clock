#!/bin/sh
# Builds a TC002 res image (mtd3) from a stock res dump with the BCP bootstrap library added (nothing is flashed)
# (c) 2025 Honza Skýpala
# WTFPL license applies
#
# Usage: tools/tc002_build_res.sh <stock mtd3 dump> <output image> [work dir]
# Needs zig, squashfs (mksquashfs, unsquashfs) and python3. See docs/tc002.md.

set -eu

[ $# -ge 2 ] || { sed -n '5,6p' "$0" | sed 's/^# //'; exit 2; }
STOCK=$1
OUT=$2
WORK=${3:-${TMPDIR:-/tmp}/tc002-res}
REPO=$(cd "$(dirname "$0")/.." && pwd)
SRC=$REPO/devices/tc002/bootstrap
LIMIT=$((8 * 1024 * 1024))
TARGET="-target arm-linux-gnueabihf.2.30 -mcpu=cortex_a7"

for tool in zig mksquashfs unsquashfs python3; do
    command -v $tool >/dev/null || { echo "missing tool: $tool" >&2; exit 1; }
done
umask 0
rm -rf "$WORK"
mkdir -p "$WORK"

# ---- Bootstrap library ----

echo "== build libbcpboot.so"
zig cc $TARGET -shared -O2 -Wl,-soname,/res/lib/libzkgui.so -o "$WORK/libzkgui.so" "$SRC/zkgui_stub.c"
zig cc $TARGET -shared -O2 -s -Wl,--no-as-needed -o "$WORK/libbcpboot.so" "$SRC/bcpboot.c" "$WORK/libzkgui.so" -lpthread -ldl

# The dynamic section must name the stock UI by its absolute path, and glibc symbols must exist in 2.30.
python3 - "$WORK/libbcpboot.so" <<'EOF'
import struct, sys
d = open(sys.argv[1], 'rb').read()
phoff, = struct.unpack_from('<I', d, 0x1c)
phnum, = struct.unpack_from('<H', d, 0x2c)
segs = [struct.unpack_from('<8I', d, phoff + i * 32) for i in range(phnum)]
loads = [p for p in segs if p[0] == 1]
dyn = [p for p in segs if p[0] == 2][0]
def offset(vaddr):
    return next(vaddr - p[2] + p[1] for p in loads if p[2] <= vaddr < p[2] + p[4])
entries, o = [], dyn[1]
while True:
    tag, val = struct.unpack_from('<iI', d, o)
    o += 8
    if tag == 0:
        break
    entries.append((tag, val))
strtab = offset(next(v for t, v in entries if t == 5))
name = lambda x: d[strtab + x:d.index(b'\0', strtab + x)].decode()
needed = [name(v) for t, v in entries if t == 1]
print('   DT_NEEDED', needed)
if needed[0] != '/res/lib/libzkgui.so':
    sys.exit('libbcpboot.so does not depend on /res/lib/libzkgui.so first')
versions = sorted({s.decode() for s in __import__('re').findall(rb'GLIBC_[0-9.]+', d)})
print('   glibc versions', versions)
if any(tuple(map(int, v[6:].split('.'))) > (2, 30) for v in versions):
    sys.exit('needs a glibc newer than 2.30')
EOF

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
