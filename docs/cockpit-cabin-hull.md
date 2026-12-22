# Cockpit cabin hull (video.cockpit_cabin_hull, 2026-12-23)

Owner report: in the cockpit view, when the speed FOV widens the view or the
eye moves back, the interior model's edges show: no roof, pillars, rear doors,
floor or rear of the cabin, so the world shows through holes.

`--cockpit-cabin-hull 1` (default 0) fills those holes with the car's own
exterior body seen from the inside. Every car: it reads the exterior part
meshes the game already deforms for damage (the CarPartSet the crack pane
uses), so dents follow.

## What is drawn

- Exterior part nodes except wheels (1-4), the window node (7) and lamps (0x0e).
- Only faces whose back is towards the eye (the shell seen from inside).
- No glass: any triangle with a damage swap texture is left out. Offline over
  all 23 exteriors every such triangle outside the window/lamp/wheel nodes uses
  a window texture, so side and rear quarter glass stay see-through.
- No node 6 faces without flag 0x8000: the low-poly seats and headliner built
  to be seen through the windows from outside. They would sit right in front of
  a pulled-back eye.
- Flat dark grey, scaled by the scene ambient (no glowing roof on dark stages)
  and darker at grazing angles so the planes read apart. Untextured.

## Why two passes

The interior must win wherever it exists, and depth cannot decide that: on
several cars (206, Puma, offline ray cast) the exterior roof sits nearer the
eye than the cockpit headliner. `Game_DrawSortedNodes` therefore wraps the
cockpit interior root's draw, only in that car's own cockpit view (view 0/1,
camera type 3, the view's own camera):

1. hull colour, depth tested against the world, no depth write, far to near;
2. the interior draws as before and covers the hull wherever it exists;
3. hull depth only (colour kept with ZERO/ONE blending), so later world
   effects, particles and fog beams treat the hull as opaque.

The hull carries the car's object id (car + 1), like the interior. No physics
or gameplay path is touched; replays and split screen use the same per-view
gate.

## Evidence

- `tests/cockpit_cabin_hull.cpp`: node/triangle selection, facing, tint, world
  transform, bad input, sort order. Each rule was mutation-checked (the test
  fails when the rule is broken).
- `tests/cockpit_cabin_hull_wiring.py`: default off, CLI flag, gate, draw order.
- `tests/cockpit_cabin_hull_render.py --build build/macos`: production helpers
  through the real GL executor. Option off shows the hole; the two-pass order
  fills it, keeps a window open and lets an interior that lies behind the hull
  win; a naive single pass after the interior covers that interior.
- Offline (private data, not committed): ray casts from an estimated driver eye
  moved back 0 / 0.3 / 0.6 units, 23 exteriors against their a5 interiors. With
  glass see-through, every ray that misses the interior either crosses a
  window or hits the hull; none reach the world through a hole.

## Not verified

Native Metal look. The eye positions of the offline check are estimates (the
steering wheel node plus a fixed offset). The tint and its ambient scaling are
first guesses. Linux/macOS GL is not Metal acceptance.
