#!/usr/bin/env python3
"""No loop bound may form a member of a one-past-the-end array element.

`&arr[N].member` with `arr` declared `[N]` is undefined behaviour: the
pointer to the element past the end may be formed, a member of it may not.
UBSan's array-bounds check traps on it, and zig cc enables that check by
default in debug builds - FrontendScroller_RecomputeAllAttached did exactly
this and aborted the service_park_weather and frontend_language tests under
the Zig toolchain. Compare element pointers instead (`p < arr + N`).
"""
import pathlib
import re
import sys

root = pathlib.Path(__file__).resolve().parents[1]
files = [f for d in ('game', 'src') for ext in ('*.cpp', '*.h') for f in (root / d).rglob(ext)]
texts = {f: f.read_text(errors='ignore') for f in files}

declared = {}
decl = re.compile(r'^\s*(?:extern\s+|static\s+)?[\w:<>]+\s+\*?(\w+)\[(\d+)\]\s*[;=]', re.M)
for text in texts.values():
    for m in decl.finditer(text):
        declared.setdefault(m.group(1), set()).add(int(m.group(2)))

bad = []
use = re.compile(r'&\s*(\w+)\[(\d+)\]\s*(?:\.|->)')
for f, text in texts.items():
    for line_no, line in enumerate(text.splitlines(), 1):
        for m in use.finditer(line):
            if int(m.group(2)) in declared.get(m.group(1), ()):
                bad.append(f'{f.relative_to(root)}:{line_no}: {line.strip()}')

if bad:
    print('FAIL: member of a one-past-the-end element (UB, traps under UBSan/zig cc):')
    print('\n'.join(bad))
    sys.exit(1)
print(f'PASS: no past-the-end member access in {len(files)} files')
