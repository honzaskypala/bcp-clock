#!/bin/sh
# Builds the TC002 bootstrap library libbcpboot.so and checks that the stock UI can load it
# (c) 2025 Honza Skýpala
# WTFPL license applies
#
# Usage: tools/tc002_build_boot.sh <output library> [work dir]
# Needs zig and python3. See docs/tc002.md ("Autostart").

set -eu

[ $# -ge 1 ] || { sed -n '5,6p' "$0" | sed 's/^# //'; exit 2; }
OUT=$1
WORK=${2:-${TMPDIR:-/tmp}/tc002-boot}
REPO=$(cd "$(dirname "$0")/.." && pwd)
SRC=$REPO/devices/tc002/bootstrap
TARGET="-target arm-linux-gnueabihf.2.30 -mcpu=cortex_a7"

for tool in zig python3; do
    command -v $tool >/dev/null || { echo "missing tool: $tool" >&2; exit 1; }
done
mkdir -p "$WORK"

echo "== build libbcpboot.so"
zig cc $TARGET -shared -O2 -Wl,-soname,/res/lib/libzkgui.so -o "$WORK/libzkgui.so" "$SRC/zkgui_stub.c"
zig cc $TARGET -shared -O2 -s -Wl,--no-as-needed -o "$OUT" "$SRC/bcpboot.c" "$WORK/libzkgui.so" -lpthread -ldl

# The dynamic section must name the stock UI by its absolute path, and glibc symbols must exist in 2.30.
python3 - "$OUT" <<'EOF'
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
