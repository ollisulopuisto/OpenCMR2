#!/usr/bin/env python3
"""Offline check: which stage billboards of multi-tree atlas cards resolve to a converted tree.

Reads every owned stage archive (XXXNNhi/lo.bfl, read-only) and a prepared
scenery pack's manifest.tsv. For each stage-object mesh in temp.obj whose
triangles all use one card that has placed rows in the pack (tree-atlas, or a
tree row with a placement), it takes the mesh's UV rectangle and applies the
runtime's matching rule (convert.atlas_select_all, mirrored by SceneryAtlas::SelectAll).
Stacked billboards (one mesh, a crown card quad on a trunk card quad: Sweden
tre_sd2a/tre_sd2c) count as resolved when both cards resolve and the quads
stand as one billboard (stacked, mirroring SceneryPack.cpp Stacked).
Prints per country: billboards seen, resolved, and why the rest keep their
original card. Counts only: no textures, vertices or matrices are written.
Stages route by card stem and hi/lo detail (hi stages load the XXXhit.bfl
cards, lo stages XXXlot.bfl); the Challenge stages borrow cards from other
countries and are routed by stem.
"""
import argparse, collections, importlib.util, json, re, struct, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
_spec = importlib.util.spec_from_file_location('export_evidence', HERE / 'export-evidence.py')
_export = importlib.util.module_from_spec(_spec); _spec.loader.exec_module(_export)
NODE, MESH, OBJECT, SECTOR, PORTAL, TRI = 0x18c, 0x120, 0xa0, 0x88, 0x1c, 76
STAGE = re.compile(r'^([a-z]+)(\d\d)(hi|lo)\.bfl$')
COUNTRY = {'fin': 'Finland', 'fra': 'France', 'gre': 'Greece', 'swe': 'Sweden', 'ita': 'Italy', 'aus': 'Australia',
           'ken': 'Kenya', 'uk': 'UK', 'jap': 'Japan', 'cha': 'Challenge'}


def billboards(raw):
    """Yield (texture stems, UV rectangle) per stage-object mesh of a PP_F model."""
    for cards in billboard_cards(raw):
        stems = sorted({stem for stem, _, _ in cards})
        rect = _rect([uv for _, _, uvs in cards for uv in uvs])
        yield stems, rect


def _rect(uv):
    return (min(u for u, _ in uv), min(v for _, v in uv), max(u for u, _ in uv), max(v for _, v in uv))


def stacked(a, b, height):
    """SceneryPack.cpp Stacked: two card quads ((x, y, z) positions, (u, v) UVs) stand as one tree when they share a
    plane, one's bottom edge lies on the other's top edge along the first card's up axis, and they overlap side to side."""
    import numpy as np
    def fit(pos, uv):
        m = np.c_[np.asarray(uv, float), np.ones(len(uv))]
        sol, *_ = np.linalg.lstsq(m, np.asarray(pos, float), rcond=None)
        return sol[0], sol[1], sol[2]  # du, dv, origin
    du, dv, origin = fit(*a); dub, dvb, _ = fit(*b)
    n, nb = np.cross(du, dv), np.cross(dub, dvb)
    if np.linalg.norm(n) < 1e-6 or np.linalg.norm(nb) < 1e-6: return False
    n, nb = n / np.linalg.norm(n), nb / np.linalg.norm(nb)
    if abs(n @ nb) <= .99: return False
    axes = np.array([du / np.linalg.norm(du), -dv / np.linalg.norm(dv), n])
    ea = (np.asarray(a[0], float) - origin) @ axes.T; eb = (np.asarray(b[0], float) - origin) @ axes.T
    eps = height * .01
    if np.abs(eb[:, 2]).max() > eps: return False
    if not (abs(ea[:, 1].min() - eb[:, 1].max()) <= eps or abs(eb[:, 1].min() - ea[:, 1].max()) <= eps): return False
    overlap = min(ea[:, 0].max(), eb[:, 0].max()) - max(ea[:, 0].min(), eb[:, 0].min())
    return overlap > .5 * min(np.ptp(ea[:, 0]), np.ptp(eb[:, 0]))


def billboard_cards(raw):
    """Per stage-object mesh of a PP_F model: [(texture stem, card positions, card UVs)], one entry per texture."""
    nn, nm, no, ns = struct.unpack_from('<4H', raw, 24)
    nt, = struct.unpack_from('<i', raw, 32)
    portals, = struct.unpack_from('<H', raw, 40)
    flags, vertices = struct.unpack_from('<2i', raw, 16)
    groups, records = struct.unpack_from('<2H', raw, 36)
    names_at, = struct.unpack_from('<I', raw, 12)
    mesh_at = 48 + nn * NODE
    object_at = mesh_at + (nm + no) * MESH
    tri_at = object_at + no * OBJECT + ns * SECTOR + portals * PORTAL
    vert_at = tri_at + nt * TRI
    names = []
    for i in range((len(raw) - names_at) // 260):
        name = raw[names_at + i * 260:names_at + (i + 1) * 260].split(b'\0')[0]
        if not name: break
        names.append(name.decode('ascii').replace('\\', '/').rsplit('/', 1)[-1].lower().rsplit('.', 1)[0])
    # Triangle texture slots follow the texture-group load order (export-finland-tree-placement.py).
    group_at = vert_at + vertices * (0x30 + 4) + flags * 0x14 + records * 0x5c
    slots = []
    for _ in range(groups):
        entries, = struct.unpack_from('<H', raw, group_at + 0xc)
        slots += [names[struct.unpack_from('<H', raw, group_at + 0x14 + e * 8)[0]] for e in range(entries)]
        group_at += 0x10 + entries * 8
    for oi in range(no):
        ptr, = struct.unpack_from('<I', raw, object_at + oi * OBJECT + 12)
        if ptr == 0xffffffff: continue
        m = mesh_at + (nm + ptr // MESH) * MESH
        vo, vc = struct.unpack_from('<Ii', raw, m + 12)
        to, tc = struct.unpack_from('<Ii', raw, m + 36)
        mflags, = struct.unpack_from('<I', raw, m + 48)
        if not mflags & 2 or vc < 3 or tc < 1: continue
        used = collections.defaultdict(list)
        for j in range(tc):
            t, = struct.unpack_from('<i', raw, tri_at + to + j * TRI + 4)
            for ix in struct.unpack_from('<3H', raw, tri_at + to + j * TRI + 0x40):
                if ix < vc and ix not in used[t]: used[t].append(ix)
        cards = []
        for t, ixs in sorted(used.items()):
            if not 0 <= t < len(slots): continue
            pos = [struct.unpack_from('<3f', raw, vert_at + vo + k * 48) for k in ixs]
            uv = [struct.unpack_from('<2f', raw, vert_at + vo + k * 48 + 32) for k in ixs]
            cards.append((slots[t], pos, uv))
        if cards: yield cards


def placed_rows(manifest):
    """{(archive, stem): [alpha boxes]} for every placed row of a pack manifest."""
    rows = collections.defaultdict(list)
    for line in Path(manifest).read_text().splitlines()[1:]:
        kind, archive, leaf, _, place, _ = line.split('\t')
        if kind not in ('tree', 'tree-atlas') or not place: continue
        n = [int(v) for v in place.split(',')]
        rows[(archive, leaf.rsplit('.', 1)[0].lower())].append((n[6] / n[0], n[7] / n[1], n[8] / n[0], n[9] / n[1]))
    return rows


def survey(data, rows, stems, verbose=False):
    sys.path.insert(0, str(HERE))
    import convert
    by_stem = collections.defaultdict(list)
    for archive, stem in rows: by_stem[stem].append(archive)
    out = collections.defaultdict(collections.Counter)
    for p in sorted(Path(data).rglob('*.bfl')):
        m = STAGE.match(p.name.lower())
        if not m or p.is_symlink(): continue
        prefix, detail = m.group(1), m.group(3)
        members = {k.lower(): v for k, v in _export.members(p.read_bytes())}
        raw = members.get('temp.obj')
        if not raw or raw[:4] != b'PP_F': continue
        country = COUNTRY.get(prefix, prefix)
        suffix = 'hit.bfl' if detail == 'hi' else 'lot.bfl'
        def boxes_for(stem):
            archives = [a for a in by_stem[stem] if a.startswith(prefix) and a.endswith(suffix)]
            if prefix == 'cha' and not archives: archives = [a for a in by_stem[stem] if a.endswith(suffix) and not a.startswith('fin')]
            return rows[(archives[0], stem)] if archives else None  # None: this country's card has no placed row
        for cards in billboard_cards(raw):
            names = sorted({stem for stem, _, _ in cards})
            if not any(s in stems for s in names): continue
            c = out[country]
            if len(names) == 2:
                # Stacked crown + trunk cards (SceneryPack.cpp): both resolve and stand as one billboard, or neither draws.
                c['stacked billboards'] += 1
                boxes = [boxes_for(stem) for stem, _, _ in cards]
                ys = [y for _, pos, _ in cards for _, y, _ in pos]
                if all(b is not None and convert.atlas_select_all(_rect(uv), b) for b, (_, _, uv) in zip(boxes, cards)) and \
                   stacked(cards[0][1:], cards[1][1:], max(ys) - min(ys)):
                    c['stacked resolved'] += 1
                else:
                    c['stacked: does not resolve'] += 1
                    if verbose: print('declined stacked', country, p.name, names, file=sys.stderr)
                continue
            if len(names) != 1:
                c['several textures (never replaced)'] += 1; continue
            stem = names[0]; rect = _rect([uv for _, _, uvs in cards for uv in uvs])
            boxes = boxes_for(stem)
            if boxes is None: continue
            atlas = len(boxes) > 1
            # A single tree on a full card took the full-canvas path before placements existed: not counted.
            if not atlas and rect[0] <= .02 and rect[1] <= .02 and rect[2] >= .98 and rect[3] >= .98: continue
            kind = 'atlas' if atlas else 'cropped single'
            c[kind + ' billboards'] += 1
            shown = convert.atlas_select_all(rect, boxes)
            if shown:
                c[kind + ' resolved'] += 1
                if len(shown) > 1: c[kind + ' resolved, whole card'] += 1
            else:
                c[kind + ': shows no whole tree'] += 1
                if verbose: print('declined', country, p.name, stem, tuple(round(x, 3) for x in rect), file=sys.stderr)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--input-dir', type=Path, required=True)
    ap.add_argument('--pack', type=Path, required=True, help='prepared scenery pack folder (manifest.tsv)')
    ap.add_argument('--json', action='store_true')
    ap.add_argument('--verbose', action='store_true', help='list declined billboards on stderr')
    a = ap.parse_args()
    rows = placed_rows(a.pack / 'manifest.tsv')
    atlas_stems = {s for (ar, s), boxes in rows.items() if len(boxes) > 1}
    result = survey(a.input_dir.resolve(strict=True), rows, {s for _, s in rows}, a.verbose)
    if a.json:
        print(json.dumps({k: dict(v) for k, v in result.items()}, indent=2, sort_keys=True)); return
    print('atlas cards in pack: %d (%s)' % (len(atlas_stems), ', '.join(sorted(atlas_stems))))
    for country in sorted(result):
        c = result[country]
        print('%-10s' % country, '; '.join('%s %d' % (k, v) for k, v in sorted(c.items())))


if __name__ == '__main__':
    main()
