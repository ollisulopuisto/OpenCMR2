#!/usr/bin/env python3
"""No sprintf reads the buffer it writes: sprintf(b, "%s%s", b, x) is undefined.

A fortified glibc empties b first, so the car model name came out as ".c3d".
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
CALL = re.compile(r'\bv?sn?printf\s*\(')
TARGET = re.compile(r'\s*([A-Za-z_][\w:]*)\s*,')
SKIP = re.compile(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'|//[^\n]*|/\*.*?\*/', re.S)


def faults(text):
    # Blank strings and comments, so that parentheses balance; lines stay.
    text = SKIP.sub(lambda m: re.sub(r'[^\n]', ' ', m.group()), text)
    for m in CALL.finditer(text):
        end, depth = m.end(), 1
        while end < len(text) and depth:
            depth += {'(': 1, ')': -1}.get(text[end], 0)
            end += 1
        call = text[m.end():end - 1]
        target = TARGET.match(call)
        if not target:
            continue   # writes to an expression such as b + strlen(b)
        # These read b's size, or its length before the call, not its text.
        rest = re.sub(r'\bsizeof\s*(?:\([^()]*\)|[\w:]+)|\bstrlen\s*\([^()]*\)', '', call[target.end():])
        if re.search(r'(?<![\w:.>])' + re.escape(target.group(1)) + r'(?![\w:\[(])', rest):
            yield text.count('\n', 0, m.start()) + 1, target.group(1)


assert list(faults('sprintf(A::b, f,\n A::b, x);')) == [(1, 'A::b')]
assert not list(faults('sprintf(b, "b %s", c); snprintf(b, sizeof(b), "%d", n); sprintf(a, "%s", b);'))

bad = [f'{p.relative_to(ROOT)}:{line}: sprintf writes {name} from itself'
       for d in ('game', 'src') for p in sorted((ROOT / d).rglob('*'))
       if p.suffix in ('.cpp', '.h', '.mm', '.c')
       for line, name in faults(p.read_text(encoding='utf-8', errors='replace'))]
if bad:
    sys.exit('\n'.join(bad))
print('PASS no sprintf reads the buffer it writes')
