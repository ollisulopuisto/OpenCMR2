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
  the shipped exteriors every such triangle outside the window/lamp/wheel nodes uses
  a window texture, so side and rear quarter glass stay see-through.
- No node 6 faces without flag 0x8000: the low-poly seats and headliner built
  to be seen through the windows from outside. They would sit right in front of
  a pulled-back eye.
- Flat dark grey, scaled by the scene ambient (no glowing roof on dark stages)
  and darker at grazing angles so the planes read apart. Untextured.

## Why two passes

The interior must win wherever it exists, and depth cannot decide that: on
some cars (offline ray cast) the exterior roof sits nearer the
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
  moved back 0 / 0.3 / 0.6 units, every exterior against its interior. With
  glass see-through, every ray that misses the interior either crosses a
  window or hits the hull; none reach the world through a hole.

## Not verified

Native Metal look. The eye positions of the offline check are estimates (the
steering wheel node plus a fixed offset). The tint and its ambient scaling are
first guesses. Linux/macOS GL is not Metal acceptance.

# Complete cockpit interior (video.cockpit_full_interior, 2026-12-23)

Every cockpit model has a door, a windscreen pillar and a roof rail on the driver's side only, and all
of them stop close behind the steering wheel. The hull above only put flat grey body panels there.
`--cockpit-full-interior 1` (default 0) makes the missing parts from the interior itself
(game/CabinInterior.h), for every car, left- and right-hand drive:

- Driver-side trim is mirrored to the passenger side wherever that side has no surface within 6 cm.
- Open rear edges of the doors, roof rail, roof and floor go on 1.6 units behind the wheel. Above the
  window sill only near-level edges do, so side windows stay open. The roof steps up 0.12 first, or
  the near plane cuts it open under cameras that sit close below it (Puma).
- Wipers, glass, the see-through sun strip, needles, the wheel and the driver's arms are never copied.
- Same textures, normals and lighting mode as the original. Lettering on a mirrored part is reversed.

It draws after the interior and before the hull's depth pass, only in the car's own cockpit view. Use it
together with the hull, which fills the thin gaps left between roof, rail and dashboard. The model files,
collision and gameplay are untouched.

Tests: `tests/cockpit_full_interior.cpp` (made-up cabin: left/right-hand drive, open windows, an existing
door is not doubled, bad input) and `tests/cockpit_full_interior_wiring.py`.

Side window glass (node 0x19) is mirrored and continued rearward too, blended and without depth writes.
