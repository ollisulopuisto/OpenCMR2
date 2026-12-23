#!/usr/bin/env python3
"""Which roadside vegetation cards still render flat (numbers only, no artwork).

Walks every stage archive's temp.sht / temp.c3d / temp.obj C3D model the way
game/SceneryPack.cpp sees it (meshes with flag 0x800 and not flag 2, one part
per run of triangles with the same texture), and for each vegetation-named
part classifies every quad with a Python mirror of StripVolume::FitQuad and
BrushRelief::AwayFromRoad / AwayFromRoadWide (route from <stage>.cat).

Per stage and texture it prints how many quads get a body and through which
side test (strict = facing the road within 60 units, wide = clear gain within
150, clear = never nearer a road or 25+ units from all of them), and why the
rest stay flat. idx = the card's DDS SHA-256 is in game/StripCutoutSources.inc;
row = the stage has a kGenericStrips row (fin01/fra01/gre01 use their own paths).
Originals are read-only; nothing is written unless --json is given.
"""
import argparse, hashlib, importlib.util, json, math, re, struct, sys
from collections import defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
_spec = importlib.util.spec_from_file_location('export_evidence', HERE / 'export-evidence.py')
_export = importlib.util.module_from_spec(_spec); _spec.loader.exec_module(_export)

NODE, MESH, OBJ, SECTOR, PORTAL, TRI, VERT = 0x18c, 0x120, 0xa0, 0x88, 0x1c, 76, 48
STAGE = re.compile(r'^([a-z]{2,3}\d\d)(hi|lo)\.bfl$')   # uk01 has a two-letter country
VEG = re.compile(r'^(tre|bsh|hdg|tsh|shr|fir|sap|bush|hed|grs|plt|fol|pal|tree)')
# Constants mirrored from game/StripVolume.h and game/BrushRelief.h.
MIN_HEIGHT, MIN_ROAD_FACING, DEPTH, BEND = 0.9, 0.7, 0.8 * 4 + 0.9, 0.25
STRICT_DIST, WIDE_DIST, WIDE_GAIN, CLEAR_DIST = 60.0, 150.0, 0.25, 25.0


def fix(b, o): return struct.unpack_from('<i', b, o)[0] / 65536.0


def names(b):
    tn = struct.unpack_from('<i', b, 0xc)[0]; out = []; i = 0
    while tn + (i + 1) * 260 <= len(b):
        s = b[tn + i * 260: tn + (i + 1) * 260].split(b'\x00')[0]
        if not s: break
        out.append(s.decode('ascii', 'replace').split('\\')[-1].lower()); i += 1
    return out


def route_nodes(raw):
    n = len(raw) // 44; pos = [(fix(raw, i * 44), fix(raw, i * 44 + 8)) for i in range(n)]; last = n
    for i in range(n - 1, 0, -1):
        if raw[i * 44 + 0x18] & 1: last = i + 1; break
    return pos[:last]


class Route:
    """Nearest route point (XZ, segments) on a coarse grid of segments."""
    def __init__(self, pts, cell=40.0):
        self.p, self.cell, self.grid = pts, cell, defaultdict(list)
        for i in range(len(pts)):
            a = pts[i]; b = pts[i + 1] if i + 1 < len(pts) else a
            for gx in range(int(math.floor(min(a[0], b[0]) / cell)), int(math.floor(max(a[0], b[0]) / cell)) + 1):
                for gz in range(int(math.floor(min(a[1], b[1]) / cell)), int(math.floor(max(a[1], b[1]) / cell)) + 1):
                    self.grid[(gx, gz)].append(i)

    def _seg(self, i, x, z):
        ax, az = self.p[i]; px, pz = ax, az
        if i + 1 < len(self.p):
            dx, dz = self.p[i + 1][0] - ax, self.p[i + 1][1] - az; l2 = dx * dx + dz * dz
            if l2 > 1e-6:
                t = max(0.0, min(1.0, ((x - ax) * dx + (z - az) * dz) / l2)); px, pz = ax + dx * t, az + dz * t
        return (px - x) ** 2 + (pz - z) ** 2, px, pz

    def nearest(self, x, z):
        gx, gz = int(math.floor(x / self.cell)), int(math.floor(z / self.cell))
        best = None
        for r in range(0, 8):
            cand = set()
            for ix in range(gx - r, gx + r + 1):
                for iz in range(gz - r, gz + r + 1):
                    if max(abs(ix - gx), abs(iz - gz)) == r: cand.update(self.grid.get((ix, iz), ()))
            for i in cand:
                s = self._seg(i, x, z)
                if best is None or s[0] < best[0]: best = s
            if best is not None and math.sqrt(best[0]) <= r * self.cell: return best
        return min((self._seg(i, x, z) for i in range(len(self.p))), key=lambda s: s[0])

    def dist(self, x, z): return math.sqrt(self.nearest(x, z)[0])


def away_strict(qa, qb, n, route):
    nx, nz = n[0], n[2]; nl = math.hypot(nx, nz)
    if nl < 0.3: return None
    nx, nz = nx / nl, nz / nl
    mx, mz = (qa[0] + qb[0]) * .5, (qa[2] + qb[2]) * .5
    best, bx, bz = route.nearest(mx, mz); dist = math.sqrt(best)
    if dist > STRICT_DIST: return None
    side = (bx - mx) * nx + (bz - mz) * nz
    if abs(side) < 0.05 or abs(side) < MIN_ROAD_FACING * dist: return None
    s = -1.0 if side > 0 else 1.0
    if route.nearest(mx + nx * s * DEPTH, mz + nz * s * DEPTH)[0] < best - 1e-3: return None
    return (nx * s, 0.0, nz * s)


def away_wide(qa, qb, n, route):
    a = away_strict(qa, qb, n, route)
    if a: return a, 'strict'
    nx, nz = n[0], n[2]; nl = math.hypot(nx, nz)
    if nl < 0.3: return None, 'not vertical'
    nx, nz = nx / nl, nz / nl
    px = [(qa[0] + qb[0]) * .5, qa[0], qb[0]]; pz = [(qa[2] + qb[2]) * .5, qa[2], qb[2]]
    base = [route.dist(px[k], pz[k]) for k in range(3)]
    plus = [route.dist(px[k] + nx * DEPTH, pz[k] + nz * DEPTH) for k in range(3)]
    minus = [route.dist(px[k] - nx * DEPTH, pz[k] - nz * DEPTH) for k in range(3)]
    if base[0] > WIDE_DIST: return None, 'far (>150)'
    s = -1.0 if minus[0] > plus[0] else 1.0
    chosen, other = (plus, minus) if s > 0 else (minus, plus)
    if chosen[0] - base[0] < WIDE_GAIN or chosen[0] - other[0] < WIDE_GAIN: return None, 'no clear side'
    if any(chosen[k] < base[k] - 1e-3 for k in (1, 2)): return None, 'end approaches road'
    return (nx * s, 0.0, nz * s), 'wide'


def away_clear(qa, qb, n, route):
    """BrushRelief::AwayFromRoadClear: (away, tier) or (None, reason)."""
    a, why = away_wide(qa, qb, n, route)
    if a: return a, why
    nx, nz = n[0], n[2]; nl = math.hypot(nx, nz)
    if nl < 0.3: return None, 'not vertical'
    nx, nz = nx / nl, nz / nl
    px = [(qa[0] + qb[0]) * .5, qa[0], qb[0]]; pz = [(qa[2] + qb[2]) * .5, qa[2], qb[2]]
    oks, gains = [True, True], [0.0, 0.0]
    for i, s in enumerate((1.0, -1.0)):
        gain = 1e30
        for k in range(3):
            base = route.dist(px[k], pz[k]); moved = route.dist(px[k] + nx * s * DEPTH, pz[k] + nz * s * DEPTH)
            if moved < base - 1e-3 and moved < CLEAR_DIST: oks[i] = False; break
            gain = min(gain, moved - base)
        gains[i] = gain
    if all(oks) and abs(gains[0] - gains[1]) < WIDE_GAIN and min(gains) > WIDE_GAIN: return None, 'route in the card plane'
    side = 1.0 if oks[0] and (not oks[1] or gains[0] >= gains[1] - 1e-4) else (-1.0 if oks[1] else 0)
    if not side: return None, 'roads close on both sides'
    return (nx * side, 0.0, nz * side), 'clear'


def model_parts(b):
    """Yield (member mesh index, texture index, [absolute vertex indices], vertex base offset, flags)."""
    if b[:4] != b'PP_F': return
    nn, nm, no, ns = struct.unpack_from('<4H', b, 24); tri_n = struct.unpack_from('<I', b, 32)[0]
    portals = struct.unpack_from('<H', b, 40)[0]
    mesh0 = 48 + nn * NODE; obj0 = mesh0 + (nm + no) * MESH; sec0 = obj0 + no * OBJ
    ts = sec0 + ns * SECTOR + portals * PORTAL; vs = ts + tri_n * TRI
    if vs > len(b): raise ValueError('header counts exceed file size')
    for mi in range(nm + no):
        m = mesh0 + mi * MESH
        flags = struct.unpack_from('<I', b, m + 48)[0]
        vo = struct.unpack_from('<I', b, m + 12)[0]; to, tc = struct.unpack_from('<II', b, m + 36)
        last, runs = -99, []
        for ti in range(tc):
            off = ts + to + ti * TRI
            t = struct.unpack_from('<i', b, off + 4)[0]; ids = struct.unpack_from('<3H', b, off + 64)
            if t != last: runs.append((t, [])); last = t
            runs[-1][1].extend(ids)
        for t, idx in runs: yield mi, t, idx, vs + vo, flags


def vertex(b, base, j):
    o = base + j * VERT
    x, y, z = struct.unpack_from('<3f', b, o); u, v = struct.unpack_from('<2f', b, o + 32)
    return (x, y, z), (u, v)


def fit_quad(c):
    """Mirror of StripVolume::FitQuad up to the side test. c[slot] = (xyz, uv). Returns (reason, (normal, qa, qb))."""
    for k in range(4):
        if c[k][1] != (float(k & 1), float(k >> 1)): return 'cropped uv', None
    p = [c[k][0] for k in range(4)]
    sub = lambda a, b: [a[i] - b[i] for i in range(3)]
    down, down2, across = sub(p[2], p[0]), sub(p[3], p[1]), sub(p[1], p[0])
    ln = lambda v: math.sqrt(sum(x * x for x in v))
    h, h2, width = ln(down), ln(down2), ln(across)
    if min(h, h2) < MIN_HEIGHT or width < 0.5: return 'short', None
    if down[1] > -0.9 * h or down2[1] > -0.9 * h2: return 'not vertical', None
    hl = math.hypot(across[0], across[2])
    if hl < 0.5 * width: return 'not vertical', None
    n = [across[2] / hl, 0.0, -across[0] / hl]
    for k in (2, 3):
        d = sub(p[k], p[0])
        if abs(d[0] * n[0] + d[2] * n[2]) > BEND * width + 0.05: return 'folded', None
    return None, (n, p[0], p[1])


def classify_part(b, base, idx, route):
    """Counts per outcome for one part (generic strip rules)."""
    out = defaultdict(int)
    if len(idx) < 6 or len(idx) > 12000 or len(idx) % 6:
        out['part shape'] += len(idx) // 6 or 1; return out
    for at in range(0, len(idx), 6):
        slots, ok = {}, True
        for j in idx[at:at + 6]:
            xyz, uv = vertex(b, base, j)
            if uv[0] not in (0.0, 1.0) or uv[1] not in (0.0, 1.0): ok = False; break
            s = int(uv[0]) + 2 * int(uv[1])
            if s in slots and slots[s][2] != j: ok = False; break
            slots[s] = (xyz, uv, j)
        if not ok or len(slots) != 4: out['cropped uv'] += 1; continue
        reason, fit = fit_quad([slots[k] for k in range(4)])
        if reason: out[reason] += 1; continue
        n, qa, qb = fit
        a, why = away_clear(qa, qb, n, route)
        out[why if a else 'flat: ' + why] += 1
    return out


def generic_stages():
    return set(re.findall(r'\{"([a-z]+\d\d)",', (ROOT / 'game/StageGenericRows.inc').read_text()))


def load_strip_hashes():
    return set(re.findall(r'"([0-9a-f]{64})"', (ROOT / 'game/StripCutoutSources.inc').read_text()))


def survey(data, only=None, detail='hi'):
    data = data.resolve(strict=True)
    stages, cards = {}, defaultdict(dict)   # cards[name][sha] = archive
    for p in sorted(data.rglob('*.bfl')):
        n = p.name.lower(); m = STAGE.match(n)
        if m and m.group(2) == detail and (not only or m.group(1).startswith(only)): stages[m.group(1)] = p
        if n.endswith(('hit.bfl', 'lot.bfl')) or m:
            for name, raw in _export.members(p.read_bytes()):
                ln = name.lower().split('\\')[-1]
                if ln.endswith('.dds') and VEG.match(ln): cards[ln[:-4]].setdefault(hashlib.sha256(raw).hexdigest(), n)
    indexed, enabled = load_strip_hashes(), generic_stages()
    rows = []
    for stage, path in sorted(stages.items()):
        members = {n.lower(): raw for n, raw in _export.members(path.read_bytes())}
        cats = [n for n in members if n.endswith('.cat')]
        cat = members.get(stage + '.cat') or (members[cats[0]] if len(cats) == 1 else None)
        if not cat: print('skip %s: no route' % stage, file=sys.stderr); continue
        route = Route(route_nodes(cat))
        for member in ('temp.sht', 'temp.c3d', 'temp.obj'):
            b = members.get(member)
            if not b or b[:4] != b'PP_F': continue
            tex = names(b)
            agg = defaultdict(lambda: defaultdict(int))
            for mi, t, idx, base, flags in model_parts(b):
                if not 0 <= t < len(tex) or not VEG.match(tex[t]): continue
                stem = tex[t].rsplit('.', 1)[0]
                if not (flags & 0x800) or (flags & 2):
                    agg[stem]['not a fixed part (flags)'] += max(1, len(idx) // 6); continue
                for k, v in classify_part(b, base, idx, route).items(): agg[stem][k] += v
            for stem, counts in sorted(agg.items()):
                shas = cards.get(stem, {})
                rows.append({'stage': stage, 'member': member, 'texture': stem, 'generic_row': stage in enabled,
                             'indexed': any(s in indexed for s in shas), 'counts': dict(counts)})
    return rows


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--input-dir', type=Path, required=True)
    ap.add_argument('--stage', help='stage id prefix (e.g. fin01, swe, uk)')
    ap.add_argument('--detail', default='hi', choices=('hi', 'lo'))
    ap.add_argument('--json', type=Path, help='write the rows as JSON (outside the game data)')
    a = ap.parse_args()
    rows = survey(a.input_dir, a.stage, a.detail)
    for r in rows:
        print('%-6s %-9s %-10s %-3s %-3s %s' % (r['stage'], r['member'], r['texture'], 'idx' if r['indexed'] else '-',
                                         'row' if r['generic_row'] else '-',
                                         ' '.join('%s=%d' % kv for kv in sorted(r['counts'].items()))))
    if a.json: a.json.write_text(json.dumps(rows, indent=1))


if __name__ == '__main__':
    main()
