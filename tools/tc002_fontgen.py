# Generates a segmented UTF-8 Adafruit GFX font header from a text drawing of its glyphs; draws previews
# (c) 2025 Honza Skýpala
# WTFPL license applies
#
#   python3 tools/tc002_fontgen.py header devices/tc002/fonts/f4x6text.txt F4x6Text > devices/tc002/daemon/f4x6text.h
#   python3 tools/tc002_fontgen.py preview devices/tc002/fonts/f4x6text.txt out.png "Text" "Another line"
#
# Source format (one item per line, "//" starts a comment line):
#   <key> [@<top>] <row> <row> ...   a glyph: key = one character, U+XXXX or a name; rows from the row <top>
#                                    (default -6, the baseline is between rows -1 and 0); '#' = pixel, '.' = none;
#                                    the width is the row length, the advance one more
#   mark <name> [right] <variant> ...   an accent above (or "below") a base: variants rows split by '/';
#   below <name> [right] <variant> ...  the variant with the parity of the base width is centred (or right aligned)
#   compose <char> <base key> <mark>    a composed glyph that Unicode decomposes otherwise (or not at all)
#   alias <char> <key>                  the same glyph as another one
# Characters missing from the source but decomposing to a base and one mark (Unicode) are composed: the accent
# above with one empty row between, 'i' and 'j' replaced by their dotless forms.

import sys, struct, zlib, unicodedata

COMBINING = {
    0x300: 'grave', 0x301: 'acute', 0x302: 'circumflex', 0x303: 'tilde', 0x304: 'macron', 0x306: 'breve',
    0x307: 'dot', 0x308: 'diaeresis', 0x30A: 'ring', 0x30B: 'doubleacute', 0x30C: 'caron', 0x327: 'cedilla',
    0x328: 'ogonek',
}
DOTLESS = {'i': 'ı', 'j': 'dotlessj', 'і': 'ı', 'ј': 'dotlessj'}

# Code point ranges of the segments, as F3x5 (lib/gfx/f3x5.h)
SEGMENTS = [(32, 127), (160, 383), (1040, 1119), (8208, 8287), (8592, 8595), (127462, 127487)]


class Glyph:
    def __init__(self, rows, top):
        self.rows = rows      # strings of '#'/'.'
        self.top = top        # row of rows[0] relative to the baseline
        self.width = len(rows[0]) if rows else 0

    def pixels(self):
        return [(x, self.top + y) for y, r in enumerate(self.rows) for x, c in enumerate(r) if c == '#']


def parse_key(key):
    if key.startswith('U+'):
        return chr(int(key[2:], 16))
    return key


def load(path):
    glyphs, marks, compose, aliases = {}, {}, {}, {}
    for line in open(path, encoding='utf-8'):
        line = line.rstrip('\n')
        if not line.strip() or line.startswith('//'):
            continue
        parts = line.split()
        if parts[0] in ('mark', 'below') and len(parts) > 2:
            right = parts[2] == 'right'
            variants = [v.split('/') for v in parts[3 if right else 2:]]
            marks[parts[1]] = (parts[0] == 'below', right, variants)
        elif parts[0] == 'alias' and len(parts) == 3:
            aliases[parse_key(parts[1])] = parse_key(parts[2])
        elif parts[0] == 'compose' and len(parts) == 4:
            compose[parts[1]] = (parse_key(parts[2]), parts[3])
        else:
            key = parse_key(parts[0])
            top, rows = -6, parts[1:]
            if rows and rows[0].startswith('@'):
                top, rows = int(rows[0][1:]), rows[1:]
            widths = {len(r) for r in rows}
            if len(widths) != 1:
                raise SystemExit('glyph %r: rows of different widths' % key)
            glyphs[key] = Glyph(rows, top)
    for c, key in aliases.items():
        if key not in glyphs:
            raise SystemExit('alias %r: no glyph %r' % (c, key))
        glyphs[c] = glyphs[key]
    return glyphs, marks, compose


def compose_glyph(base, mark):
    below, right, variants = mark
    same = [v for v in variants if len(v[0]) % 2 == base.width % 2 and len(v[0]) <= max(base.width, 1)]
    v = same[0] if same else min(variants, key=lambda v: len(v[0]))
    width = max(base.width, len(v[0]))
    bx = (width - base.width) // 2
    mx = width - len(v[0]) if right else (width - len(v[0])) // 2
    pixels = [(x + bx, y) for x, y in base.pixels()]
    if below:
        my = 0
    else:
        btop = min(y for _, y in pixels)
        my = btop - 1 - len(v)
    pixels += [(mx + x, my + y) for y, r in enumerate(v) for x, c in enumerate(r) if c == '#']
    top = min(y for _, y in pixels)
    bottom = max(y for _, y in pixels)
    rows = [''.join('#' if (x, y) in pixels else '.' for x in range(width)) for y in range(top, bottom + 1)]
    return Glyph(rows, top)


def build(path):
    glyphs, marks, compose = load(path)
    result = {}
    for first, last in SEGMENTS:
        for cp in range(first, last + 1):
            c = chr(cp)
            if c in glyphs:
                result[c] = glyphs[c]
                continue
            if c in compose:
                base, mark = compose[c]
            else:
                d = unicodedata.decomposition(c).split()
                if len(d) != 2 or d[0].startswith('<') or int(d[1], 16) not in COMBINING:
                    continue
                base, mark = chr(int(d[0], 16)), COMBINING[int(d[1], 16)]
                if base in DOTLESS:
                    base = DOTLESS[base]
            b = glyphs.get(base) or result.get(base)
            if b is None or mark not in marks:
                continue
            result[c] = compose_glyph(b, marks[mark])
    return result


def trimmed(g):
    rows = g.rows
    top = g.top
    while rows and '#' not in rows[0]:
        rows, top = rows[1:], top + 1
    while rows and '#' not in rows[-1]:
        rows = rows[:-1]
    return rows, top


def header(path, name):
    glyphs = build(path)
    bitmaps, table = [], []
    for first, last in SEGMENTS:
        for cp in range(first, last + 1):
            c = chr(cp)
            g = glyphs.get(c)
            label = ("U+%04X" % cp) if cp < 33 or 0x2028 <= cp <= 0x202F or cp == 0x205F or cp >= 0x1F000 \
                or unicodedata.category(c) in ('Cc', 'Zl', 'Zp', 'Cf') else "'%s'" % (c if c != '\\' else '\\\\')
            if g is None:
                table.append((0, 0, 0, 0, 0, 0, label + ' missing'))
                continue
            rows, top = trimmed(g)
            if not rows:
                table.append((0, 0, 0, g.width + 1, 0, 0, label))
                continue
            bits = [1 if ch == '#' else 0 for r in rows for ch in r]
            bits += [0] * (-len(bits) % 8)
            offset = len(bitmaps)
            bitmaps += [int(''.join(map(str, bits[i:i + 8])), 2) for i in range(0, len(bits), 8)]
            table.append((offset, g.width, len(rows), g.width + 1, 0, top, label))
    out = ['// %s: bitmap font 4x6 pixels for texts on the TC002 display, generated by tools/tc002_fontgen.py' % name,
           '// from devices/tc002/fonts/%s; do not edit, edit the drawing' % path.split('/')[-1],
           '// (c) 2025 Honza Skýpala', '// WTFPL license applies', '', '#pragma once', '',
           '#include <Arduino.h>', '#include <utf832bitfont.h>', '',
           'const uint8_t %sBitmaps[] PROGMEM = {' % name]
    for i in range(0, len(bitmaps), 12):
        out.append('    ' + ', '.join('0x%02X' % b for b in bitmaps[i:i + 12]) + ',')
    out += ['};', '', 'const GFXglyph %sGlyphs[] PROGMEM = {' % name]
    for t in table:
        out.append('    { %5d, %d, %2d, %d, %d, %3d },   // %s' % t)
    out += ['};', '', 'const UTF8_32BitFont %s[] PROGMEM = {' % name]
    index = 0
    for first, last in SEGMENTS:
        if last < 0x10000:
            out.append('    {(uint8_t *) %sBitmaps, (GFXglyph *) &%sGlyphs[%d], %d, %d, 11, 0, 0},'
                       % (name, name, index, first, last))
        else:
            out.append('    {(uint8_t *) %sBitmaps, (GFXglyph *) &%sGlyphs[%d], 0, 0, 11, %d, %d},'
                       % (name, name, index, first, last))
        index += last - first + 1
    out += ['    {nullptr, nullptr, 0, 0, 0, 0, 0}', '};', '']
    missing = sum(1 for t in table if t[6].endswith('missing'))
    sys.stderr.write('%d glyphs, %d missing, %d bitmap bytes\n' % (len(table) - missing, missing, len(bitmaps)))
    return '\n'.join(out)


def render_line(glyphs, text, width, baseline, height):
    fb = [[0] * width for _ in range(height)]
    x = 0
    for c in text:
        g = glyphs.get(c)
        if g is None:
            x += 4
            continue
        for px, py in g.pixels():
            X, Y = x + px, baseline + py
            if 0 <= X < width and 0 <= Y < height:
                fb[Y][X] = 1
        x += g.width + 1
    return fb


def write_png(frames, path, scale=6):
    width = max(len(f[0]) for f in frames) * scale
    rows = []
    for f in frames:
        for y in range(len(f)):
            line = []
            for x in range(len(f[0])):
                for dx in range(scale):
                    edge = dx in (0, scale - 1)
                    line.append((255, 255, 255) if f[y][x] and not edge else (0, 0, 0) if edge else (28, 28, 28))
            line += [(0, 0, 0)] * (width - len(line))
            for dy in range(scale):
                rows.append([(0, 0, 0)] * width if dy in (0, scale - 1) else line)
        rows += [[(60, 0, 0)] * width] * scale
    raw = b''.join(b'\x00' + bytes(v for p in r for v in p) for r in rows)

    def chunk(t, d):
        return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, len(rows), 8, 2, 0, 0, 0))
                           + chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))


if __name__ == '__main__':
    if sys.argv[1] == 'header':
        sys.stdout.write(header(sys.argv[2], sys.argv[3]))
    elif sys.argv[1] == 'preview':
        glyphs = build(sys.argv[2])
        lines = sys.argv[4:]
        width = max(sum((glyphs[c].width + 1) if c in glyphs else 4 for c in t) for t in lines)
        write_png([render_line(glyphs, t, width, 11, 14) for t in lines], sys.argv[3])
