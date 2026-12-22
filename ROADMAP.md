# OpenCMR2 roadmap

The living list of the visual upgrade program. Ground rules for everything on
this page: never change physics or gameplay, never edit the original game
files (every change is a load-time mod behind its own flag), and every effect
must work on Metal. Look changes go through visual-test previews before they
land.

## Vegetation: everything 3D

Done so far:

- Tree volume shells on converted models: foliage-only UV plus a fixed 3D
  trunk; the swirl seen from below is fixed (#385).
- Bush extrusion, enabled by `--all-mods` (#295).
- Finland shallow joined-strip relief with wind (PR185).
- France1 hedge/treewall relief with wind, original triangle domains
  preserved (PR186).

Next, in order:

1. **Finland1 remaining 2D vegetation.** Hedge rows, brush and forest strips
   still render as flat cards next to the converted trees. Goal: no flat
   cards left in Finland1. Owner selected hedge extrusion for the forest
   strips on 2026-11-20. First pass adds a route-safe body; ambiguous or
   distant strips still keep the old relief, so this item is not complete.
   Native Metal appearance and before/after FPS remain unverified.
2. **Greece1 roadside bushes.** Extrude the razor-thin 2D bushes away from
   the road: the road-facing edge stays fixed so driving room and collision
   are unchanged. The Greece data (Game/Tracks/Greece/gre01hi.bfl etc.) is in
   the local game install, so this is not blocked.
3. **Remaining stages.** Continue the tree/bush conversion (Sweden is in
   progress), then the rest of the tracks.
4. **Tree look fixes.** Some converted crowns read too wide and spotted;
   upscale the tree textures alongside.

## Conversion first, rendering optimization later

Convert all remaining 2D scenery assets before a dedicated 3D rendering
optimization pass (owner decision, 2026-11-20). Record before/after FPS and
geometry cost as conversions land, but do not delay conversion for tuning.
Keep spectators 2D as specified below.

## Track geometry

- Road corner rounding on all tracks: `--roads round` (in `--asset-upgrades`
  and `--all-mods`) rounds the road outline of every stage's own render
  model at load, visual only (game/RoadRounding.h). Offline check over the
  local install: 164 of 166 hi/lo render models rounded and pass every
  geometry check; the UK challenge stage (cha08, `uki-ch`) has no road
  texture pattern yet and stays original. Native look and frame time are
  unverified.
- Earlier per-stage packs stay available: `--roads finland1` (Finland1,
  visual only) and `--roads curved` (France1 Ballon, paired contact). PR184
  and PR188 to PR189 were Finland1/Greece1 texture work, not road geometry;
  Greece1 had no curved roads before `round`.
- Next: road surface interior and verge outer edges are still straight
  between the original cross-section rows (only the road/ground outline is
  curved), and crests keep their original vertical facets.

## Spectators

- More animation for the 2D crowd: heads tracking the car, hands up and
  jumping on fast passes. 2D people stay 2D; volume is for vegetation only.

## How work lands

- One PR per item, binary flag per enhancement, preview or visual tests
  first for anything that changes the look, CI plus review gates before
  merge, and a note per item of what is verified on a native Mac versus only
  in CI.
