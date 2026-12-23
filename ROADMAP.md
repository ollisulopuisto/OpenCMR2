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

1. **Finland1 remaining 2D vegetation.** Every fin01 strip is a hashed
   `tresh*` forest/brush strip (786 parts, 2,432 quads; the trees and
   shrubs in temp.obj convert with `--tree-coverage all`). With
   `--strip-hedge 1` (in `--all-mods`) 2,431 of the 2,432 quads now get the
   owner-picked hedge body: far and side-on strips use the every-card side
   test (`BrushRelief::AwayFromRoadClear`); one quad with a road close by
   on both sides stays as relief. Native Metal appearance and before/after
   FPS remain unverified (fin01 has no demo replay).
2. **Greece1 roadside bushes.** gre01 has 38 hashed brush walls plus about
   700 unhashed `bsh_sh1*`/`tre_s1_*` strip parts (1,846 quads) that no path
   touched. `--brush-volume 1` (in `--all-mods`) extrudes 17 of the 38
   walls (single-quad parts; 4 more with the every-card side test); the 21
   multi-quad walls and every unhashed strip get the generic body with
   `--generic-strips 1` (default off). Offline 1,922 of 1,933 gre01 strip
   quads get a body with both flags. Natively the generic body is active on
   gre01 (log), but the look is unverified: there is no demo replay.
3. **Remaining stages.** Single trees, bushes and spectator atlases for
   Greece, Sweden, Italy, Australia, Kenya and the UK are hash-pinned (PRs
   #425, #426, #428, #429, #430 and #432). Japan and the
   Challenge stages reuse those cards byte for byte. Trees convert with
   `--tree-coverage all`. Spectators stay 2D with the existing sway.
   Multi-tree atlases are split per billboard (#460, #466). Forest strips
   and hedge rows get a body behind the card with `--generic-strips 1`
   (#454, default off). Offline, 92-100% of every country's strip and
   hedge quads now get one (README, "Forest strips and hedge rows on every
   other stage", `strip_inventory.py`), including the UK stages uk01-uk11,
   trapezoid and low hedge cards, and far or side-on cards. Still flat:
   cards with a road close on both sides (mostly French hairpins), folded
   cards, UK hedge tops and the palace cards. Native look of the
   wider coverage is checked on Sweden 3:0 and Kenya 5:2 only. Free row
   ends are closed with foliage and every body stands on the ground behind
   its card (game/StripSite.h; also `--strip-hedge` and `--brush-volume`).
   FPS on a quiet M2 (Sweden 3:0, two runs each): 97 without strips, 94
   with them, the same before and after that change; no difference on
   Kenya 5:2.
4. **Tree look fixes.** With `--tree-coverage all`, dense crowns are now
   silhouette volumes, not smoothed shells
   (tools/scenery-patch/README.md, "Silhouette volume trees"). A front card
   plane plus masked card clumps in depth replace the shell. The class
   (conifer, columnar, umbrella, open, round, radial) comes from the card's
   alpha. The volume is never wider than the card from the front, and the
   texture is upscaled with the integer filter. Software contact sheets
   only. Multi-tree atlas cards are split into their trees, and each
   billboard gets the tree its UV rectangle shows (README, "Multi-tree atlas
   cards"). Sweden `tre_sd2a/2c` two-card billboards (crown card on a trunk
   card) draw as one tree, and a billboard showing a whole atlas card draws
   all its trees. Still open: native look and FPS, and sparse cards, which
   stay crossed planes.

## Conversion first, rendering optimization later

Convert all remaining 2D scenery assets before a dedicated 3D rendering
optimization pass (owner decision, 2026-11-20). Record before/after FPS and
geometry cost as conversions land, but do not delay conversion for tuning.
Keep spectators 2D as specified below.

## Track geometry

- Road corner rounding on all tracks: `--roads round` (in `--asset-upgrades`
  and `--all-mods`) rounds the road outline of every stage's own render
  model at load, visual only (game/RoadRounding.h). Offline check over the
  local install: all 188 hi/lo render models (every country including the
  UK stages uk01-uk11 and every challenge stage including cha08 `uki-ch`)
  are rounded and pass every geometry check. Native look and frame time are
  unverified.
- Earlier per-stage packs stay available: `--roads finland1` (Finland1,
  visual only) and `--roads curved` (France1 Ballon, paired contact). PR184
  and PR188 to PR189 were Finland1/Greece1 texture work, not road geometry;
  Greece1 had no curved roads before `round`.
- Shoulder, verge and grass edges next to the road (texture boundaries up
  to three triangle rings out) and road texture breaks inside the road are
  rounded too, with per-corner variation and a gentle wobble
  (`--road-round-variation`, default 60). Split faces are re-cut as
  polygons or face-pair strips; the cut surface stays within 4.5 cm of the
  original. Native look unverified.
- Longitudinal rows inside one road texture (centre and rut lines) bend
  with the outline too; tile seams across the road and verge stay put, and
  only longitudinal edges wobble.
- The visible road is never wider than the real (collision) road: outside
  corners are cut inward, inside curves and the wobble only eat into the
  road (at most 0.5 m and 8% of the road width per side, up to 1 m and 12%
  on hairpin outsides, plus up to 5 cm of wobble at the default variation).
  The strip that is given up is drawn as verge on the road's own surface, so
  steep banks no longer keep corners sharp. Zero overshoot on all 188 models.
  Checked natively on France only. Junction corners over 60 degrees stay.
- Rounded crests and dips behind `--road-crest-rounding 1` (default off):
  drawing only, at most 10 cm off the original height, with cars, marks,
  shadows, scenery and pack-built strip bodies drawn to fit. Next: a native
  drive over real jumps, and FPS, before it can go into a preset.
- Corners at a mesh's open edge cannot move.

## Spectators

- More animation for the 2D crowd: heads tracking the car, hands up and
  jumping on fast passes. 2D people stay 2D; volume is for vegetation only.
- First pass behind `--spectator-react 1` (`video.spectator_react`, default
  off): in-plane card motion only. Heads lean toward the nearest car, and on
  fast close passes the upper card reaches up, arms wave and people hop.
- Raised arms: cheering placements (a per-placement threshold) hold a
  raised-arm frame. Five reviewed authored-forearm atlases (`spc_ma07`,
  `spe_07`, `spe_10`, `spc_mn1a`, `spc_mn9a`, high and low) get a prepared
  raised frame that replaces the upper-body reach. The other authored
  atlases hold their peak forearm pose and keep the reach. The 12-frame sway
  atlases keep the reach only: they have no authored arm mask, and their
  arms sit in pockets, folded or in sleeves the colour of the jacket.

## How work lands

- One PR per item, binary flag per enhancement, preview or visual tests
  first for anything that changes the look, CI plus review gates before
  merge, and a note per item of what is verified on a native Mac versus only
  in CI.
