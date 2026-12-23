# Wiring of the cockpit cabin hull (video.cockpit_cabin_hull, game/CabinHull.h):
# default off, CLI flag, draw order around the cockpit interior root, cockpit-only gate.
import re
from pathlib import Path
root = Path(__file__).resolve().parents[1]
def read(p): return (root / p).read_text()
en = read('src/platform/enhancements.h'); wg = read('game/WindshieldGlass.cpp'); game = read('game/Game.cpp')
assert en.count('--cockpit-cabin-hull') >= 4, 'whitelist, parser, error text and help entries'
assert 'overrides["video.cockpit_cabin_hull"]' in en
assert 'Sys_GetOption("video.cockpit_cabin_hull", 0)' in wg, 'runtime default must be off'
assert 'Sys_GetOption("video.cockpit_cabin_hull", 0)' in game, 'hook default must be off'
assert 'int WindshieldGlass_DrawCabinHull(int car, int pass, const FixVector *eye);' in read('game/GraphicsOptions.h')
body = wg[wg.index('int WindshieldGlass_DrawCabinHull('):]
body = body[:body.index('\n}\n')]
for k in ('StageTiming_GetCarReplayRecord(car)', 'CabinHull::AppendMesh', 'CabinHull::SortFarToNear',
          'CabinHull::SetPassState', 'Gfx_PushState()', 'Gfx_PopState()', 'Gfx_SetObjectId((unsigned)car + 1)'):
    assert k in body, k
assert 'g_wgHullCar != car' in body, 'the depth pass must never run without its colour pass'
# Cockpit-only gate: own view camera, type 3, the car's own interior root, visible in this view.
gate = game[game.index('static int Game_OwnCockpitCar('):]
gate = gate[:gate.index('\n}\n')]
for k in ('g_viewNodes[bit]', 'g_carInteriorRoots[car]', 'viewType == 3', '(1 << bit)', 'bit >= 2'):
    assert k in gate, k
# Order inside the sorted draw: hull colour -> interior node -> hull depth.
sorted_ = game[game.index('void Game_DrawSortedNodes(int bit)'):]
sorted_ = sorted_[:sorted_.index('\n}\n')]
c0 = sorted_.index('WindshieldGlass_DrawCabinHull(hullCar, 0, &eye)')
nd = sorted_.index('Game_DrawViewMaskNode(pNode, bit)')
c1 = sorted_.index('WindshieldGlass_DrawCabinHull(hullCar, 1, &eye)')
assert c0 < nd < c1, 'colour before the interior, depth after it'
assert len(re.findall(r'WindshieldGlass_DrawCabinHull\(', game)) == 2
# Launcher passthrough, and not baked into --all-mods while native look is unverified.
rb = read('rebuild.sh')
assert '--cockpit-cabin-hull)' in rb and '--cockpit-cabin-hull=*)' in rb
assert '--cockpit-cabin-hull' not in read('tools/all-mods.flags')
print('ok cockpit cabin hull wiring')
