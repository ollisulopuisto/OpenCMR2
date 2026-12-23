# Command line and launcher of the complete cockpit interior (video.cockpit_full_interior, game/CabinInterior.h). The draw,
# its place between interior and hull, and the rebuild for another car or stage are run by cockpit_draw.cpp.
from pathlib import Path
root = Path(__file__).resolve().parents[1]
def read(p): return (root / p).read_text(encoding='utf-8')
en = read('src/platform/enhancements.h'); wg = read('game/WindshieldGlass.cpp')
assert en.count('--cockpit-full-interior') >= 4, 'whitelist, parser, error text and help entries'
assert 'overrides["video.cockpit_full_interior"]' in en
body = wg[wg.index('int WindshieldGlass_DrawFullInterior('):]
body = body[:body.index('\n}\n')]
assert 'Graphics_SetLightingMode(lighting)' in body, 'the lighting mode must be put back'
rb = read('rebuild.sh')
assert '|--cockpit-full-interior|' in rb and '|--cockpit-full-interior=*|' in rb
assert '--cockpit-full-interior' not in read('tools/all-mods.flags')
print('ok cockpit full interior wiring')
