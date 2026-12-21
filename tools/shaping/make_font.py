# Makes the font tests/data/shaping.ttf: a box for each character of the scripts that are shaped
# by syllables or joined, most of which no installed font has, and for joined letters a box for
# each of their four forms. What is tested with it is how the text engine orders, composes and
# places what it is given, not how anything looks.
#
#   python make_font.py ucd-folder out.ttf            every character
#   python make_font.py ucd-folder out.ttf cases.txt  only those the cases name (shaping.txt)
import os, re, struct, sys

ucd, target = sys.argv[1], sys.argv[2]


def ranges(name):
    for line in open(os.path.join(ucd, name), encoding='utf-8'):
        m = re.match(r'([0-9A-F]+)(?:\.\.([0-9A-F]+))?\s*;\s*(\w+)', line)
        if m:
            yield m[3], range(int(m[1], 16), int(m[2] or m[1], 16) + 1)


skipped = {'Common', 'Inherited', 'Han', 'Hangul', 'Katakana', 'Hiragana', 'Yi', 'Tangut', 'Nushu', 'Khitan_Small_Script', 'Cuneiform',
           'Anatolian_Hieroglyphs', 'Bamum', 'Latin', 'Vai', 'SignWriting', 'Linear_A', 'Linear_B', 'Egyptian_Hieroglyphs', 'Canadian_Aboriginal',
           'Ethiopic', 'Cypro_Minoan', 'Cypriot'}
characters = set(range(0x20, 0x7F)) | {0xA0, 0x25CC, 0x200C, 0x200D, 0x34F, 0x301, 0x308, 0x323, 0x640, 0x2044, 0x2011, 0x2010, 0x2009, 0x2015, 0x2022, 0x25FB}
characters |= set(range(0x13000, 0x13040)) | set(range(0x13430, 0x13456)) | set(range(0x180B, 0x1810)) | set(range(0xFE00, 0xFE10))
characters |= set(range(0x1CD0, 0x1CFB)) | set(range(0xA8E0, 0xA900)) | {0x951, 0x952, 0x964, 0x965}
for script, r in ranges('Scripts.txt'):
    if script not in skipped: characters |= set(r)
if len(sys.argv) > 3:
    named = set()
    for line in open(sys.argv[3], encoding='utf-8'):
        if ';' in line and not line.startswith('#'): named |= {int(h, 16) for h in line.split(';')[0].split()}
    # ASCII, Hebrew and Thai whole, which tests of other things write in.
    named |= set(range(0x20, 0x7F)) | set(range(0x5D0, 0x5EB)) | set(range(0xE01, 0xE3B))
    characters &= named | {0x25CC, 0x2015, 0x2022, 0x25FB, 0x2010, 0x301, 0x323}
characters = sorted(characters)
joined = set()
for line in open(os.path.join(ucd, 'ArabicShaping.txt'), encoding='utf-8'):
    m = re.match(r'([0-9A-F]+);[^;]*; *(\w)', line)
    if m and m[2] in 'DRL': joined.add(int(m[1], 16))
joined = [c for c in characters if c in joined]
forms = ['fina', 'init', 'isol', 'medi']
glyph = {c: i + 1 for i, c in enumerate(characters)}
count = 1 + len(characters) + len(forms) * len(joined)
assert count < 65536

u16 = lambda *v: struct.pack('>%dH' % len(v), *(x & 0xFFFF for x in v))
u32 = lambda *v: struct.pack('>%dI' % len(v), *v)

groups = []
for c in characters:
    if groups and groups[-1][1] == c - 1: groups[-1][1] = c
    else: groups.append([c, c, glyph[c]])
cmap = u16(0, 1, 3, 10) + u32(12) + u16(12, 0) + u32(16 + 12 * len(groups), 0, len(groups)) + b''.join(u32(*g) for g in groups)

# GSUB: the four forms, for every script that joins.
names = 'DFLT adlm arab chrs khar mand mani mong nko ougr phag phlp rohg sogd sogo syrc yezi'
tags = sorted(t.ljust(4).encode() for t in names.split())
scripts, body = u16(len(tags)), u16(4, 0) + u16(0, 0xFFFF, 4, 0, 1, 2, 3)
for t in tags: scripts += t + u16(2 + 6 * len(tags))
scripts += body
features = u16(4) + b''.join(f.encode() + u16(2 + 24 + 6 * i) for i, f in enumerate(forms)) + b''.join(u16(0, 1, i) for i in range(4))
size = 6 + 2 * len(joined)
coverage = u16(1, len(joined), *(glyph[c] for c in joined))
lookups, at = b'', 2 + 2 * 4
head = u16(4)
for i in range(4):
    first = 1 + len(characters) + i * len(joined)
    one = u16(1, 0, 1, 8) + u16(2, size, len(joined), *(first + k for k in range(len(joined)))) + coverage
    head += u16(at)
    at += len(one)
    lookups += one
gsub = u16(1, 0, 10, 10 + len(scripts), 10 + len(scripts) + len(features)) + scripts + features + head + lookups

# A box for each glyph, no two alike.
glyf, loca = b'', [0]
for g in range(count):
    left, low = g * 13 % 100, g * 11 % 300 - 150
    right, high = left + 200 + g * 7 % 200, low + 100 + g * 17 % 500
    box = u16(1, left, low, right, high, 3, 0) + bytes([1, 1, 1, 1]) + u16(left, 0, right - left, 0) + u16(low, high - low, 0, low - high)
    glyf += box
    loca.append(len(glyf))
advances = b''.join(u16(400 + g * 19 % 300, g * 13 % 100) for g in range(count))
name = u16(0, 2, 30, 3, 1, 0x409, 1, 14, 0, 3, 1, 0x409, 2, 14, 14) + 'Shaping'.encode('utf-16-be') + 'Regular'.encode('utf-16-be')
tables = {
    b'cmap': cmap, b'GSUB': gsub, b'glyf': glyf, b'loca': u32(*loca), b'hmtx': advances, b'name': name,
    b'head': u16(1, 0, 0, 0) + u32(0, 0x5F0F3CF5) + u16(0, 1000) + b'\0' * 16 + u16(0, -150, 1000, 1000, 0, 8, 2, 1, 0),
    b'hhea': u16(1, 0, 800, -200, 0, 1000, 0, 0, 1000, 1, 0, 0, 0, 0, 0, 0, 0, count),
    b'maxp': u32(0x10000) + u16(count, 4, 1) + b'\0' * 22,
    b'OS/2': u16(4, 500, 400, 5, 0) + b'\0' * 86,
    b'post': u32(0x30000, 0, 0, 0, 0, 0, 0, 0),
}
out, data = u32(0x10000) + u16(len(tables), 0, 0, 0), b''
for t in sorted(tables):
    d = tables[t]
    out += t + u32(0, 12 + 16 * len(tables) + len(data), len(d))
    data += d + b'\0' * (-len(d) % 4)
open(target, 'wb').write(out + data)
print(len(characters), 'characters,', count, 'glyphs,', len(out + data), 'bytes')
