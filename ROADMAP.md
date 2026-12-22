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
3. **Remaining stages.** Single trees, bushes and spectator atlases for
   Greece, Sweden, Italy, Australia, Kenya and the UK are hash-pinned (PRs
   #425, #426, #428, #429, #430 and #432). Japan and the
   Challenge stages reuse those cards byte for byte. Trees convert with
   `--tree-coverage all`. Spectators stay 2D with the existing sway. Still
   open: forest strips, hedge rows and multi-tree atlases in every new
   country. Their stage-mesh UV use is unverified, and native appearance
   and FPS are unchecked.
4. **Tree look fixes.** Some converted crowns read too wide and spotted;
   upscale the tree textures alongside.

## Conversion first, rendering optimization later

Convert all remaining 2D scenery assets before a dedicated 3D rendering
optimization pass (owner decision, 2026-11-20). Record before/after FPS and
geometry cost as conversions land, but do not delay conversion for tuning.
Keep spectators 2D as specified below.

## Track geometry

- Curved-geometry rounding on all tracks. Finland1 and Greece1 world
  geometry landed (PR184, PR188 to PR189); the rest of the stages follow the
  same per-stage pass until all track geometry is covered.

## Spectators

- More animation for the 2D crowd: heads tracking the car, hands up and
  jumping on fast passes. 2D people stay 2D; volume is for vegetation only.
- First pass behind `--spectator-react 1` (`video.spectator_react`, default
  off): in-plane card motion only. Heads lean toward the nearest car, and on
  fast close passes the upper card reaches up, arms wave and people hop. No
  new atlas frames, so "hands up" is a reach of the upper body, not drawn
  raised arms. Native Metal look and FPS unverified.

## How work lands

- One PR per item, binary flag per enhancement, preview or visual tests
  first for anything that changes the look, CI plus review gates before
  merge, and a note per item of what is verified on a native Mac versus only
  in CI.
