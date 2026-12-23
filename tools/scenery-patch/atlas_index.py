#!/usr/bin/env python3
"""Pin the multi-tree atlas cards (hashes, sizes, reviewed split cells; no artwork).

Each card below holds two to four trees or bushes, and the stages show one of
them per billboard through a sub-rectangle of UVs (temp.obj stage objects).
convert.py --all-trees splits each card into its trees (split_atlas) and
converts every tree on its own canvas. From an owned install this tool writes
tools/scenery-patch/atlas-index.json: per hit/lot card its DDS SHA-256, size,
category and, where the trees overlap so no empty gap separates them, the
reviewed split cells (normalized u0,v0,u1,v1, taken from the stage billboard
rectangles). Originals are read-only. --check-only compares instead of writing.
"""
import argparse, hashlib, importlib.util, io, json
from pathlib import Path

HERE = Path(__file__).resolve().parent
_spec = importlib.util.spec_from_file_location('export_evidence', HERE / 'export-evidence.py')
_export = importlib.util.module_from_spec(_spec); _spec.loader.exec_module(_export)

TREES, BUSHES, TRUNKS = 'multi-tree-atlas', 'multi-bush-atlas', 'multi-trunk-atlas'
# Reviewed on a private contact sheet with the stage billboard rectangles drawn on (2026-12-23).
# Sweden tre_sd2a/tre_sd2c: every billboard is one mesh with a crown quad (one of the two pines on tre_sd2a)
# standing on a trunk quad (one of the two trunks on tre_sd2c); the runtime draws the pair as one tree.
REVIEWED = {
    'swe': {'tre_sd1a': TREES, 'tre_sd2a': TREES, 'tre_sd2c': TRUNKS, 'tre_sd4a': TREES, 'tre_sd7a': TREES,
            'tre_sd10a': TREES, 'tre_sd12a': TREES, 'tre_sd16a': BUSHES, 'tre_sd18a': TREES},
    'ita': {'tre_3ab': TREES, 'tre_3cd': TREES, 'tre_06cd': TREES},
    # tre_bs1/tre_gr2 were pinned as single trees, but every Greece billboard shows one half of them.
    'gre': {'bsh_02': BUSHES, 'bsh_gr2': BUSHES, 'tre_40': TREES, 'tre_sp2': TREES, 'tre_bs1': TREES, 'tre_gr2': TREES},
    'ken': {'bsh_405': BUSHES, 'bsh_406': BUSHES},
    'aus': {'shr_lf4a': BUSHES},
    'uk': {'tre_bt1': TREES, 'tre_fr9a': TREES},
}
# Cards that are an atlas in one detail level only. Greece shr_fr1: the hi card is one tree, the lo card holds it
# and a second tree side by side, and the lo stages show its left half.
LOT_ONLY = {'gre': {'shr_fr1': TREES}}
# Trees that overlap in both directions: split along the lines the stage billboards use.
CELLS = {
    'bsh_02': [[0, 0, 1, .5], [0, .5, 1, 1]],
    'bsh_405': [[0, 0, .527, .5], [.527, 0, 1, .5], [0, .5, .5, 1], [.5, .5, 1, 1]],
    'tre_sd7a': [[0, 0, .7, 1], [.7, 0, 1, 1]],
    'tre_sd18a': [[0, 0, .387, 1], [.387, 0, .707, 1], [.707, 0, 1, 1]],
    'tre_bs1': [[0, 0, .5, 1], [.5, 0, 1, 1]],
    'tre_gr2': [[0, 0, .5, 1], [.5, 0, 1, 1]],
    'shr_fr1': [[0, 0, .5, 1], [.5, 0, 1, 1]],
}


def build(data):
    found = {}
    for p in sorted(data.rglob('*')):
        n = p.name.lower()
        if p.is_file() and not p.is_symlink() and (n.endswith('hit.bfl') or n.endswith('lot.bfl')):
            if n in found: raise ValueError('Need exactly one ' + n)
            found[n] = p
    from PIL import Image
    atlases = {}
    plan = [(country, archive, cards) for country, cards in REVIEWED.items() for archive in (country + 'hit.bfl', country + 'lot.bfl')]
    plan += [(country, country + 'lot.bfl', cards) for country, cards in LOT_ONLY.items()]
    for country, archive, cards in plan:
        if archive not in found: raise ValueError('Missing ' + archive)
        members = {n.lower(): raw for n, raw in _export.members(found[archive].read_bytes())}
        for stem, category in sorted(cards.items()):
            raw = members.get(stem + '.dds')
            if raw is None: raise ValueError('Missing ' + archive + '/' + stem + '.dds')
            image = Image.open(io.BytesIO(raw))
            rec = {'sha256': hashlib.sha256(raw).hexdigest(), 'width': image.size[0], 'height': image.size[1], 'category': category}
            if stem in CELLS: rec['cells'] = CELLS[stem]
            atlases[archive + '/' + stem + '.dds'] = rec
    return {'schema': 'opencmr2-atlas-index-1', 'atlases': atlases}


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--input-dir', type=Path, required=True)
    ap.add_argument('--check-only', action='store_true')
    a = ap.parse_args()
    doc = build(a.input_dir.resolve(strict=True))
    path = HERE / 'atlas-index.json'
    text = json.dumps(doc, indent=2) + '\n'
    if a.check_only:
        if not path.exists() or path.read_text() != text: raise SystemExit('atlas-index.json differs from this install')
        print('atlas index: %d cards match' % len(doc['atlases']))
        return
    path.write_text(text)
    print('atlas index: %d cards written' % len(doc['atlases']))


if __name__ == '__main__':
    main()
