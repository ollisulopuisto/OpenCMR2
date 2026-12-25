# Changelog

All notable changes to OpenCMR2 are documented here.

## [Unreleased]

- iPad, iPhone and Android: the 3D trees, animated crowds and better textures prepared on a computer can be used there. `--export-packs DIR` writes them as one folder, `Packs`; copy it beside `Data` in Files > OpenCMR2, or import it under Effects on Android. Options > Graphics > Screen > Prepared Packs turns it off. See docs/PREPARED-PACKS.md.
- **Look change with the OpenGL renderer:** the sun shadows are drawn (`video.shadows`, on by default). The setting did nothing there. The default renderer (Metal, Vulkan, Direct3D 12) had them all along.
- OpenGL renderer: the radial speed lines follow their own setting (`video.speed_lines`, "Radial speed lines" in F10, default off). They were drawn at speed whatever it said. The default renderer (Metal, Vulkan, Direct3D 12) was right already.
- **Look change** with `--generic-strips` (default on macOS and Windows): rows of trees and hedges no longer end in a straight vertical edge against the sky. Ragged foliage from the row's own texture closes free ends and the posts where a row bends out of sight. Drawing only.
- **Look change on macOS and Windows:** rounded road corners (`--roads round`; `--roads original` turns it off), rounded road crests, the complete cockpit, 3D hedges and strips in every country (with prepared textures), reacting spectators and particles lit by car lights are on by default. Each option with `0` turns one off. Other platforms are unchanged.
- Fog: a car far to the side of the view no longer throws its headlight glow into the middle of the picture (its position overflowed).
- **Look change on macOS and Windows:** rounded road crests, the complete cockpit, 3D hedges and strips in every country (with prepared textures), reacting spectators and particles lit by car lights are on by default. Each option with `0` turns one off. Other platforms are unchanged.
- Cockpit view renders faster with the same picture (Kenya, M2: about 13 -> 9 ms per frame before scaling and present). Other views gain a little too. No new options; see HANDOFF.md.
- iPhone/iPad touch driving: gradual steering, throttle and brake with a small dead zone (was all or nothing), a circle that follows the thumb, and pause, camera and (manual gearbox) gear buttons. Held swipes keep moving sliders; swipes may end in the black bars. The driving circles are now really drawn (they never were), a tap skips movies on dense displays, and two-finger back closes the pause menu. Tried in the iPad simulator, not on a device.
- **Look change:** cockpit windscreen dirt is now small splashes over a thin film, left where the car's own wipers do not reach (`--windshield-dirt-fine 0` = old blobs).
- Windscreen dirt and cracks are drawn on the cockpit's own windscreen: nothing above the upper rim, no diagonal edge.
- `--cockpit-full-interior`: side window glass continues rearward and is mirrored to the passenger side.
- Fixed holes and stray ground on 19 stages with `--road-crest-rounding 1`: the shared vertex buffers now grow when a stage needs more than the original 100.
- Stage tour capture: `--capture-tour N` with `--attract-capture DIR --capture-stage C:S` saves N pictures spread along the route of any stage, from just above the road, and quits. No replay needed; diagnostics only, off by default. See docs/ATTRACT-CAPTURE.md.
- Complete cockpit interior: `--cockpit-full-interior 1` (`video.cockpit_full_interior`, default 0) adds the passenger door, windscreen pillar and roof edge that every cockpit model lacks, and continues doors, roof and floor rearward, from the interior's own parts. Every car. See docs/cockpit-cabin-hull.md.
- Cockpit cabin hull: `--cockpit-cabin-hull 1` (`video.cockpit_cabin_hull`, default 0) fills the cockpit model's open roof, pillar, rear door and floor edges, seen when the speed FOV widens or the eye moves back, with the car's own body seen from inside. Dark tinted, windows stay open, every car. Native look unverified. See docs/cockpit-cabin-hull.md.
- Experimental Finland forest-row replacement: opt-in private five-tree trunk/crown packs for two reviewed strip sources, with exact source/geometry gates, away-from-route fitting and behavioural tests. Hand reconstruction, not automatic segmentation; native appearance, FPS and collision fit are unverified. See docs/FINLAND1-TREE-ROWS.md.
- Rounded road crests and dips: `--road-crest-rounding 1` (`video.road_crest_rounding`, default 0, in no preset) draws the road's sharp height corners as curves, at most 10 cm off the original height. Drawing only: collision, physics, AI and replays are unchanged, and cars, tyre marks, shadows, dust and scenery (3D strip bodies too) are drawn to fit. Jumps and FPS not checked natively.
### Changed
- **`--roads round` look change (default in `--asset-upgrades` and `--all-mods`):** the outside of bends
  and hairpins is really round now, also beside steep verges: corners over 10 degrees drop from 15,299 to
  2,914 over all stages. Hairpin outsides give up at most 1 m or 12% of the road width. The dirt roads of
  uk01, uk04, uk06, uk08 and ken03, which were skipped before, are rounded too. Still never wider than
  the real road; grip and collision unchanged. Checked natively on France only.
- Converted 3D trees with `--tree-match-lighting 1` (the default) no longer cost extra GPU time:
  the card colour stage takes a direct path in the fragment shader (same values as the general
  path; GL pixel harness byte-identical). Native Sweden 3:0 demo: main scene GPU with the option
  on was ~18% above off, now within ~1%.
- Car reflections cost less, with the same picture: the six reflection faces compute the
  scenery-pack relief (FixedStrip, Greece1 brush walls) once per frame instead of six times,
  and skip draws that lie wholly outside the face (most of them: each face is a 90 degree view,
  but every face drew every nearby sector). Native France 2:0 demo: reflection CPU about
  2.6 -> 1.3 ms per frame, reflection GPU about -35% (Sweden 3:0: -43%), geometry upload about -30%.
  `video.reflection_cull = 0` draws everything as before. New opt-in
  `video.reflection_faces_per_frame = 1..6` (default 6, as the original) redraws only that many
  faces per frame in turn (reflections lag; 2 faces: reflection GPU about -75% vs before).
  `video.gpu_pass_log = 1` also logs the reflection cost per face, per-frame bind counts and
  scenery counts at each attract capture.
- **`--roads round` look change (default in `--asset-upgrades` and `--all-mods`):** the drawn road is
  never wider than the real one. The outside of bends is cut inside the original corners instead of
  bulging past them (up to 1.26 m of road drawn over grass before, 0 now), and wobble only eats into
  the road. The road can look up to about 0.55 m narrower per side (mean 7 cm). Grip and collision are
  unchanged. Checked natively on France only.
- **All-mods look change on fin01 and gre01:** `--strip-hedge 1` (Finland1) and `--brush-volume 1`
  (Greece1 brush walls), both in `--all-mods`, now also extrude far and side-on cards with the
  every-card side test (never nearer any road point). fin01: 2,431 of 2,432 strip quads get the
  hedge body (was 2,209); gre01: 17 of the 38 hashed walls (was 13). `--generic-strips 1`
  (default off) now also covers gre01: its 21 multi-quad brush walls and ~700 unhashed
  `bsh_sh1`/`tre_s1` strip parts, which no path touched. Native look and FPS not checked.
- **All-mods look change on fin01 and gre01, and with `--generic-strips 1`:** 3D hedges and forest strips
  no longer end in open slices or black slabs, and no longer hang in the air. Where a row really ends, its
  own foliage is carried round to the back; cards that share a post turn together there; every layer goes
  down to the ground behind the card. Offline over all 94 stages: 23,919 open ends of solid rows closed,
  cards floating more than 10 cm 22,583 -> 110. The side towards the road, collision and physics are
  unchanged. The body is also drawn after its card, from a kept vertex buffer, and not in car reflections,
  to cost less (FPS not measured yet). Checked natively on Sweden and Kenya only.
- `--generic-strips 1` (default off, not in `--all-mods`) now gives a body to almost every
  forest strip and hedge row, not about half: the UK stages uk01-uk11 (missed before), Finland
  fin02-10 `tresbg/tresfg` forest strips and `bsht1` brush rows, trapezoid cards whose bottom
  follows the ground, hedges about 1 unit tall, and cards far from the road or side-on to it
  (the body never comes nearer any road point). Offline 92-100% of the strip quads per country
  (was 22-65%, UK 0%). Visual only; native look and FPS not checked.
- `video.gpu_pass_log = 1` now names every Metal encoder of a frame (copy/blit passes, render
  passes, SDL blits, MetalFX) per command buffer with Metal System Trace's shared ordinals
  (B0, R1, ...), and logs after 600 and 3000 *race* frames (uncapped, the old frame count passed
  6000 before the race started, so only menu frames were ever logged). Every encoder and command
  buffer also gets a Metal label for xctrace. Diagnostics only; no rendering change. Race-frame
  log and labels in xctrace not checked natively.
- `--roads round`: the road surface's own longitudinal rows (centre/rut lines inside one road
  texture) now bend with the rounded edges, and the wobble only runs along the road, not across
  verge or road tile seams. Native look not checked.
- `--roads round` now also rounds the shoulder, verge and grass edges next to the road and the
  breaks between road textures, not just the road/ground edge. Each corner is a little
  different, with a gentle wobble and a worn inside verge on tight bends. `--road-round-variation 0..100`
  (`video.road_round_variation`, default 60; 0 = the same smooth curve everywhere). Faces are
  re-cut as polygons or two-face strips (fewer slivers), and the new surface stays within
  4.5 cm of the original (the previous version could lift or sink it by up to 3 m or 0.5 m
  on steep banks). Collision, AI route and physics are untouched. Offline: 188/188 hi/lo stage
  models pass, about 2.5x the stage triangles, 0.3 s at load. Native look and frame time not checked.
### Fixed
- `--roads round` now covers the UK: the eleven UK stages (uk01-uk11) and the UK challenge
  stage cha08 had no road texture pattern and stayed angular. Offline check: 188/188 hi/lo
  stage models rounded and pass the geometry checks. Native look not checked.
- Rear lamps: they fed the fog glow/beam, air motes, snow glints and particle light at the
  full headlight strength, a red wash behind the car. New `--tail-light-amount 0..200`
  (`video.tail_light_amount`, tuning panel row, default 40; 100 = old strength, 0 = off).
  The original lamp glow sprite is unchanged. Native look not measured.
- Fog beams no longer shine through the holes beside thin (2 px) foliage: the occluder
  check behind `video.fog_lights` now samples every 2 px out to 12 px instead of at
  4/8/12 px, and only for pixels inside a lit beam. Native Metal look and cost not measured.
- Windshield wipers: the clean zone now follows each car's real wiper blades (pivot, blade length and
  arc of the cockpit wiper nodes, projected onto the glass every frame) instead of a fixed-pivot
  approximation that left the glass between the pivots dirty. `--wiper-geometry 0|1` (default 1,
  `video.windscreen_wiper_geometry`; 0 or an unresolvable car keeps the old approximation). Native look not checked.
- Brake glow: the disc quad now sits inboard of the wheel face (a quarter of the wheel radius
  along the axle), so the depth test lets spokes and hubcap hide it and it glows only through
  the gaps instead of being painted over the hubcap. `--brake-glow-inset 0..400` (default 100,
  0 = old position), `video.brake_glow_inset`. Native look not measured.
### Added
- Particles lit by car lights: rain streaks and splashes (original pool and the
  precipitation sidecar, plus the port rain overlay), dust plumes (fallback sheets and the
  GPU volume), wheel spray/splash and tyre chips now brighten inside head and rear light
  beams, tinted per lamp, from the same light field fog, snow glints and air motes use.
  Drops and fine dust scatter mostly forward (brightest looking into a beam), chips evenly.
  `--particle-light 0|1` (default 0; on in `--test-preset atmosphere`),
  `video.particle_light`, Atmosphere menu and F10 rows. Colour only at draw time: no
  physics, replay or frame-rate effect. Native Metal look not verified.
- Opt-in dynamic chase-camera shake: `--camera-shake-style dynamic` (per launch; INI `video.camera_shake_dynamic`, default 0 = unchanged classic jitter). Near-still on smooth ground, a light mostly vertical tremor that grows with road roughness and speed, and one short damped kick on a hit or hard landing. Camera position only (no roll, FOV, blur or HUD), regular chase camera only, scaled by the existing Camera shake %. Unit-tested; native Finland 1 feel not yet compared.
- Dirt cone / rooster tail: spinning wheels on dirt and gravel throw extra chips in a
  cone (back, lifted with speed, fanned sideways) so a fast corner shows a plume, not
  just flat scattered clods. `--dirt-cone 0..300` (default 100, 0 off), `video.dirt_cone`,
  tuning panel row. Visual only. Launch speeds are untuned on the Mac; adjust with the
  option first.
- Tail lights no longer cast a headlight-style beam in the fog pass: each rear lamp now
  lights a short run (6 units, dimmer) splayed outward and tilted to the ground, so the
  two lamps make a wide glow close behind the car. `--tail-light-beam 0..300` (default
  100, 0 restores the old beam), `video.tail_light_beam`, tuning panel row. Lens flare
  for tail lamps seen from behind is not part of this change.
- Shadow edges: the shadow-map filter is now a 12-tap rotated disk instead of a
  5-tap cross. Radius is 0.5 texel plus the Shadow softness setting (0% = 0.5 texel, the
  25% default = 1.5 texels, 100% = 4.5), so lowering softness sharpens the edge. The hard stair-stepped shadow border on the car
  body and rear window softens into fine noise. Native look not measured.
- Finland1 forest strips gain a route-aware hedge body: a back card, stepped
  contour cap and closed ends, extruded away from the road. Opt-in through all-mods or `--strip-hedge 1`, with
  verified uprez textures; `--strip-hedge 0` keeps the previous shallow relief.
  Source data and collision are unchanged. Native look and FPS not measured.
- Cockpit view: the car's exterior window glass no longer writes depth while a
  cockpit camera is active (`video.cockpit_glass_fog`, default on). The glass
  distance used to fill the depth buffer across the whole windscreen, so the
  fog pass saw "glass" instead of the world (no fog in cockpit) and the
  depth-tested windscreen crack pane was occluded by the very glass it
  reproduces (cracks submitted but invisible). Chase and other views are
  unchanged; a one-time log line per window mesh confirms engagement.
  Native verification pending.
- Scenery patcher: hash-pinned source index for the 45 Greece `tre_*` cards
  (grehit/grelot), converted only with `--all-trees`; cliff cards are pinned but
  never converted. No assets bundled; native look unverified.
- F10 diagnostics panel: a Windshield row (dirt/wiper/crack options, glass lookup
  result and state, dirt total, overlay draws vs calls and last skip reason), so a
  screenshot shows why cockpit dirt or cracks are not drawn. Counters only.
### Fixed
- Cockpit crack/side panes now follow each exterior triangle's live damage
  material rather than forcing a damaged texture from cached view state, and
  reset inherited reflection UV/material state before drawing. Different side
  groups still draw independently. Removes alternating per-group log spam.
  Synthetic GL/capture regressions pass; native Mac replay/uprez look unverified.
### Changed
- Fog amount defaults to 20 across runtime, renderer fallbacks and both tuning menus. Saved values and explicit flags still win; the optional atmosphere test preset remains 65. No settings are overwritten.
- Motion blur is retired: it now defaults to off at every layer (startup
  restore, graphics menu, F10 status readout), joining the tuned defaults,
  F10 panel row and test presets that were already off. Only an explicit
  `--effect motion_blur=on` or a saved `video.motion_blur=1` still enables
  it; the code path is unchanged. Owner decision 2026-11-18.
- The "What's new" changelog no longer pops up over the main menu (its OK
  row could sit on top of the menu behind it). It opens from a "What's
  new..." row at the bottom of the main Options menu instead.
### Performance
- Tree wind (sway and rustle) now fades out with distance and is skipped
  entirely beyond a radius (video.tree_wind_radius, default 150 world units,
  0 = unlimited). Dense forest views keep full near-tree motion while the
  far treeline stops paying per-vertex wind math every frame.
### Fixed
- Scenery patcher: `--all-trees` no longer aborts the whole asset pack with "No opaque stem data" (Greece `tre_40`, `tre_bs1`) when a card has no opaque stem texels. Those cards get a crown with no invented stem, and a card whose canopy reaches the last image row no longer reads past the image. Native look unverified.
- Replay chase camera orbit (arrow keys) no longer dies for the rest of the
  session after the F10 tuning panel is used once: the input-capture gate now
  follows the OPEN adjust panel instead of the sticky "engaged" preview flag.
- Fog lights whose lamps sit at/behind the near plane (bonnet and bumper
  cameras) are no longer dropped: the wedge anchors at the near-plane
  crossing and the beam lights the fog ahead again.
- The fog light depth gate now uses a raw depth-buffer reference computed
  from the game's own projection, so the lamp glow stays off the dashboard
  in cockpit view on both renderers (the gate previously ran only on
  SDL_GPU and only when the projection vote was unambiguous).
- Fog light beams crossing the near plane (rear lamps in chase view,
  headlights in R look-back) no longer draw as a streak toward the
  upper-left corner; the beam wedge is clipped at the near plane and keeps
  its true direction. Beam appearance and intensity are unchanged.

- Fog light beams no longer jump direction frame to frame in replays:
  the wedge now follows the beam's transverse view direction (continuous
  across near-plane crossings) with its length bounded by the foreshortened
  beam, so near-axial beams read as a glow at the lamp instead of a cone
  flipping across the sky. The lamp glow bubble anchors a few units forward
  along the beam - it floats in the lit air in front of the car, and the
  bonnet/dash occlude it via the depth gate instead of being painted over.

- Greece1 roadside brush walls (the flat bsh_sh1 cards near checkpoints)
  get optional draw-time depth (video.brush_relief, default 100): the flat
  quad gains interior alpha relief plus a taller, darkened back layer from
  the same verified cutout sheet, so the straight card silhouette breaks and
  the wall has parallax. Exact-source gated (verified gre01 part identity +
  cutout); originals, contact and collision are untouched. Note: alpha-driven
  displacement is an artistic heuristic (cutout coverage, not recovered
  geometry); the back layer is derived, not original, artwork.

### Added
- Windscreen dirt and wipers (cockpit view): dirt spatter from driving
  builds up on the actual glass area instead of the old flat fullscreen
  tint, rain wets it, and the 3D wiper blades now clear the dirt along
  their real sweep, smearing it to the edge of the arc while wet. The old
  white 2D wiper bar overlay is gone - the animated 3D blades are the
  wipers. Dirt only decays slowly in dry weather, matching the parked
  blades.

- **Precipitation density dial** (`video.weather_particle_amount`, 0..300,
  default 200): rain and snow draw up to 3x the original particle count via a
  port-owned sidecar pool simulated and drawn through the same wrap/streak/
  splash/sway/glint paths. The original 400-slot array, weather records and
  replay rand stream are untouched; 0 hides precipitation (draw skip only),
  100 is exactly the original behaviour. Density scales uniformly across the
  wrap volume (no clustering toward the car).

### Fixes

- **Launch crash on the main menu** (native SIGSEGV, `EXC_BAD_ACCESS` at
  0x8 in `FrontendAnimation_EvaluatePathSpline`, stack from the
  2026-11-01-000237 .ips): the boot render state can draw the
  freshly-entered main menu before its first update ran, and the letter/dot
  animation dereferenced the still-NULL menu path. The menu enter now
  guarantees a path (shared `FrontendMenuPath_Ensure` inline, exercised by
  `tests/frontend_menu_path.cpp`); the update's own branches stay the sole
  writers afterwards, so morphs and the cheat path are unchanged.

- **Native macOS build**: `frontend_whatsnew_runtime_test` used the GNU-only
  `-Wl,--allow-multiple-definition`, which Apple ld rejects, breaking the
  default test build. The interposition isolation test is now behind the
  same GNU/Linux gate as the --wrap isolation tests (substitute-glyph
  evidence harness; no game change).
### Scenery

- **Greece 1 bush/tree sheet relief** (opt-in, `--textures uprez`): the Greek
  stage's flat bush and small-tree cards (bsh_sh1*/tre_s1_*) get the same
  visual-only per-quad relief as the Finland1/France1 forest strips. New
  exact-source 2x cutouts come from the owned grehit/grelot archives through
  the existing deterministic pipeline (12 verified recipes); 51 strip-part
  identities come from the owned gre01hi/gre01lo stage models via the new
  tools/scenery-patch/strip_sources.py extractor (validated to reproduce all
  58 existing Finland1 tresh hashes byte-for-byte). Originals, collision and
  placement untouched; native appearance/performance unverified.

### Camera

- **Wider drone tuning rails** (defaults unchanged): distance 10-300% (was
  50-150), height 25-400% (was 50-150), lateral follow 10-400% (was
  25-200), accel/brake spring 1-400% (was 5-200), speed height drop 0-500%
  (was 0-200). Native tuning screenshots showed distance, height, spring
  and drop pinned at the old rails. Menu rows and runtime clamps move
  together (tests/drone_range_wiring.py).
ed guard:
  chip budget caps live chips at 60% of the pool, the plume keeps a 64-slot
  reserve, and air/speed motes stay evict-first, so the original effects
  keep their space at the defaults. Emission stays on the fixed 25 Hz
  effects step (frame-rate independent, pinned by executable simulation in
  tests/wheel_particle_emission.cpp). Rendered-pixel evidence in
  tests/dust_plume_render.cpp: denser cloud covers more screen and lifts it
  further, dirt tint stays warm, snow stays bright; sampled draw cost is
  printed by the harness (sandbox software GL, relative only - native perf
  unverified). Remaining emitters (air/speed motes, snow glints, weather
  rain/snow, exhaust, wheel splash/spray, skid smoke) keep their original
  amounts. What's New revision 5 (stacks after #222's revision 4).

### Effects

- **Overdrivable tyre debris and dust/snow plume amounts**: the tyre debris
  dial (`--tire-debris`, tuning panel, `[video] tire_debris`) now runs
  0..2000% with a new 800% default (8 chips per wheel per effects step -
  twice the old 400% ceiling), and a new `video.dust_plume_amount` dial
  (tuning panel, `[video] dust_plume_amount`, 0..300%, default 200%)
  scales the rooster-tail emission rate and live cloud cap (96 -> 192 at
  200%). Particle pool 400 -> 1200 (~+86 KiB Win32) with a composed guard:
  chip budget caps live chips at 60% of the pool, the plume keeps a 64-slot
  reserve, and air/speed motes stay evict-first, so the original effects
  keep their space at the defaults. Emission stays on the fixed 25 Hz
  effects step (frame-rate independent, pinned by executable simulation in
  tests/wheel_particle_emission.cpp). Rendered-pixel evidence in
  tests/dust_plume_render.cpp: denser cloud covers more screen and lifts it
  further, dirt tint stays warm, snow stays bright; sampled draw cost is
  printed by the harness (sandbox software GL, relative only - native perf
  unverified). Remaining emitters (air/speed motes, snow glints, weather
  rain/snow, exhaust, wheel splash/spray, skid smoke) keep their original
  amounts. What's New revision 5 (stacks after #222's revision 4).

### Effects

- **Overdrivable wheel spray and exhaust smoke amounts**: `video.spray_amount`
  (0..300%, default 200%) scales the per-wheel spray emission interval
  (interval halved at 200%, never below one step, 0 disables spray), and
  `video.exhaust_smoke_amount` (0..300%, default 200%) repeats the exhaust
  smoke puff per step (1 -> 2 at 200%, capped at 3, 0 disables). Both stay
  on the fixed 25 Hz effects step (frame-rate independent) and inside the
  existing bounded particle pool - no pool growth. Backfire sparks, splash
  particles, skid smoke, weather precipitation (an original fixed 400-slot
  array), air/speed motes and snow glints are unchanged. What's New
  revision 6.

### Effects

- **Particle overdo round 3**: `video.splash_amount` (0..300%, default 200%)
  repeats the wheel splash spawn per wheel-step on standing water;
  `video.backfire_amount` (0..300%, default 200%) repeats the backfire
  spark per step. Existing dials move to overdone defaults per the user's
  overdo-first instruction: air motes amount 100 -> 200 and snow glints
  100 -> 200 (both previously native-tuned to 100; tone down in the
  tuning panel or the Atmosphere menu). All emission stays on the fixed
  25 Hz effects step inside the existing bounded pool. Weather
  precipitation remains original (sidecar pool under investigation).
  What's New revision 7.

### Interface

- **Atmosphere menu directly under Graphics options**: the fog/air
  motes/snow glint rows move up from Advanced graphics > Effect amounts, so
  the fog layer is one click from Graphics options. What's New revision 3
  notes the move. The move exposed a draw bug - the new row's value fell
  into the Graphics options draw switch's default case and rendered with no
  label; `FrontendMenu_DrawGraphicsOptions` now draws it (case 0x10, same
  idiom as the advanced page's case 0x30). Evidence: new
  `tests/graphics_menu_render.cpp` drives the real Graphics options
  build/draw and the real Atmosphere submenu draw through the shared menu
  machine, asserting labels and on-frame bounds and dumping pixel frames
  plus drawn-line dumps (substitute glyphs/fonts - layout, labels and
  wiring proof, not native fonts or native pixels).

### Fixes

- **Broken lamps stop emitting light (both sides)**: the shared type-8 car
  light channel was never damage-gated, so its lamps kept glowing - and
  lighting the fog - with every lamp glass broken. The channel now goes
  dark when both sides' lamp glass is broken. Single-side behaviour is
  unchanged (the channel carries one shared level; per-side gating could
  extinguish an intact lamp), and the original per-side head/brake/reverse
  gating is preserved. Rear lamp glass has no break state in the damage
  model, so brake-light gating remains the original channel behaviour.

### Atmosphere

- **Fog light beams + cockpit fog fixes** (`video.fog_lights`, new
  `video.cockpit_glass_fog` default on): the fog-pass car-light response is
  now a directional wedge from each lamp along its projected beam direction
  (brightest at the lamps, decaying along the beam, with a small halo for
  foreshortened lamps) instead of a radial glow parked at the horizon. A 30%
  floor decouples the beam from the local fog factor, so the near road and
  the cockpit windscreen region show beams; a soft shoulder plus a headroom
  term keep an already bright horizon from clipping to white. The producer
  no longer drops lamps whose source projects off-screen when their beam
  still crosses the frame (cockpit view: your own headlights), keeping the
  behind-camera drop. Interior (cockpit) model meshes draw their
  semi-transparent parts without depth writes (`MESH_FLAG_GLASS_NO_ZWRITE`,
  per-part alpha scan; opaque interior parts unchanged), so the world depth
  behind windscreen glass survives for the fog pass (Atmosphere
  menu row included here so the control never ships without its
  implementation). The wedge is a
  screen-space approximation of lit air, not volumetric road illumination.
  Pure maths in render/fog_math.h, one fog.frag for both renderers;
  pixel-verified on the GL executor harness (beam direction/decay/floor,
  headroom vs bright scenes, no clip at mid-beam, review frames).

### Atmosphere (earlier)

- **Fog responds to car lights** (`video.fog_lights`, 0-200%, default 100):
  head and rear lights visibly cut the fog - radial in-scatter around each
  projected car light in the fog pass, tinted per light and coupled to the
  local fog density, with a depth gate off the car's own body (SDL_GPU; the
  OpenGL renderer keeps the glow unoccluded). Atmosphere menu row, launch
  flag `--fog-lights`, and the `atmosphere` test preset enable it.

- **Snow glints** (`video.snow_glint`, 0-200%, default 100): snow sparkles in
  the light. Snowbanks throw short-lived glint particles where the half-vector
  between sun and view aligns with a jittered micro-facet of the true ground
  normal (deterministic per ground position, so glints stick to the ground
  and flicker as the view moves), and falling flakes twinkle with their own
  sway phase, strongest looking toward the sun (forward scatter). Car head
  and rear lights boost both from the same light field the fog response uses,
  so flakes and banks brighten inside the beams. Render-only; nothing feeds
  physics or the rand stream. Atmosphere menu row, launch flag
  `--snow-glint`, and the `atmosphere` test preset enable it.

- **Weather and motes respond to light** (`video.snow_glint` / `video.air_motes`):
  the screen-space snowfall overlay (both renderers) twinkles toward the sun
  (forward scatter) and brightens inside projected car light beams, tinted per
  light; the floating air motes do the same in world space - sun forward
  scatter computed per step from the view and the stage sun, beam boosts from
  the shared light field. The `atmosphere` test preset is now the durable
  "accepted atmosphere + effects under test" bundle: fog 100 with full sun
  glow, near clear 60, spatial pockets, clearing toward the finish, fog light
  response, snow glints, 500% air motes and god rays 80. Explicit flags still
  override; the experimental `video.fog_cull` stays opt-in.

- **Snow surface material** (`video.snow_material`, 0-200%, default 0 = off;
  prototype): the snow ground itself responds to light. Visible terrain
  triangles are tagged snow only on collision-mesh evidence (the raw surface
  ids the wheel particles use at the triangle centroid, an on-ground height
  tolerance and an upward face normal), a vertex shared with a non-snow
  triangle is never lifted, and tagged vertices get a sun half-vector glint
  plus a cone boost inside car light beams, recomputed from the saved
  original colours every frame. Launch flag `--snow-material`. Terrain beyond
  the collision corridor gets no response; the per-frame vertex-buffer
  refresh cost is unmeasured, hence off by default.

### Rendering enhancements ("juice")

All changes below are optional and gated behind `[video]` settings in
`opencmr2.ini`, exposed as rows in the Advanced graphics menu, so the original
look stays available.

- **Draw distance** — new `video.draw_distance` setting (25–400% of the stage's
  far plane) scales the far plane in `View_SetPlayerProjection`, easing between
  the route's view distances instead of snapping.
- **Debug HUD** — per-frame draw calls / vertices / indices / triangles counters
  plus FPS on the gameplay overlay, controlled by `video.debug_draw` (also the
  debug flag bit 2).
- **Texture filtering** — anisotropic filtering now defaults to 8x (was off as in
  the original) via `video.anisotropy` (Off/2x/4x/8x/16x), implemented in both
  the SDL GPU (Vulkan/D3D12/Metal) and OpenGL renderers with a runtime
  `Gfx_SetAnisotropy()` setter.
- **Breakable trees** — a hard hit sets `STAGE_OBJECT_BROKEN`; the tree stops
  colliding and is no longer drawn. Controlled by `video.tree_break` (default
  on).
- **Camera effects** — dirt on lens (accumulates on shake, decays), additive lens
  flare at screen centre driven by sun visibility, and handheld camera-operator
  jitter in `ChaseCamera_BuildMatrix`. Gated by `video.camera_effects`.
- **Animated bitmaps** — idle scenery (crowds/trees) cycles through its bitmap
  frames behind the video when `video.animated_scenery` is on (default off).
  `STAGE_OBJECT_ANIMATED` flag bit, per-object frame/timer state cleared on
  stage unload, applied to both immediate and deferred draw paths.
- **Motion blur** — blends each frame into the previous one for motion
  ghosting, controlled by `video.motion_blur` (Off/On; blend strength fixed at
  a modest level). Implemented as a full-screen blend pass in the SDL_GPU
  renderer.
- **Bloom** — bright pixels bleed into their neighbours with a soft glow,
  controlled by `video.bloom` (Off/On). Bright-pass extract, separable Gaussian
  blur and additive composite, all in the SDL_GPU renderer.
- **Particles** — rain or snow falling through the scene, controlled by
  `video.particles` (Off/Rain/Snow). Simulated and rendered entirely in the
  port layer, no game-code changes required.
- **Directional shadows** — a shadow map from a directional sun light darkens
  occluded surfaces, controlled by `video.shadows` (Off/On) with a depth bias.
  Rendered into a 1024x1024 depth texture before the normal pass and sampled
  with PCF in the fixed-function fragment shader (SDL_GPU only).
- **Advanced graphics menu** — new rows for Draw Distance, Debug HUD, Texture
  Filtering, Breakable Trees, Camera Effects, Animated Scenery, Motion Blur,
  Bloom, Particles and Shadows, all saved to `opencmr2.ini`.
- **Drone tuning ranges** — the F10 tuning panel's Drone accel/brake spring row
  now goes down to 5% (was 25%) and Drone speed height drop up to 200% (was
  100%), per native testing feedback. Selected values and defaults (100%) are
  unchanged; the spring's critically damped ratio holds at the new floor, and
  the speed drop keeps its 2.2-unit height floor. `--drone-speed-drop` accepts
  0..200 to match.

- **What's new screen** — a short changelog of shipped changes shows once on
  the main menu after an update (tracked in `ui.whatsnew_seen`) and stays
  reachable from Options > Graphics > Screen. Content is curated in
  `game/WhatsNew.h`; `kWhatsNewRevision` is bumped with new entries.

### Related visual work in this batch

- Fog the sky and backdrop of foggy stages (`video.fog`-adjacent far-plane work).
- Dissolve scenery into the sky/backdrop toward the far plane.
- Car reflections drawn only from the sectors they reach; sorted and blended by
  their own distance; background layer drawn without depth after reflections.
- Vectorised arcade minimaps, dotted circuit-selection maps, menu flags, and
  co-driver/menu icons drawn from resolution-independent geometry.
- Animated menu flags and selection arrows preserved.

### Build & platform

- Baseline build fixed on macOS (zlib `Byte` typedef under `TARGET_OS_MAC`).
- Build is clean on the macOS preset
  (`-DOPENCMR2_SHADERS_MSL=OFF -DOPENCMR2_RENDERER_GL=ON`).

### Testing

- 30 tests pass (22 original + `graphics_options`, `render_stats`, `tree_break`,
  `camera_effects`, `animated_scenery`, `motion_blur`, `bloom`, `shadows`).
