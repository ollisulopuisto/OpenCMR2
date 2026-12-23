# Command line and launcher of the cockpit cabin hull (video.cockpit_cabin_hull, game/CabinHull.h). The draw order around the
# interior and the views that get it are run by cockpit_draw.cpp.
from pathlib import Path
root = Path(__file__).resolve().parents[1]
def read(p): return (root / p).read_text(encoding='utf-8')
en = read('src/platform/enhancements.h')
assert en.count('--cockpit-cabin-hull') >= 4, 'whitelist, parser, error text and help entries'
assert 'overrides["video.cockpit_cabin_hull"]' in en
rb = read('rebuild.sh')
assert '--cockpit-cabin-hull)' in rb and '--cockpit-cabin-hull=*)' in rb
assert '--cockpit-cabin-hull' not in read('tools/all-mods.flags')
print('ok cockpit cabin hull wiring')
