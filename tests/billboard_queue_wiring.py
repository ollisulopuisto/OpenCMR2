#!/usr/bin/env python3
"""Source wiring: the mote 'queued' counter only counts quads Billboard_Add accepted."""
import pathlib, re
g = (pathlib.Path(__file__).resolve().parents[1] / 'game/Graphics.cpp').read_text()
loop = g[g.index('const int queuedBefore = g_unk0x006dd784;'):g.index('// Camera-facing cloud sheets are fallback only')]
assert re.search(r'if \(g_particleTypeCount > AIR_MOTE_TYPE && pType == &g_particleTypes\[AIR_MOTE_TYPE\]\) \{\s*if \(g_unk0x006dd784 > queuedBefore\) \+\+g_airMotesDrawn; else \+\+g_airMotesRefused;', loop, re.S), 'air mote queued counter must follow acceptance'
assert 'billboards_submitted' not in g, 'old label overstated: queued is not drawn/visible'
assert 'Gfx_GetBlendDepthState' in g and 'billboard draw state:' in g
print('billboard queue wiring ok')
