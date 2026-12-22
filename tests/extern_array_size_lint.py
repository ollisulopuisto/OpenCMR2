# Every file-scope `extern T name[N]` in game/ must give the size the array is
# defined with. FixedPoint.cpp declared g_chaseCameraOffsets[4] over the [6]
# definition in HudDash.cpp and indexed [2 + index] up to 5: out of bounds for
# the declared type (UBSan traps in fov_dolly_record_view_runtime), although
# the storage is there. `extern T name[]` (no size) is always fine.
import re
from collections import defaultdict
from pathlib import Path

root = Path(__file__).resolve().parents[1]
dim = r'\[\s*(?:0x[0-9a-fA-F]+|\d+|[A-Z_][A-Z0-9_]*)?\s*\]'
pat = re.compile(r'^(extern\s+(?:"C"\s+)?)?((?:const\s+|unsigned\s+|signed\s+|struct\s+)*'
                 r'[A-Za-z_][\w:]*[\s*]+)([A-Za-z_]\w*)\s*((?:' + dim + r')+)\s*[=;{]', re.M)
decls, defs = defaultdict(list), defaultdict(set)
for f in sorted((root / 'game').glob('*.cpp')) + sorted((root / 'game').glob('*.h')):
    text = f.read_text(errors='ignore')
    for m in pat.finditer(text):
        ext, ty, name, dims = m.groups()
        if ty.strip() in ('return', 'static', 'typedef', 'else', 'case', 'goto', 'delete'):
            continue
        dims = re.sub(r'\s', '', dims)
        if ext:
            decls[name].append((dims, f'{f.relative_to(root)}:{text.count(chr(10), 0, m.start()) + 1}'))
        else:
            defs[name].add(dims)
bad = [f'{where}: extern {name}{d}, defined {" / ".join(sorted(defs[name]))}'
       for name, ds in decls.items() if name in defs
       for d, where in ds if not d.startswith('[]') and d not in defs[name]]
assert defs.get('g_chaseCameraOffsets'), 'scanner no longer finds the HudDash.cpp definitions'
assert not bad, 'extern array sizes differ from their definitions:\n' + '\n'.join(bad)
print(f'extern array sizes: {sum(len(v) for v in decls.values())} declarations match their definitions')
