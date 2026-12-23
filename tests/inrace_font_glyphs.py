#!/usr/bin/env python3
"""In-race menu labels must only use characters the in-race font maps.

The in-race menus draw with font slot 1 (Font_DrawText(1, ...)), which the
stage loader fills with general\\hel_20pt from Game/Bigfiles/com*.bfl
(SurfaceTypes.cpp). Font_DrawText skips characters whose char-map entry is
-1. The original hel_20pt maps no uppercase letter in any of the four
archives, only lowercase, digits and punctuation, which is why the original
in-race strings are lowercase. That is what removed the H and O from the
port's old "Human operator: On" label. The font loader, the glyph table and
the distance-field path were not at fault.

The labels are always checked against DRAWABLE, the ASCII characters all four
original archives map. With an owned install in OPENCMR2_DATA or CMR2_DATA the
archives' own presence tables are read too, which also proves DRAWABLE. No game
data is stored in the repository.
"""
import gzip
import os
import pathlib
import re
import struct
import sys

# Checked against com640, com640C, com1024 and com1024C (24 December 2026).
DRAWABLE = set("'+-./0123456789:=abcdefghijklmnopqrstuvwxyz")
root = pathlib.Path(__file__).resolve().parents[1]
data = os.environ.get('OPENCMR2_DATA') or os.environ.get('CMR2_DATA')
archives = sorted(p for p in pathlib.Path(data).glob('Game/Bigfiles/com*.bfl') if p.name != 'common.bfl') if data else []
if data and not archives:
    raise SystemExit(f'FAIL: no Game/Bigfiles/com640/com1024 archives under {data}')


def char_map(path, font):
    """Char codes the named .pcf maps to a glyph, read from a gzip .bfl."""
    raw = gzip.decompress(path.read_bytes())
    body = raw[8:]   # 8-byte archive header; directory offsets are relative to the rest
    directory = struct.unpack_from('<i', body, len(body) - 4)[0]
    p = directory
    while p < len(body) - 4:
        _, offset, length = struct.unpack_from('<IiI', body, p)
        name = body[p + 12:p + 12 + length].decode('latin1')
        p += 12 + (length + 3) // 4 * 4
        if name == font:
            glyphs = struct.unpack_from('<I', body, offset + 4)[0]   # FontHeader.glyphCount
            table = struct.unpack_from('<256h', body, offset + 24)   # after the 0x18-byte header
            return {c for c in range(256) if 0 <= table[c] < glyphs}
    raise SystemExit(f'FAIL: {font} not in {path.name}')


# Every literal label the port draws on in-race font slot 1.
header = (root / 'game/CameraOperator.h').read_text()
label = re.search(r'Label\(bool enabled\)\{return enabled\?"([^"]*)":"([^"]*)";\}', header)
if not label:
    raise SystemExit('FAIL: CameraOperator::Label not found')
labels = list(label.groups())
gameinfo = (root / 'game/GameInfo.cpp').read_text()
labels += re.findall(r'Menu_AddItemType\d\(&g_menu0x0052a870,\s*\(char \*\)"([^"]*)"', gameinfo)

failures = 0
if len(labels) < 3:   # the two operator labels and at least one menu row
    raise SystemExit(f'FAIL: only {len(labels)} in-race labels found; the source moved')
for text in labels:
    missing = sorted(set(text) - DRAWABLE - {' '})
    if missing:
        print(f'FAIL: "{text}" loses {missing}')
        failures += 1
for archive in archives:
    mapped = char_map(archive, 'hel_20pt.pcf')
    upper = [chr(c) for c in range(ord('A'), ord('Z') + 1) if c in mapped]
    print(f'{archive.name}: hel_20pt maps {len(mapped)} codes, uppercase: {"".join(upper) or "none"}')
    wrong = sorted(ch for ch in DRAWABLE if ord(ch) not in mapped)
    if wrong:
        print(f'FAIL: DRAWABLE lists {wrong}, which {archive.name} does not map')
        failures += 1
    for text in labels:
        missing = sorted({ch for ch in text if ch != ' ' and ord(ch) not in mapped})
        if missing:
            print(f'FAIL: "{text}" loses {missing} in {archive.name} hel_20pt')
            failures += 1
if failures:
    sys.exit(1)
print(f'PASS: {len(labels)} in-race labels drawable; {len(archives)} archives read')
