#!/usr/bin/env python3
"""Where in the frame the windscreen panes are drawn. The panes themselves (on the glass, behind the dash, writing no
depth, nothing without a glass mesh) are run by cockpit_draw.cpp."""
from pathlib import Path
r = Path(__file__).resolve().parents[1]
g = (r / 'game/Game.cpp').read_text(encoding='utf-8')
g = g[g.index('int Game_DrawSceneViewport(SceneNode *pRoot'):]
# Inside the 3D pass, before world effects end and the HUD, and only in the view from the driver's seat.
assert g.index('Windshield_DrawCrackPane(bit)') < g.index('Gfx_EndWorldEffects();') < g.index('ScreenLine2D_Draw(3);')
assert 'if (paneType == 3)' in g
# The ridge is built on first cockpit dirt render. Keep the radius search
# separable so each output texel does not probe a square of input texels.
paint = (r / 'game/WindshieldPaint.h').read_text(encoding='utf-8')
ridge = paint.split('WindshieldPaint_Ridge(', 1)[1].split('WindshieldPaint_Draw(', 1)[0]
assert 'rowDistance2' in ridge and 'for (int i = -R; i <= R; i++)' not in ridge, (
    'windshield dirt ridge still probes a 15-by-15 neighbourhood per texel')
print('ok windscreen panes are drawn in the 3D pass')
