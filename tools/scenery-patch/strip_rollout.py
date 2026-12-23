#!/usr/bin/env python3
"""Generic forest-strip / hedge-row rollout metadata (hashes only, no artwork).

Every country's full-canvas forest strips and hedge rows were reviewed on a
private contact sheet and named in REVIEWED below. Offline stage-mesh checks
(temp.sht/temp.c3d) found every one of them drawn as whole-canvas quads, so the
runtime can extrude them without per-part geometry hashes (game/StripVolume.h).

From an owned install this tool records, per indexed card, the DDS SHA-256,
dimensions and the reviewed 2x integer-filter output digest, plus the
temp.c3d SHA-256 of every stage archive. It rewrites only metadata files:
  tools/scenery-patch/uprez-textures.json   (new full-canvas-cutout rows, stage "generic")
  tools/scenery-patch/source-index.json     (new strip entries, never converted to trees)
  game/StripCutoutSources.inc               (runtime strip-cutout source table)
  game/StageGenericRows.inc                 (StageGates rows with kGenericStrips)
Originals are read-only. Duplicate bytes (Japan reuses UK/Greece cards) are
recorded once; the runtime routes by exact DDS hash.
"""
import argparse, hashlib, importlib.util, io, json, re
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
_spec = importlib.util.spec_from_file_location('export_evidence', HERE / 'export-evidence.py')
_export = importlib.util.module_from_spec(_spec); _spec.loader.exec_module(_export)

# Reviewed on private contact sheets (2026-12-23). Rejected and never listed:
# pal_* (palace facade and gates), tre_fala/tre_stp (log, rock), and the
# multi-tree atlases drawn through sub-rectangle UVs in temp.obj (tre_sd*,
# tre_3ab/3cd/06cd, bsh_02/gr2/405/406, shr_lf4a, tre_bt1, tre_fr9a).
HEDGE = 'hedge-strip'
FOREST = 'multi-tree-strip'
REVIEWED = {
    # fin02-10: low brush hedge rows (fin01 uses its own hashed tresh strips).
    'fin': {s: HEDGE for s in ('bsht1a', 'bsht1b', 'bsht1c', 'bsht1d', 'bsht1e')},
    'aus': {**{s: HEDGE for s in ('bsh_sh1a', 'bsh_sh1b', 'bsh_sh1c', 'bsh_sh1z')},
            **{s: FOREST for s in ('tre_sh1a', 'tre_sh1b', 'tre_sh2a', 'tre_sh2b', 'tre_sh3a', 'tre_sh3b', 'tre_sh4a',
                                   'tre_sh4b', 'tre_sh54', 'tre_sh56', 'tre_sh5a', 'tre_sh5b', 'tre_sh65', 'tre_sh6a', 'tre_sh6b')}},
    'gre': {**{s: HEDGE for s in ('bsh_sh1b',)},
            **{s: FOREST for s in ('tre_fra', 'tre_frb', 'tre_frc', 'tre_frz', 'tre_s1_z')}},
    'swe': {s: FOREST for s in ('tre_fira', 'tre_firb', 'tre_firc', 'tre_firz', 'tre_hs1', 'tre_hs1a', 'tre_hs1b',
                                'tre_hs1c', 'tre_hs1z', 'tre_hs2')},
    'ita': {s: FOREST for s in ('tre_w01a', 'tre_w01b', 'tre_w02a', 'tre_w02b', 'tre_w03a', 'tre_w03b', 'tre_w04a',
                                'tre_w04b', 'tre_w05a', 'tre_w05b', 'tre_w08a', 'tre_w08b', 'tre_w08c', 'tre_w08d',
                                'tre_w08e', 'tre_w09a', 'tre_w09b')},
    'ken': {**{s: HEDGE for s in ('bsh_sha', 'bsh_shb', 'bsh_shc', 'bsh_shz')},
            **{s: FOREST for s in ('tre_kn1a', 'tre_kn1b', 'tre_kn1c', 'tre_kn1z')}},
    'uk': {**{s: HEDGE for s in ('bsh_uk1a', 'bsh_uk1b', 'bsh_uk1c', 'bsh_uk1d', 'hdg_md1a', 'hdg_md1b', 'hdg_mr2a', 'hdg_mr2b')},
           **{s: FOREST for s in ('tre_fl1a', 'tre_fl1b', 'tre_fl1c', 'tre_fl1d', 'tre_fs1a', 'tre_fs1b', 'tre_fs1c', 'tre_fs1d',
                                  'tre_st1a', 'tre_st1b', 'tre_st2a', 'tre_st2b',
                                  'treshf1a', 'treshf1b', 'treshf1c', 'treshf1d', 'treshf2a', 'treshf2b', 'treshf2c', 'treshf2d',
                                  'treshf3a', 'treshf3b', 'treshf3c', 'treshf3d', 'tsh_egr1b', 'tsh_egr1c', 'tsh_egr1d', 'tsh_egr1e',
                                  'tsh_ha1b', 'tsh_ha1c', 'tsh_hb1b', 'tsh_hb1c', 'tsh_hc1a', 'tsh_hc1b', 'tsh_hc1c', 'tsh_hc1d')}},
    'jap': {s: FOREST for s in ('tre_fra', 'tre_frb', 'tre_frc', 'tre_frz', 'treshf3b', 'treshf3c',
                                'tsh_ha1b', 'tsh_ha1c', 'tsh_hb1b', 'tsh_hb1c', 'tsh_hc1b', 'tsh_hc1c')},
}
# Cutouts already filtered for fin01/fra01/gre01 whose other stages use the same generic path.
EXISTING_STRIP = re.compile(r'^(tresh|tresbg|tresfg|tre_w2|tre_wl|bsh_st1|bsh_sh1|tre_s1_[abcz])')
STAGE_ARCHIVE = re.compile(r'^([a-z]{2,3}\d\d)(hi|lo)\.bfl$')   # uk01 has a two-letter country code


def archives(data):
    found = {}
    for p in sorted(data.rglob('*')):
        n = p.name.lower()
        if p.is_file() and not p.is_symlink() and (n.endswith('hit.bfl') or n.endswith('lot.bfl') or STAGE_ARCHIVE.match(n)):
            if n in found: raise ValueError('Need exactly one ' + n)
            found[n] = p
    return found


def strip_rows(found, encode):
    """New uprez rows for every reviewed card present, deduplicated by bytes."""
    rows, seen = [], set()
    for country, cards in REVIEWED.items():
        for archive in (country + 'hit.bfl', country + 'lot.bfl'):
            if archive not in found: raise ValueError('Missing ' + archive)
            members = {n.lower(): raw for n, raw in _export.members(found[archive].read_bytes())}
            for stem, category in sorted(cards.items()):
                raw = members.get(stem + '.dds')
                if raw is None: continue  # some low archives drop a card (e.g. uklot)
                digest = hashlib.sha256(raw).hexdigest()
                if digest in seen: continue
                seen.add(digest)
                from PIL import Image
                image = Image.open(io.BytesIO(raw))
                if image.convert('RGBA').getchannel('A').getextrema()[0] == 255: raise ValueError('Strip card has no cutout: ' + archive + '/' + stem)
                row = {'archive': archive, 'member': stem + '.dds', 'sha256': digest, 'bytes': len(raw),
                       'width': image.size[0], 'height': image.size[1], 'repeat': [False, False],
                       'output': stem + '-' + archive[:-4] + '.rgba', 'kind': 'full-canvas-cutout',
                       'category': category, 'stage': 'generic', 'usage': 'temp.sht full-canvas strip'}
                row['output_sha256'] = hashlib.sha256(encode(raw, row)).hexdigest()
                rows.append(row)
    return rows


def stage_hashes(found):
    stages = {}
    for name, path in found.items():
        m = STAGE_ARCHIVE.match(name)
        if not m: continue
        members = {n.lower(): raw for n, raw in _export.members(path.read_bytes())}
        if 'temp.c3d' not in members: raise ValueError(name + ' has no temp.c3d')
        stages.setdefault(m.group(1), {})[m.group(2)] = hashlib.sha256(members['temp.c3d']).hexdigest()
    return stages


def render_sources(rows):
    lines = ['// Generated by tools/scenery-patch/strip_rollout.py. Metadata only, no texture bytes.',
             '// Full-canvas forest-strip / hedge-row cutouts the generic strip path (StripVolume.h) may extrude.',
             'static const Source stripCutoutSources[]={']
    lines += ['{"%s","%s","%s"},' % (r['sha256'], r['output'], r['output_sha256']) for r in rows]
    return '\n'.join(lines + ['};', ''])


def render_stages(stages, skip):
    lines = ['// Generated by tools/scenery-patch/strip_rollout.py: temp.c3d SHA-256 of every owned stage',
             '// archive (hi, lo). These rows enable only the generic strip volume.']
    for stage in sorted(stages):
        if stage in skip: continue
        h = stages[stage]
        lines.append(' {"%s",true,{%s,%s},kGenericStrips},' % (stage, '"%s"' % h['hi'] if 'hi' in h else 'nullptr', '"%s"' % h['lo'] if 'lo' in h else 'nullptr'))
    return '\n'.join(lines + [''])


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--input-dir', type=Path, required=True)
    ap.add_argument('--check-only', action='store_true', help='verify the committed metadata matches the install; write nothing')
    a = ap.parse_args()
    import uprez_prepare
    found = archives(a.input_dir.resolve(strict=True))
    index_path, uprez_path, index = HERE / 'source-index.json', HERE / 'uprez-textures.json', None
    uprez = json.loads(uprez_path.read_text()); index = json.loads(index_path.read_text())
    base = [r for r in uprez['sources'] if r.get('stage') != 'generic']
    known = {r['sha256'] for r in base}
    new = [r for r in strip_rows(found, uprez_prepare.encode) if r['sha256'] not in known]
    existing = [r for r in base if r.get('kind') == 'full-canvas-cutout' and EXISTING_STRIP.match(r['member'])]
    sources = render_sources(existing + new)
    stages = render_stages(stage_hashes(found), {'fra01', 'fin01', 'gre01'})
    entries = {r['archive'] + '/' + r['member']: {'sha256': r['sha256'], 'width': r['width'], 'height': r['height'],
                                                  'kind': 'tree', 'category': r['category']} for r in new}
    targets = {ROOT / 'game/StripCutoutSources.inc': sources, ROOT / 'game/StageGenericRows.inc': stages}
    if a.check_only:
        bad = [str(p.relative_to(ROOT)) for p, text in targets.items() if not p.exists() or p.read_text() != text]
        if [r for r in uprez['sources'] if r.get('stage') == 'generic'] != new: bad.append('uprez-textures.json')
        if any((index.get(k) or {}).get('sha256') != v['sha256'] for k, v in entries.items()): bad.append('source-index.json')
        if bad: raise SystemExit('Strip rollout metadata differs from this install: ' + ', '.join(bad))
        print('strip rollout: %d new cards, %d existing strip cutouts, metadata matches' % (len(new), len(existing)))
        return
    uprez['sources'] = base + new
    uprez_path.write_text(json.dumps(uprez, indent=2) + '\n')
    for k, v in entries.items(): index.setdefault(k, v)
    index_path.write_text(json.dumps(index, indent=2) + '\n')
    for p, text in targets.items(): p.write_text(text)
    print('strip rollout: %d new cards, %d existing strip cutouts, %d stage rows' % (len(new), len(existing), stages.count('kGenericStrips')))


if __name__ == '__main__':
    main()
