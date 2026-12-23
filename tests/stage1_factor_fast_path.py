#!/usr/bin/env python3
"""fixed.frag computes the converted trees' card colour stage (video.tree_match_lighting: stage 1 =
MODULATE(CURRENT, TFACTOR), alpha SELECTARG1(CURRENT), set by SceneryPack.cpp State()) directly,
ahead of the general stage-1 path, with the same values: colour = current * textureFactor, alpha =
current's. Native Sweden 3:0: the general path for that stage cost ~15% of the main scene's GPU time.
Pixel equivalence of the two paths: tests/stage1_factor_render.py (real GL executor).
Usage: stage1_factor_fast_path.py [fixed.frag]"""
import pathlib, re, sys

root = pathlib.Path(__file__).resolve().parents[1]
frag = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else root / 'src/render/shaders/fixed.frag'
src = frag.read_text()
gfx = (root / 'src/port/gfx.h').read_text()
pack = (root / 'game/SceneryPack.cpp').read_text()
fails = []

def enum(name):
    m = re.search(r'\b' + name + r'\s*=\s*(\d+)', gfx)
    return int(m.group(1)) if m else None

def const(name):
    m = re.search(r'\b' + name + r'\s*=\s*(\d+)', src)
    return int(m.group(1)) if m else None

# The shader's op numbers are the renderer's.
for op in ('MODULATE', 'SELECTARG1', 'DISABLE'):
    if const('TOP_' + op) != enum('GFX_TOP_' + op):
        fails.append(f'TOP_{op} differs from GFX_TOP_{op}')
current, tfactor = enum('GFX_TA_CURRENT'), enum('GFX_TA_TFACTOR')
if (current, tfactor) != (1, 3):
    fails.append(f'GFX_TA_CURRENT/TFACTOR are {current}/{tfactor}, the fast path assumes 1/3')

fast = 'if (stage1 == ivec4(TOP_MODULATE, 1, 3, TOP_SELECTARG1) && stage1b.x == 1) {'
body = 'current = vec4((current * textureFactor).rgb, current.a);'
general = '} else if (stage1.x != TOP_DISABLE) {'
at = src.find(fast)
if at < 0:
    fails.append('no stage-1 texture factor fast path in ' + str(frag))
else:
    after = src[at + len(fast):]
    if not after.lstrip().startswith(body):
        fails.append('fast path body is not colour = current * textureFactor, alpha = current')
    if general not in after[:400]:
        fails.append('the general stage-1 path does not follow the fast path as its else branch')
    # The general path's MODULATE and SELECTARG1 are the same arithmetic.
    if 'case TOP_MODULATE: return a * b;' not in src or 'case TOP_SELECTARG1: return a;' not in src:
        fails.append("Op's MODULATE/SELECTARG1 changed: the fast path would no longer match it")
    if 'case 1: v = current; break;' not in src or 'case 3: v = textureFactor; break;' not in src:
        fails.append('Arg 1/3 are no longer current/textureFactor')

# The tree stage is exactly that op.
state = re.search(r'if\(light\.shade\)\{(.*?)\}', pack, re.S)
want = ['Gfx_SetStageColorOp(1,GFX_TOP_MODULATE)', 'Gfx_SetStageColorArg1(1,GFX_TA_CURRENT)',
        'Gfx_SetStageColorArg2(1,GFX_TA_TFACTOR)', 'Gfx_SetStageAlphaOp(1,GFX_TOP_SELECTARG1)',
        'Gfx_SetStageAlphaArg1(1,GFX_TA_CURRENT)']
if not state or any(w not in state.group(1) for w in want):
    fails.append('SceneryPack State() card colour stage is not MODULATE(CURRENT, TFACTOR) / SELECTARG1(CURRENT)')

for f in fails:
    print('FAIL', f)
print('ok stage-1 texture factor fast path' if not fails else 'FAILED')
sys.exit(1 if fails else 0)
