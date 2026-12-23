# Wiring of the complete cockpit interior (video.cockpit_full_interior, game/CabinInterior.h).
from pathlib import Path
root = Path(__file__).resolve().parents[1]
def read(p): return (root / p).read_text()
en = read('src/platform/enhancements.h'); wg = read('game/WindshieldGlass.cpp'); game = read('game/Game.cpp')
assert en.count('--cockpit-full-interior') >= 4, 'whitelist, parser, error text and help entries'
assert 'overrides["video.cockpit_full_interior"]' in en
body = wg[wg.index('int WindshieldGlass_DrawFullInterior('):]
body = body[:body.index('\n}\n')]
for k in ('Sys_GetOption("video.cockpit_full_interior", 0) == 0', 'Gfx_PushState()', 'Gfx_PopState()',
          'Graphics_SetLightingMode(lighting)', 'f.root != root'):
    assert k in body, k
reset = wg[wg.index('void WindshieldGlass_ResetCache(void)'):]
assert 'g_wgFullInterior' in reset[:reset.index('\n}\n')], 'node pointers must not survive a stage change'
# Own cockpit only; after the interior (whose depth it needs), before the hull writes depth.
s = game[game.index('void Game_DrawSortedNodes(int bit)'):]
s = s[:s.index('\n}\n')]
assert s.index('Game_DrawViewMaskNode(pNode, bit)') < s.index('WindshieldGlass_DrawFullInterior(cockpitCar)') \
    < s.index('WindshieldGlass_DrawCabinHull(hullCar, 1, &eye)')
assert game.count('WindshieldGlass_DrawFullInterior(') == 1
rb = read('rebuild.sh')
assert '|--cockpit-full-interior|' in rb and '|--cockpit-full-interior=*|' in rb
assert '--cockpit-full-interior' not in read('tools/all-mods.flags')
print('ok cockpit full interior wiring')
