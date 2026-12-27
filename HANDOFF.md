# iPad: flicks with the thumb kept down (27 December 2026)

"I wanna keep my thumb down but still do flicks", said of the two keys below, before or after a drive with their softened start: not known. Asked what the
wheels should do when the thumb stops but stays: "straighten by themselves". So a flick is a tap of an arrow key (ThumbTaps, src/input/FlickLever.h):
the turn is how far the thumb has flicked lately; it is kept 0.12 s after the last quick move and fades over 0.2 s, on the glass or
off it. There is no fixed middle and no line. Quick is 45 mm/s; against the last flick, for 0.9 s, 80 mm/s, so that the thumb can go back for more
room without steering the other way (after a lift: 45). A second flick the same way within 0.9 s is kept 0.4 s: long bends and hairpins are flick after flick.
16 mm asks for all the turn the speed allows (12 or 22 by input.touch_travel). Pad style 3 is called "flicks" in Options again; "keys" is still read.
Made-up flicks played through it at 80 km/h: 5, 8, 12, 20 and 30 mm turn the wheels 6, 8, 11, 14 and 16 degrees for 0.28 to 0.72 s (the owner's keys: 6, 8,
12, 16 at the quarters and the last tenth, 0.24 to 0.60 s). In a hairpin, a flick every 0.75 s holds 24 to 39 degrees. A return quicker than 80 mm/s
does steer the other way: it cannot be told from a flick.
Tests: touch_flicks, input_actions, touch_overlay_frame, frontend_real_menus. UNVERIFIED: feel.

# iPad: the steering thumb slides, it does not press (27 December 2026)

"WAY too oversensitive", after the change below. The recording (30 s): the steering thumb never left the glass. It slid between the sides in one
touch of 24 s, and each pass over the line jumped to 0.45 of the turn and grew while held: wheels straight 17 % of the time (keys 51), turns of
17 degrees in the middle (keys 8). Now (ThumbKeys, src/input/FlickLever.h) the turn starts from nothing at the line and grows with the power 1.5 of
the way out, all of it at 22 mm (17 or 26 by input.touch_travel); holding adds nothing. The recorded thumb played through it: peaks of 4, 6, 13
and 21 degrees at the quarters and the last tenth, 44 % straight (keys 6, 8, 12, 16; before 13, 17, 27, 32). The same replay of the old rule
gives what was recorded within a degree; it cannot say how the thumb would have moved with the new one.
Tests: touch_flicks. UNVERIFIED: feel.

# iPad: two arrow keys under the steering thumb instead of swipes (27 December 2026)

"Ugh terrible", after the change below. The recorded runs say why no tuning of swipes gets there: a new turn took a lift, a landing and a
swipe, 0.3 s together, so turns came 0.9 a second and lasted 0.52 s in the middle (keys 1.5 and 0.24), each correction late and answered by
one the other way until the car stopped. The owner chose the proposal: pad style 3 ("keys" in Options, input.touch_mode 3; "flicks" is still read)
now has two arrow keys side by side (ThumbKeys, src/input/FlickLever.h). A touch steers at once, for as long as it stays, 0.45 of the turn
beside the line and all of it 18 mm out (14 or 23 by input.touch_travel); holding adds up to half as much again over 0.8 s; rolling over the
line changes sides without a lift. The wheels turn at the keys' pace as before. The line is 31 mm from the edge of the screen, where the
owner's thumb landed in the middle of 304 touches in five runs (23 to 35 mm by run); it is drawn faintly, down past the thumb. The pedal thumb is as it was. The swipes are gone.
Tests: touch_flicks, touch_overlay_frame, input_actions, frontend_real_menus. UNVERIFIED: feel; the line has not been looked at on a screen.

# iPad: the flicks steer by distance and time (27 December 2026)

"Still manages to both under and oversteer", after the change below; then: "steering not ONLY duration, also the touch range". With time alone
every touch asked for the whole end: touches of 0.45 s in the middle and 15 degrees (keys 0.24 and 8), five turns too hard or
too late and into the trees. Now (FlickLever.h): the swipe says how hard, 35 mm for all the speed allows (26 or 45 by input.touch_travel;
the owner's swipes: 8 to 45, 27 in the middle), and holding adds up to half as much again over 0.8 s. Small turns also turn the wheels
slower (StageObject_TurnWheelsLikeKeys, half pace at nothing, full at the end). Once turned, slow moves of the thumb adjust the turn;
from straight ahead only quick ones count, as before. A quick 10 mm back undoes any turn, the rest of that move turns the other way.
"Farthest turn" is gone again; "Steering travel" is the setting. The same thumbs played through it: peaks of 6, 12, 18 and 24 degrees
at the quarters and the last tenth, 9, 15, 19 and 23 before. That says how the wheels turn, not how the car goes.
Tests: touch_flicks, input_actions, frontend_real_menus. UNVERIFIED: feel.

# iPad: the flicks steer by time, not by distance (27 December 2026)

"The key is DURATION OF TOUCH. Longer touch = steer harder" (the owner). Their drive agrees: 25 to 30 mm for nearly every swipe whatever the
bend, 0.25 s on the glass, and the two bends with a held thumb went wide or into the trees. FlickLever (src/input/FlickLever.h) is now an arrow
key: a swipe of 3 mm presses the key of that way, lifting lets go, a short swipe back lets go too, a long one (10 mm) presses the
other. A tap counts for 0.08 s at least. How far the thumb went means nothing. The wheels turn at the keys' pace as before, to 0.9 of the end
that fits the speed; Options > Touch controls: "Farthest turn" far / medium / small (input.touch_travel, 1.0 / 0.9 / 0.75). The curve does
nothing with flicks, and its row says so. The bar on the picture grows while the thumb stays.
The same thumbs and speeds played through it: turns of 0.28 s and 9 degrees in the middle, a tenth of them past 14
(keys 0.24, 8 and 16); that says nothing of how the car would have gone. The gas was compared too: it rises and falls exactly as with a key,
unchanged. The owner: "a bit off but a lesser problem"; one difference left is that the brake cuts it after 0.6 s.
Tests: touch_flicks, input_actions, frontend_real_menus. UNVERIFIED: feel.

# iPad: the ends of the steering travel fit the speed (26 December 2026)

"MUCH better tho maybe oversteering at the ends?", and the first segment won. The drive (62 s): the middle turn is 9 degrees and 0.32 s
(keys 8 and 0.28), but the farthest at 90 to 135 km/h were 28 to 39 degrees against 17 to 24 with keys. The limit was worked out for a lock of 47
degrees; the Subaru's is 60. Now 0.70 of the lock at 65 km/h, falling to 0.47 at 155, and all of it only below 30.
Test: input_actions (the end of the travel at four speeds). UNVERIFIED: feel; cars with another lock scale with it.

# iPad: a swipe of the steering thumb is a key press (26 December 2026)

"The feel is totally off", after the change below. The owner's drive (Finland 1, Subaru, drive.csv and thumbs.csv) shows why: they do not
rest the steering thumb, they swipe for 0.1 to 0.2 s and lift, as if tapping a key. The lever stayed for 0.3 s after the lift, for a new
grip, and let go over 0.15 more, and the next swipe came on top: three small ones 0.8 s apart made 25 degrees and a crash. Turns: 0.66 a
second of 0.72 s and 14 degrees in the middle; with keys 1.33 of 0.28 s and 8 degrees.
Now a swipe counts as a key held for 40 ms + 10 ms a millimetre since it began; the thumb's lift ends it, the next one starts from
straight ahead, one the other way turns at once. A thumb that stays on the glass holds the turn. The pedal thumb had
the same wait: the gas stayed on for 0.3 s after the lift ("didn't stop accelerating when i let go"). It goes at once now; a pull lifted
at once brakes for 0.2 s. The wheels turn at the keys' usual pace,
not their quickest tenth, and the travel is no longer softened by speed on top. Played over the same thumbs and speeds: 0.28 s and
9 degrees in the middle, straight 49 % of the time (keys 52 %). Tests: touch_flicks, input_actions. UNVERIFIED: feel.

# iPad: the flicks steer like the arrow keys (26 December 2026)

"Still feels bad. Can we track me playing on Mac and then somehow match touch ctrl to that?" The owner drove Finland 1 with keys and
--drive-log (176 s, 5 km, "won most segments"). What that shows, against the flicks:
- The wheels are straight half of the time and past 11 degrees a tenth of it. Same speed, recorded flicks: past 23 degrees a quarter.
- A key turns the wheels out by 2.0 degrees a step of 40 ms, less as they turn (1.0 from 13 degrees), and back by 3.5; the axis jumped.
- The gas is on 97 % of the time, also under 55 of 58 brake taps (0.04 to 1.5 s). The flicks let go of it for every one, and the
  engine then needs 0.8 s to build up again.
So for the flicks StageObject_TurnWheelsLikeKeys (game/StageObjects.cpp) now turns the wheels towards the thumb's angle at a key's pace
(its quickest tenth), and the end of the travel is the most the owner used at that speed: 0.9 of the lock below 80 km/h, 0.6 from about
150. A brake pull keeps the gas for 0.6 s. Input only, before the replay's record is written; no physics changed, other pad styles,
gamepads and keys as before. Not taken over: keys straighten by themselves, a flick stays until the thumb goes back.
Tests: input_actions (a 0.2 s throw gives the angle a 0.2 s key press gives), touch_flicks. UNVERIFIED: feel.

# iPad: gas and brake build up as on the keyboard (26 December 2026)

The owner noticed that the engine revs up more slowly with the arrow key on the Mac. The game knows two kinds of pedals: a key's gas
builds up over 20 steps of 40 ms along a sine and goes twice as fast (AutoGear_RampDigitalThrottle), an axis is power at once. The
thumbs were an axis at 0 or 100 %: full torque in one step, so the wheels spun and the car stepped out, taken for bad steering.
Except with the rails, whose pedals are gradual, touch now reports the pedals as keys and the steering as an axis, a pair the game
already had. "Oversteers at the start of the range" remained: 6 mm gave 11 % of the lock at every speed. The flicks now go through the curve the
gamepads have (StageObject_ShapeThumbstickSteering: the middle gives way with speed, the ends stay), without their easing, which felt
late: at about 100 km/h 6 mm turn 4 % and 14 mm 32 %, nearly standing 12 and 51.
Input only; no physics changed. Test: input_actions. UNVERIFIED: feel; sectors change as well.

# iPad: the flicks steer to the side (26 December 2026)

After trying to reverse with the first flicks (both thumbs up and down) the owner proposed to steer right and left instead. Pad style
flicks is now (FlickLever.h, input.touch_mode 3; sectors stay the standard):
- Steering thumb: a quick move to the side turns the wheel by its length (22 mm to full lock, with the steering curve) and it stays. The
  move back ends straight ahead when it stops short of the middle or up to 5 mm past it; a longer one goes on into the other turn.
- The other thumb: rest is gas, a quick pull down the brake (reverse once the car stands), a quick push up the handbrake; 4 mm back lets
  go, and one move does one thing. Creeping does nothing, a thumb lifted under 0.3 s took a new grip. Steering thumb (menu) mirrors it.
First drive with it: the layout is right, the feel not yet. The wheel was at full lock 31 % of the time against 10 % with the sectors,
between the two only 23 % against 43 %: a stroke of the owner's is 14 mm in the middle, full lock came at 13. Now 22, which gives last
night's strokes 6 % and 48 %; input.touch_travel sets it (17, 22, 28 mm), which it did not before.
"The middle part understeers and the extremes over": so the curve is flatter here too (1.3 instead of 2.2 for "medium"), as creeping does
not reach the wheel. A 6 mm flick turns 12 %, 10 mm 30, 14 mm 51 (before: 11, 50, 100).
Played over the owner's recorded drive (1,840 steps): never turned the other way, 111 steps straight where the owner turned, 286 turned
where the owner was straight (the wheel stays a little turned after a short move back). Tests: touch_flicks (both hands),
touch_overlay_frame. UNVERIFIED: feel.

# iPad: the Touch controls page is drawn (26 December 2026)

The owner opened Options > Touch controls to try the flicks: a blank screen. The page never had a draw callback, since it was made; and
its rows were of type 1, which goes back to the parent after every tap. So pad style, steering curve and travel could not be chosen on
the iPad at all. The rows now stay on the page (type 4) and it is drawn like Options. The tests ran the settings, never the page:
touch_menus now taps through it, frontend_real_menus checks that every page Options opens can be drawn and that all four pad styles
come round. Both fail with the old page. UNVERIFIED: on the iPad.

# iPad: the flick limit set from the owner's thumbs (26 December 2026)

A recorded drive (Finland 1, 75 s, sectors, before the flicks): the resting place of the steering thumb moves under 3 mm in a minute,
the gas thumb's 2 mm; a steering stroke is 12 mm in the middle, 6 to 25 mm for most. Of 127 strokes the old limit of 45 mm/s would
have ignored 15, the largest 6.7 mm; 30 mm/s ignores 6, none over 2 mm. So kQuick 45 -> 30 and kSlow 22 -> 15; full lock stays 13 mm.
The same drive ran at 60 fps with 3 ms of processor time a frame, no heat (iPad Air 5, without 3D packs). UNVERIFIED: feel.

# Finland 1's start: 3D hedges stay on the graphics chip (26 December 2026)

The owner saw 30 to 35 fps at Finland 1's start. A profile of it: a third of the processor's work without the picture taking was
SceneryPack_DrawFixedPart, which gave every vertex of every hedge in view its colour again and copied all of them into every frame.
- Only the front of a hedge sways (54 corners of about 1,700 in one of them). The body behind it stands still and now has its own
  vertex buffer. A relit hedge is copied while its light changes and written again after 8 unchanged draws, as the 3D strips do.
- FindAsset, asked for every tree in every frame, remembers its answer until a texture, an archive or the pack is loaded.
- The reconstructed tree rows (video.tree_rows, off for the owner) did the same and a SHA-256 of each card per frame on top: likewise.
  On its own that gave nothing measurable at the start (two runs each).
Measured on the M2 over 24 places, two runs each: at the start 26 -> 14 ms a frame, the next place 22 -> 11; median 10.6 -> 8.6, 95 %
of frames under 26 -> 18 ms. The largest copied frame 134 -> 26 MB. What is left there is mostly the graphics chip's own time.
Same picture. Tests: scenery_strip_integration, tree_row_runtime (bytes copied per frame, relit at once, changes noticed).

# France 1: bushes and forest edges get the 3D body of the other stages (26 December 2026)

The owner: "bushes still flat". fra01 still had the first generation's relief (fixed strips) for its few reviewed cards; every other
card stood as a flat picture. It now takes the shared strip body (StripVolume.h), as nearly every stage does. Behind a dense card each
layer shows its picture another way (mirrored, closer up, or both): all alike, a knob of the outline stood there four times in a row
from the side. That goes for all stages with these strips; bare trees keep theirs.
Tests: strip_volume, stage_gates. Seen in France 1, 24 places before and after: hedges have depth and an uneven top. Frame time there
6.70 -> 6.88 ms (one run each, within what runs differ by). The new layers were not looked at in the other countries.

# Smoother bends: the road's edge and the verge's edge are one curve each (25 December 2026)

Owner: "corners still appear kinda sharp", then on France 1 "still not smooth curves?". Drawing only, game/RoadRounding.h. Causes found:
- The verge's outer edge (gravel | grass) lost nearly all its curve points to the triangle budget: its triangles were ranked as "beyond
  the verge" and dropped first, while cross seams between road tiles, which nobody sees, kept theirs.
- `variation` scaled the curve on both sides of a corner and left up to half of the turn as a kink. Corners from 60 degrees were skipped.
- Road corners were short arcs between straight pieces, and on thin strips and banked bends the arc was shrunk because it crossed a diagonal.
Now each chain of edges is bent as one elastic strip (least bending within the narrowing limits, up to 100 degree corners); tight bends stay
tight. The limits are unchanged (0.5 m / 8%, in sharp corners 1.0 m / 12%). The verge, like the road, only bends toward the road: bent the other way
it climbed the bank and looked like a step. Two triangles of a strip are cut together when needed; cross seams get no points.
Measured on all 86 stages with a route, variation 60. "Angular" = over 6 degrees in 2 m and over twice the bend's even share:
road edge 175,706 originally, 10,766 before, 5,730 now; verge edge (France, Finland, Japan 12 by texture name) 30,787, 23,121, 6,756.
France 1: road 107 -> 44, verge 1,271 -> 187. The older count (over 12 degrees in 7 m) also counts tight round bends: 353 -> 334 and
653 -> 462 there; it rises on 15 stages, seen on Sweden 1, where lay-by corners of 80-99 degrees that used to be skipped are now arcs.
Never wider than the real road (0.000 m on every stage), no new open edges or overlaps, surface within 4.5 cm; road area given up 1.43%, at most
0.94 m. Triangles 9% fewer (France 1 35,447 -> 32,579), vertices 4% fewer; worst stage Greece 5 +8% and +9%. Rounding on the M2: France 1
293 -> 234 ms, Greece 1 the slowest 245 -> 584 ms. Test: tests/road_bends.cpp (synthetic bends, side road, sector seam; red before).
Still angular: lone corners near 70 degrees and hairpins on 6 m roads (the narrowing limit), lay-by and texture block corners (meant), and
places where the original has a zero-area triangle on the edge (France 1 at 1421,534). NOT seen in the game yet.
- A crash the tests had not seen: about every second start of France 1 with the first version ended in Sector_NearestCornerHeight. The
  game makes a part of a mesh at every change of texture and has room for 50; the verge ledges, written in edge order, made up to 74 and
  the rest went over the detail level behind the list. The ledges are now laid by texture (at most 46 on the 86 render models, 28 in
  France 1), and Mesh_BuildParts sorts or cuts a mesh that does not fit, whatever made it. Main was at exactly 50 at worst. Also: a part
  made only of vertices past the 999th had no first vertex. Tests: mesh_parts (the original writes over what follows), road_bends.

# Drawing tests wait for their picture (26 December 2026)

fog_beam_render failed now and then, each time on another check. Gfx_ReadBackBuffer never waits: when the graphics chip is behind, it
gives an older frame's picture. Right for the game, wrong for a test that compares two frames. With twelve copies of the test at once
about one run in four failed. Gfx_SetReadBackWait(TRUE) makes it wait; the twelve drawing tests that read pixels this way use it. The
game does not. Both renderers.

# iPad: flicks, a fourth pad style (26 December 2026)

The owner's idea: a thumb on either side of the screen, and since nobody notices their thumbs creeping while driving, only quick moves
count. Options > Touch controls > Pad style: flicks (input.touch_mode 3; sectors stay the standard). Two levers (FlickLever.h):
- Both thumbs resting: gas. A quick push up of a thumb turns to its side, 13 mm to full lock with the steering curve; it holds.
  The difference between the levers steers. A quick pull ends it; pulled most of the way back counts as all the way.
- One lever 18 mm up, or both 7: brake. The other thumb pulled down 6 mm from rest: handbrake, no gas; a push up lets go.
- A thumb lifted for under 0.3 s took a new grip: nothing changes. Longer: its turn fades in 0.15 s. Both off: the car rolls.
- Quick is over 45 mm/s, until under 22. GUESSES, to be set from the owner's recorded thumbs.
Drawn beside each thumb: gas, the turn rising to the brake, the handbrake below.
Tests: touch_flicks (jumpy event times, creeping, new grips; each rule shown to fail without it), touch_overlay_frame.
UNVERIFIED: feel on the iPad.

# Sound volume counts once (26 December 2026)

The mixer turned every sound below full volume down twice (audio_sdl.cpp: once in the gain, once per sample, since 28 October): 6 dB down
came out as 12. Now once, as DirectSound. Heard as: quieter sounds are louder against the loud ones. The owner's call.
Test: replay_export_hooks (0, -6.02 and -20 dB; fails with it applied twice). UNVERIFIED: how the balance sounds in the game.

# New trees are not copied into their first frames (25 December 2026)

After "Swaying trees stay on the graphics chip" a tour of 24 places in Finland 1 was no faster (51.2 before, 50.9 fps after, one run each)
and its largest frame still copied 137 MB: a vertex buffer is used only after four frames without a lock, until then its vertices go into
each frame, and at a stage start or a camera cut every tree in view is new. Gfx_SetVertexBufferFinal says that a buffer will not
change; the trees and the 3D strips do so. Same picture. Test: scenery_pack_runtime (nothing copied in a tree's first frame).
UNVERIFIED: the gain in the game.
# Code that nothing used is gone (25 December 2026)

Deletions only, picture and driving unchanged. Each piece was looked up in the whole repository (all platforms, tests, tools, scripts).
- Speed motes: not spawned since 29 October (owner's decision). video.speed_motes*, --effect speed_motes and --speed-motes-* are gone; a
  command line that names them is now refused, lines in opencmr2.ini are ignored. Particle number 0x21 stays free.
- Lens grime pass (dark corners, colour fringes, grain): never had a setting. SDL_GPU no longer compiles its shader at start or keeps
  a full-size texture for it. In the OpenGL effect list the fog took its number (4).
- 3D sound and surround calls, the fall table for broken trees, the old flat windscreen dirt and wiper state, small helpers.
- Tests that checked only these went too (motion_blur, bloom, shadows, tree_break, speed_mote_spawn, speed_mote_streak).
KEPT: original game functions without a caller (docs/ARCHITECTURE.md: syncs with CMR2Decomp stay easy) and the volumetric clouds
(cloud_uniforms.h says the pass stays in the tree).
SEEN, NOT CHANGED: audio_sdl.cpp MixBuffer applies a sound's volume twice (since 5f36d94, 28 October), so quiet sounds are too quiet.
# Damaged stage tables (25 December 2026)

The collision mesh, route, computer cars, times and the smaller files of a stage were still believed: a triangle's vertex number, a quadtree
child, a car's network or a sector number out of range read or wrote outside the file. The files themselves are checked once, when they
are loaded (StageFiles.cpp); physics and AI are untouched. All 188 stage archives of the original pass every check (a local run, nothing of it is in the tests).
- A stage cannot be driven without .hpc, .cat, .cod, .csp, .tm0-2, .ai0-2 and fin.dat: a damaged one ends the game with a message naming it.
- It can without .tre, .tsc, .xhi, .bsp and the light presets (.hor): a damaged one is left out. .srf was already safe.
- The times and the computer cars' data are copied over their neighbours in the archive: now only if they fit. In Swe11 the two overlap:
  memmove.
- A route node without an entry in .ai0-2 (all of them in cha04-06.ai0) took its indices from uninitialised variables: now the first ones.
- A mesh of more than 50 texture groups wrote past its table: not drawn (the original has 43 at most). A baked shadow of an object the
  stage does not have read through NULL.
- After the options menu, replaced textures were identified with the size of the file loaded last: a read past the archive, or the
  replacement lost.
Tests: damaged_stage and damaged_stage_<file>, one for each loader that ends the game (Sys_Fatal asks the test's dialog). Each check was
taken out in turn and a test failed, some only in the OPENCMR2_SANITIZE build (.bsp, .hor, .tm size). NO TEST: the size of a reloaded texture.
UNVERIFIED: the game itself was not run; Windows and Linux not built.

# Prepared packs for iPad and Android (25 December 2026)

3D trees, crowds and better textures on a device: a computer writes one folder, the user copies it. docs/PREPARED-PACKS.md.
- `--export-packs DIR` (with --asset-upgrades; `./play.sh --export-packs ~/Desktop`) writes DIR/Packs: scenery/, textures/ and
  packs.tsv with version, options, sizes, hashes and a checksum of itself. Light by default: tree pictures at most 512 pixels, made
  smaller the way the loader makes mip levels. The owner's packs: 937 MB light, 1,681 MB full, 3,408 files, 17 and 26 s.
- iPad: Files > OpenCMR2 > Packs, beside Data. Android: Effects > Import takes the folder and puts it beside the game data.
  src/platform/prepared_packs.cpp checks all of it at each start (25 to 30 ms on the M2) and refuses the whole folder on any fault, with
  one message; the game starts anyway. On a computer nothing is looked for, only --packs-dir.
- The options that need a pack come with it, below the saved settings and the command line. New look off by default as before: without
  the folder nothing changes. Off switch: Options > Graphics > Screen > Prepared Packs, from the next stage on (video.prepared_packs).
- Memory, computed from the packs and the stages' archives: at most 340 MB more light, 770 MB full (UK, Kenya worst).
Tests: prepared_packs (real export, start, menu; 26 kinds of harm; each check seen red when removed), enhancement_binary,
SceneryPackTest (Kotlin).
NOT CARRIED: replacement cars, road packs. VERIFIED: ctest on the Mac, the changed files against the iOS SDK, the Android import compiled
and run with stand-ins for Android's classes. UNVERIFIED: a real iPad or phone (copying in Finder, time of the check, memory, frame
rate), the APK build, Windows and Linux builds.
# Damaged and hostile files, and messages of other players (25 December 2026)

Files from anyone (archives, cars, stages, translations, saves, profiles) and the messages of a network game were read as the original did:
sizes, indices and names were believed. Several overwrote memory with the file's or the sender's own bytes. Files of the original game load
as before: all 28284 archive members are found and all 1211 models pass (a local run over the owned game, nothing of it is in the tests).
- CFileBuffer::BytesLeft / Holds: where the loaded file around a pointer ends. Readers ask it; memory that is not a loaded file has no end.
- Archives: a long name overran the stack; entries outside the archive, archives cut short. A damaged install file is named in the message
  that asks to try again. The bundled zlib 1.1.3 freed twice (CVE-2002-0059, fixed as in 1.1.4).
- DDS wrote past its texture, TGA read past its file: cut, or a small grey image and a line in the log. WAV sizes, an endless chunk search,
  font tables, translations with too few lines, a credits line over 255 characters.
- 3D models: Sector_FindModelFault checks every table, index and link before use. A damaged one ends the game with a message, for the
  callers cannot do without it. A mesh of 2000 vertices or more fitted no buffer and drew wrong: now it is not drawn.
- Network: chat of any length, split and stage numbers, 63-letter names in 4-letter tables, a car index of the sender's, short messages,
  setups of a rally there is not. A message is 256 KB at most and 16 MB wait at most.
- Saves and profiles: a car, tyre or weather class there is not becomes the first; a profile that is not whole is not listed.
Tests: damaged_archives, _gzip, _media, _models, _profiles, _messages, net_session, saved_game. Each fails without its fix, except a font
cell outside its texture, which only the sanitizer build sees. All are clean with OPENCMR2_SANITIZE.
The other tables of a stage: see "Damaged stage tables".
UNVERIFIED: the game itself was not run; Windows and Linux not built.

# iPad: a steering curve to choose, gentler in the middle (25 December 2026)

The owner after a drive: "oversteer in middle of ctrl range", then asked for the curve as a setting. The steering still grows from
nothing to full lock over the same 17.5 mm, but 10 mm now gives 26 % (was 38), 5 mm 4 % (10), 15 mm 69 % (77).
Options > Touch controls > Steering curve (input.touch_curve): straight, mild (as before), medium (the standard), strong, extreme: half
the way gives 50, 33, 22, 14 or 9 % of lock, the end always full lock. Also for the rails and the buttons' steering pad.
Tests: touch_layout (fails with the old curve), input_actions (each setting reaches the game). UNVERIFIED: feel on the iPad, and the new
row on the menu's screen.
# Swaying trees stay on the graphics chip (25 December 2026)

Reported by the owner: 28.8 fps at the start of Finland 1. Their log had up to 153 MB of vertices copied into a single frame there (26-55
in France 1) and 2.7 GB of memory: every 3D tree within video.tree_wind_radius was moved vertex by vertex on worker threads and copied
again each frame, once per frame in flight. Now the tree stays in its vertex buffer and the vertex shader moves it (Gfx_SetWind,
common.glsl Wind): lean, leaf rustle and shadow, in SDL_GPU and OpenGL. The movement is the same.
- Gone with it: the worker pool and queue (ParallelFor.h, OrderedBatch.h, video.tree_threads), the per-vertex wind cache (48 bytes a
  vertex) and the queue's rules about draw order. SceneryPack_BeginBatch / FlushBatch / EndBatch are one SceneryPack_SetEye.
- The off-screen culling of the reflection faces knows how far a tree leans.
Tests: tree_wind_sdl_gpu and tree_wind_opengl (new: the shader's picture and shadow against the same tree moved in C++, 0 pixels
differ), tree_wind_cache (the formulas are the old ones), scenery_pack_runtime (nothing copied into the frame once the buffer has settled).
Spectators and flat tree cards still move on the processor: few vertices.
UNVERIFIED: the frame rate in Finland 1 before and after (macOS refused to keep the Mac awake for test runs that night).

# No dark band round the car in lit haze (25 December 2026)

Reported by the owner in a Finland 1 replay: a "weird glow/border around the car". fog.frag dims headlight-lit haze near anything that
stands in front of the beam, up to 12 px out, so that light does not leak through the holes between leaves. It did the same outside a
solid silhouette, where the air is open. Now both sides along a screen axis must have something in front (Fog_OccluderEvidence), as
round a hole; the farther side decides how much. Same 24 taps.
The old fog_beam_render cases demanded the band (a leaf on one side only had to dim its surroundings): replaced by holes between two
leaves, wide and 2 px, plus a solid silhouette with nothing dimmed outside it. That case fails with the old shader, the hole cases
without any fade. Look change: haze beside a lone twig or trunk is no longer dimmed either.
UNVERIFIED: in the game (macOS refused to keep the Mac awake for test runs that night).

# No pale line round near trees and bushes (24 December 2026)

The 3D trees (SceneryPack.cpp State) were cut at half clear AND blended while writing depth: the half clear edge took the sky's colour and
kept it in front of bushes drawn later. Now only cut. Seen in France 1, same places before and after: line gone, holes in the leaves
clean, outline against the sky as smooth as before (the picture's edge smoothing does that). Frame times: no difference beyond the noise
of four alternating runs. Test: scenery_pack_runtime (fails with blending on). Look change on every stage with 3D trees; other countries
not looked at.

# iPad: one thumb only steers, the other has the gas with four sectors (24 December 2026)

The owner's design, after two directions on both rails turned out difficult. TOUCH_MODE_SECTORS, the new standard (input.touch_mode 2;
Options > Touch controls > Pad style: sectors, rails, buttons. The rails of the same day stay as they were).
- Right thumb: dragged left or right from wherever it lands, the car steers that way. Up and down mean nothing. Gentle at first and
  growing all the way: 5 mm 10 %, 10 mm 38 %, 15 mm 77 %, 17.5 mm full lock (14 / 22 short / long), the same on the rails. The S-curve
  below levelled off near lock and felt dead there. A steering wheel to be turned round was built first and dropped after one drive: it was reached for, over the rev counter.
- Left thumb: gas while it is down. Around where it landed: down only brake, left gas + brake, right gas + handbrake, up only handbrake.
  A sector begins 9 mm out, ends 7 mm in, and its border holds for 8 degrees. Everything is on or off: no part throttle.
- Both are drawn always, faint, where the thumb was last held (20 drawn frames; a tap that skips the start does not count), also over a
  pause and into the next stage. Before that the rail is just above the rev counter.
Tests: touch_layout, input_actions (the standard reaches the game), touch_overlay_frame (what is lit).
VERIFIED in the iPad simulator, Sweden 1. UNVERIFIED: feel on the iPad. Landing on the way to the brake gives a moment of gas.
SEEN ONCE, NOT REPRODUCED: fog_beam_render failed in one full test run on the Mac, then passed over 70 times.

# iPad: pads stay where the thumb landed, gentler steering (24 December 2026)

Asked for by the owner after driving with the rails: a pad that followed a sliding thumb spoiled the muscle memory, and steering was too
sensitive. TouchLayout: no more following, a pad keeps its place until the thumb lifts, so a place on the screen always gives the same
input. Steering is an S-curve (steerGentle) over 20 mm instead of 12: 5 mm gives 7 % (was 29), 10 mm 39 %, 15 mm 79 %, 20 mm full lock.
Options > Touch controls > Steering travel is now 16 / 20 / 25 mm, medium by default; a travel chosen earlier keeps its name.
Tests: touch_layout (curve, pads stay put), input_actions. UNVERIFIED: feel on the iPad. A thumb landing nearer than 20 mm to the
screen's edge cannot reach full lock towards it.
OPEN, owner's words: two directions in both pads turned out to be difficult; needs a new idea, sketches first.

# Leaves and bushes seen close up lose their pixel steps (24 December 2026)

Fourth point of the owner's France 1 picture: the zigzag was not the grass but the outline of a bush. The original cut-outs are fully
there or fully clear per pixel, and the doubled pictures keep those corners. game/CutoutEdge.h redraws the outline of the largest picture
when it is loaded (France1Textures_Apply): blurred copy, cut at the level that keeps the covered share. --smooth-cutouts 0|1,
video.smooth_cutouts, on by default with the full look on Mac, Windows and iPad. Needs the prepared textures (--textures=uprez); prepared
files are unchanged. Every stage with verified cut-outs gets it, pictures with soft edges of their own are skipped.
VERIFIED natively (France 1, 24 places, same places with and without): 25 pictures smoothed, close bushes rounded, frame times alike.
Tests: cutout_edge (steps, cover, colour, thin branches, untouched pictures), enhancements, tuned_defaults.
UNVERIFIED: other countries by eye. SEEN, NOT CHANGED: a thin light line where a near bush overlaps another one (there before too).

# iPad: every menu answers taps, a swipe from the left edge goes back, rails instead of circles (24 December 2026)

Asked for by the owner after driving on the iPad; the look of the pads was agreed on sketches.
- game/MenuTouch.*: while a menu is drawn its rows are noted (MenuTouch_Row in each row loop, texts from Font_DrawText). A tap is turned
  into the presses a swipe would give, one per frame, so no page has a second way in. Plain row: select. Choices side by side: the word
  under the finger, on the name the next one. Bar in the pause menu: where the finger is. Beside a list: nothing (it used to select).
  On a page with its choices in one line at the bottom the picture still selects the choice shown. Pages without rows: as before.
- TouchNavigation: a finger that starts within 5% of the left edge (or in the black bar there) and goes right means back. Two fingers still do.
- Pads: a rail along the main direction, a knob, and an arrow on the knob for the other direction, faint until used. Steering is now
  with the RIGHT thumb by default, pedals left (Options > Touch controls > Steering thumb).
- Service area (Set Up, Repair, Race, Quit): tap a tab to open it; in its list one tap chooses, a second does it. The setup's bar is set by
  a tap on it, a tap elsewhere applies it. Main menu Quit now closes the app on the iPad; it used to leave a black screen.
VERIFIED in the iPad simulator with the game's data: main menu, options, sound, name and birth date, car, gearbox, country, stage, weather,
service area, pause menu, back swipe, quit, and the pads with both thumbs. NOT verified: on a real iPad (feel, frame rate).
Tests: touch_menus (42 real pages: every usable row is tapped; lists, line, words, bar, both ways back), touch_navigation, touch_layout,
touch_overlay(_frame), input_actions (default side).
NOT COVERED by touch_menus: pages that draw a car, map or loading picture (main menu, language, difficulty, rally choice, palette). They
draw their rows with the two shared line helpers, which are tested. Pages of more than seven settings: the next page only by swiping.

# Tests that run the game's code, second round (24 December 2026)

Made-up scenes, no game data; each check was seen failing with the game code broken on purpose.
- race_light_render (ctest race_light_sdl_gpu, race_light_opengl): pixels of the real renderers. Shadows where the sun geometry says
  (slab, stage vertex buffer, leaves with holes, none from glass), god rays, sun glare, bloom, vapour trails (SDL_GPU only),
  the grade recorded with its frame, the contrast curve, and bloom + dark corners + streak + grade together. race_frame_harness.h is the
  shared window and readback: use it for further pixel tests.
- particle_draw: lamps on dust, spray, chips, dust volume, rain and snow up to the drawn vertices; wheel specks along their motion.
- car_dirt_draw: the wipers' own blades clean what they cross and nothing else (both layouts, slow and fast), dirt film on whole, cracked
  and broken glass, road dirt on the paint only and only on its own car.
- overlay_draw: F10 panel, camera readout and replay line after the world and after the pause menu (Game_DrawSceneViewport).
- road_pack_contact: with a road pack the game loads its own contact for Finland 1, the pair's for France 1. CurvedRoad.cpp is compiled
  with a stand-in checksum, so no original files are needed.
- race_grade: day, evening, rain and snow reach the race's world; the menus get theirs back after each view.
- snow_material_scene, replay_export_hooks (real mixer on SDL's dummy device, race clock, frame and menu hooks, exit codes).
- capture_executor.h also keeps 2D vertices, what was drawn after the world, world markers and dust lobes. test_mesh.h: made-up meshes.
FOUND AND FIXED (own commit, look change on OpenGL only): OpenGL drew no shadows although it made the shadow map. gfx_gl.cpp
BuildLightMatrices had the light's forward axis negated, SDL_GPU's copy not, so every depth was negative and fixed.frag took each point
as lit. Not seen in a real stage yet.
FOUND, NOT CHANGED:
- Both renderers: flat lit ground shadows itself in faint grains (up to a third of a full shadow) with the bias (5) and softness (25) the game sets.
- With video.windshield_crack_overlay 0, a cockpit without interior glass (the Subaru) loses windscreen dirt and wiping too, not only the
  cracks: WindshieldGlass_SetupCar marks the car unresolved.
STILL TEXT ONLY: rain lit by lamps in the renderers' own overlay, the SDL_GPU pass/attachment audit (renderpass_wiring), the draw order of
Game_DrawSceneViewport beyond the overlays, the stage loader's hand-over of the snow scene, speed FOV applied once, the cockpit streak's
uniform offsets, SceneryPack_Clear's caches, F10 while paused, capture tour, and options off by default (blur mode, motion blur, focus on
the car, FOV preview, object mask, door extension, cockpit mesh). Replay damage timeline: runs only with game data (runtime_scenarios).

# Tests that run the game's code instead of reading it (24 December 2026)

What a player would notice first is now run, not searched for as text. No window or game data unless said; each was seen failing
with the game code broken on purpose.
- race_frame_effects_render (ctest race_frame_effects_sdl_gpu and _opengl): the same frame as a race and as a menu through the REAL
  renderers, pixels read back. Fog, depth blur, streak and tunnel vision show in the race and never in a menu or over the HUD; the radial
  lines follow their setting; the drone's view drops the speed effects at once. First test that runs gfx_gpu.cpp. Hidden window on a Mac
  (Metal), SDL's offscreen driver on Linux with Mesa's software Vulkan (mesa-vulkan-drivers). Without a device it is skipped, unless
  OPENCMR2_REQUIRE_GPU_TESTS is set, as in the linux jobs of both workflows. Add further pixel checks of the default renderer there.
- cockpit_draw: a made-up car through the game's cockpit drawing. The windscreen found late, dirt and cracks on the pane, the exterior
  window writes no depth in the cockpit, hull colour / interior / completed half / hull depth in that order.
- shared_vertex_buffers (450 meshes), frontend_real_menus (What's new, quit question), graphics_menu_saves (menu and startup),
  race_fresh_start (replay from an intact car, clean glass and cold brakes on a restart), race_speed_effects_feed (which view gets what),
  replay_controls_runtime (keys kept from the game, the race clock stops), cockpit_wipers (key dead in a replay).
- tests/capture_executor.h keeps what the game draws, for tests that link opencmr2_platform. Gfx_UseExecutor (gfx_internal.h) installs it;
  the game never calls it.
Found on the way: OpenGL drew the radial speed lines with their setting off (fixed); tree_wind_radius tested its own copy of the falloff
curve, on a vertex without rustle (now SceneryMotion::WindScale, used by both).
STILL TEXT ONLY, most noticeable first: particles lit by car lights (the game's draw), SDL_GPU shadows, sun glare, bloom and vapour
trails, F10 panel and replay HUD in front of the scene, the wipers' real blade geometry, body dirt on the paint, the Finland pack leaving
collisions alone, grade per weather, sparkling snow, wheel specks, replay export hooks. Then diagnostics and options off by default.
The restart test has no cars on the grid (that needs a stage); the ghost's lane start is a text check in windshield_reset_wiring.

# Ragged ends for rows of trees and hedges (23 December 2026)

A tall row showed a dead straight vertical edge against the sky. Two causes, only the first was expected:
- Free ends whose texture is cut straight at the side. Many rows end in their own `_a`/`_z` art, which is left alone.
- Bends: most of the walls seen in the tours (Greece 6, Greece 4) are not ends. The row goes on, but turns out of sight.
Now a narrow piece stands there, textured with the card's own top edge turned 90 degrees (StripVolume::ExpandFringe;
where and how wide: StripSite::Fringe, MarkOn, MarkBends). Width 12% of the height, at most 1.5 units, dark and narrow at the
trunks. Free end: one piece on along the row, one at the back layer turned away from the road. Bend: one piece
out of the bend, only if some route node within 250 units sees one card from the front and the other from behind.
Left out or narrowed where its tip would be nearer the route than its post and within 12 units of the centreline, over a steep
fall, and where another card goes on from the post. The wrap face between card and back layer is unchanged.
8 vertices a piece, stored only for cards that have one: Greece 6 2,952, Greece 4 10,520 (about 15% more strip
vertices), 0:4 8,224, 3:5 1,784, 7:4 5,800, 2:2 7,136. Game log: "ragged ends N vertices".
VERIFIED natively (Metal, M2, stage tours before/after): 1:5 and 7:4 clearly better, 1:3 modestly (a far forest: the cliff
is ragged but still steep); 0:4, 3:5 and 2:2 not worse, hardly any piece in view. ctest passes (inrace_font_glyphs skipped).
Frame times, Sweden 3:0 demo (2,472 extra vertices), four alternating pairs, base / new: mean 56.1-56.2 / 56.2 fps, interval
median 16.67 / 16.67 ms (60 Hz cap, so GPU headroom is not measured), p95 17.1-17.8 / 17.1-19.0 ms. The two higher new
values came in the first two pairs only; the last two pairs are equal. No difference beyond the noise.
UNVERIFIED: Windows and Linux builds, moving pictures, cockpit view, night, other stages, the 12 unit limit against the real road
width on every stage. fin01, fra01 and gre01 use their own strip paths and get no ragged ends.
# Every test file is run; Windows on every change (24 December 2026)

33 test files were run by nobody. Now: the 11 GL pixel tests (tests/*_render.cpp) are ctest targets on Linux and with
`-DOPENCMR2_GL_RENDER_TESTS=ON` elsewhere (they pass on Apple GL 4.1); the moderngl shader tests run in Linux CI
(`OPENCMR2_SHADER_PIXEL_TESTS`); the forgotten wiring tests and tool suites are registered. `all_tests_registered`
fails when a test file is not run by anything. verify-main.yml builds and tests Windows on pull requests and main.
Found broken when first run: four pixel tests lacked Input_SetTouchPicture (all use touch_input_stub.cpp now);
windshield_render lacked four functions and read one frame although the dirt is repainted every fourth;
test_export_greece_trees had a stale count, rewrote the repository's uprez-textures.json while running, and took
macOS's /private path for leaked data; test_workflow_policy described an older workflow. The game code was right each time.
Tests keep assert() (-UNDEBUG in tests/CMakeLists.txt): release-type builds removed it, so tree_wind_radius checked nothing.
An audit of the 74 tests that only read source text: 15 right as they are, 6 redundant, 53 would pass with the feature
broken. Two of them demanded a faulty line (touch pads never drawn; OpenGL ignores video.speed_lines). Prefer a test that
runs the code; if a text test is all there is, say so in it.
macOS runs are red on main when GitHub never provides a runner ("not acquired"): run the full ctest on a Mac before a merge.

# Rounded road corners on by default on macOS and Windows (23 December 2026)

`video.road_round` joined kDesktopDefaults (tuned_defaults.h); it needs no prepared pack. Any other named `--roads`
value now sets it to 0, so `--roads original` still gives the original corners and the prepared road sets stay alone.
# Fog light of a car far to the side (23 December 2026)

A stage tour of Italy 4 showed a white wedge in the sky: the fog light of the parked car, 784 units away and 89 degrees
off the view. FixMatrix_ProjectToScreen wraps past |x/z| ~ 20. FogBeam_ProjectLights now drops such lamps, or starts
their beam where it first comes near the view. Race cars beside the player could flash the same way. Test:
tests/fog_beam_scene_matrix.cpp (red before). Known and unchanged: a beam starting beyond |x/z| ~ 5 beside the
camera is still dropped by the older run clamp.
Tours of Kenya 1, Sweden 3, Greece 4, France 2, UK 4, Italy 4 (12 pictures each): no holes in road or ground.

# Fog and sun rays behind the cockpit windscreen, all cars (24 December 2026)

video.cockpit_glass_fog (on by default) only recognised glass by vertex alpha. Every cockpit model checked (all 14 car choices)
has solid vertices and a tinted texture, so the windscreen kept writing its own depth and fog, sun rays and the tunnel blur's
edge test saw glass a hand's breadth away. Gfx_TextureIsSeeThrough (a tenth of the texels partly transparent) now decides as
well. Such a part is drawn twice (Graphics_DrawMeshPart): solid texels with depth, then all of it without.
Look: the distance and sky in cockpit view are as hazy as in the outside views. In five of the seven cockpit models the
painted bonnet (the Subaru's scoop) now shows through the glass; the glass depth hid it before, because it is drawn later. The
tunnel blur now stops at the door mirror's outline instead of smearing over it. Option 0 gives the old picture.
Checked: tests/cockpit_draw.cpp (fails without the change); France 1 old and new pictures of one car per cockpit model.
With the glass out of the way the own headlight beams showed as a hard white patch at the foot of the windscreen; lamps up to 4
units ahead now fade in like a bonnet camera's (FogBeamProjection.h, tests/fog_beam_scene_matrix.cpp).
Also looked at, with forced weather: heavy rain (Subaru), heavy rain with a cracked windscreen (Focus), heavy snow (Lancer)
and 22:00 on France 1 (Subaru). Not checked: OpenGL on screen. Cost on the M2, France 1, Subaru cockpit, two
runs each: median frame 11.05 -> 11.45 ms (87 -> 83 fps).
Split screen (arcade 1, two players set up as the menu does, chase views) and a six-car arcade race also ran with the new look:
nothing wrong seen. Not seen: rain or a cockpit in split screen, heavy damage. With a temporary
shove the Subaru rolled on France 1 and arcade 1, chase and cockpit views: cabin whole, but too little damage to crack the glass.
# France 1's round trees and Finland 1's firs no longer look turned on a lathe (24 December 2026)

Owner report on France 1 ("still kinda edgy"). tre_md1, tre_md4 (frahit) and tre_fir1 (finhit), the three first reviewed mappings,
kept the first generation's shell under --all-trees: a stack of discs with the leaves smeared round it. They are now volume trees like
the others (convert.py; 2,864 -> 292, 2,992 -> 172, 3,632 -> 156 triangles). Without --all-trees the reviewed shell is unchanged.
Scenery packs are rebuilt at the next start. Looked at: old and new from four angles; France 1 at 160 points, three spots compared.
Not looked at in the game: Finland 1.
Still open from the same report: some inside corners of bends stay angular
(turns over 60 degrees are left alone), zigzag grass edge under roadside trees.
# Banks beside the road are rounded (24 December 2026)

--bank-rounding 0|1 (video.bank_rounding), on by default on macOS, Windows and iPhone/iPad. Visual only. game/BankRounding.h turns every original
ground triangle within about 45 m of the road into a cubic height patch: corners stay, a bank leaves the verge and meets the field
above at their slope (soft foot, round top), nothing moves on the road or its edge, at walls, open edges or folds over 80 degrees.
At most 0.4 m on steep banks, a few centimetres on ground flat enough to drive on. Drawn through RoadCrest::Displace, so trees, baked
shadows, marks and cars follow; tests/road_crest_parity.py covers it. Cuts follow banks to 4 cm and crests still to 1 cm; when a
model gets too large the banks are loosened first.
The 65,000 triangle cap of Displace was caution, not a limit of the format (32-bit count): now 100,000, which also gives France 1's
crests their full smoothness (50,927 -> 74,850 triangles without banks). With banks: France 1 83,953, eight stages measured 64,537 to
90,411. Extra load time on the M2: 0.1 to 1.5 s (Greece 4 and UK 3 the slowest). Tests: tests/bank_rounding.cpp.
Looked at: France 1 (54 points) and nine points each on Finland 4, Greece 4, Italy 5, UK 3, Australia 5, Sweden 4, Kenya 3 and arcade 1:
no gaps, walls straight. Frame rate on the M2, France 1 demo, on and off alternating: 107.7-109.6 against 107.7-109.9 fps (one run
of 64.8 with banks on, while an iPad install ran, was not repeatable). Not looked at: driving up a bank.
WRONG, corrected 25 December: "the angular inside corner in the owner's picture was perspective". The bends really were angular, see the entry
on smoother bends at the top: verge edges lost their curves to the triangle budget and road corners were short arcs between straight pieces.
# Windows: prepared 3D trees and spectators were rejected for their path separators (24 December 2026)

convert.py wrote manifest paths with the system's separator; the game refuses a backslash (SafePath), so no tree or spectator of a pack
prepared on Windows was used. Second cause after the line ends (PR #485). Paths are now written with forward slashes everywhere;
test_convert.py checks every manifest path against the game's rule. Found by a new test failing on Windows CI. Still true: nobody
has seen the game on a real Windows PC.
# iPad driving: two thumbs, four controls, direct steering (24 December 2026)

Owner, after driving on the iPad: smooth frame rate, controls very sluggish, one hand should steer. New floating layout, their proposal:
steering thumb left/right = steer, down = brake; pedal thumb up = accelerate, down = brake, sideways either way = handbrake. All four at
once. TouchLayout.cpp; the old brake circle's states are gone, the classic pads are unchanged.
The lag had three parts: 17 mm of travel to full lock (now 12), the gamepad stick curve (60% of the travel gives 41% of the lock at
speed) and eased wheels. Touch now uses the game's direct steering mode (steeringInputMode 2) with a mild curve of its own; physics
untouched. Options > Touch controls: Steering travel short/medium/long, Steering response direct/eased.
The visual upgrades of macOS and Windows are now on by default on iPhone/iPad (kDesktopLook). Prepared packs (3D trees) still need a
computer and are not used there. NOT driven on the iPad yet: feel, frame rate with the new look.
# iPad: a name can be typed by tapping the letters (24 December 2026)

Owner report: the name screen only gave AAA and "end" could not be reached. A tap pressed Return on the selected letter, wherever
it landed. The two name screens now ask for taps with their place (Input_WantTouchTaps / Input_TakeTouchTap), look the letter up
(game/NameGrid.h, the drawing's own spacing) and press Return on it; a tap beside the letters does nothing. Other menus are as before:
swipe to select, tap anywhere to accept. tests/touch_name_entry.cpp runs real finger events through both screens, with
Platform_SetTestTabletScreen standing in for the tablet's window. Android has its own text bar and is not affected.
# Windscreen dirt no longer depends on the cracks option (24 December 2026)

With video.windshield_crack_overlay 0 a cockpit without its own glass part (all shipped ones) gave its windscreen up at set-up, so
the dirt and its wiping went too. The window is now kept; the crack pane checks the option itself. tests/cockpit_draw.cpp.
# No dust cloud in rain (24 December 2026)

video.dust_plume trailed a dry cloud in heavy rain. DustPlume_RisesInRain thins the puffs with view 0's rain strength (the
original thins its own wheel particles the same way), none from half strength up; chips and mud are unchanged, snowfall has no
effect. tests/particle_draw.cpp drives CarEffect_UpdateWheelSurfaceParticles. The mud on the bodywork (body_dirt) is unchanged.
Forced weather was looked at natively with a temporary hook: heavy rain and snow, cockpit and outside, no other fault seen.
# Every stage photographed; headlights from behind no longer drawn in the sky (24 December 2026)

--capture-stage reached stages 0-5 only, so the earlier "all 48 stages" survey had missed stages 7-10 of each country, the special
stages and the arcade circuits. It now takes 0-7:0-10, 8:10-11 (Japan) and 9:0-7 (arcade). All 46 others toured, 9 pictures each,
macOS Metal, 3D look on: no holes in road or ground seen, 3D trees and crowds present. Between the pictures nothing was checked.
Japan 12 is a 488 unit strip to a palace gate with nothing beside it; same in the original graphics.
Found: Kenya 8's start showed two cones of light in the sky, the headlights of the car parked 19 units behind the camera.
FogBeamProjection.h now fades lamps from 4 to 8 units behind the camera (tests/fog_beam_scene_matrix.cpp).
# Desktop look on by default on macOS and Windows (23 December 2026)

Owner decision: the visual upgrades already used in the owner's own launch line are defaults on macOS and
Windows: road_crest_rounding, cockpit_cabin_hull, cockpit_full_interior, generic_strips, spectator_react,
particle_light. Table kDesktopDefaults in src/platform/tuned_defaults.h; the ini and the command line win.
iPhone/iPad and Android: off for now, wanted on once working builds exist and their frame rate has been seen
(flip kDesktopLook). Linux: off, not looked at. Drawing only; the parity proof is tests/road_crest_parity.py,
which now asks for crests off explicitly, as does stage_lighting.py. --roads round is NOT part of this: it stays
in the --all-mods and --asset-upgrades sets, so a plain Windows start has rounded crests but original corners, and
no 3D strips without prepared textures. Not run on Windows.
# Cockpit view costs about a third less GPU time (23 December 2026)

Same picture, no new options. What changed and what one frame of it costs (M2, 2214x1440, real cockpit frames, offline Metal timing):
- Interior first (src/render/frame_plan.h): in cockpit view the interior's opaque parts write depth before the scenery, then
  everything is drawn in the recorded order, so hidden scenery is not shaded. Parts recorded after the car's first blended,
  depth-writing part (windscreen) are left out: the bonnet scoop would otherwise show wrongly through the glass.
- dof.frag (tunnel vision) and the shadow filter in fixed.frag: tap offsets are constant tables. Tunnel 3.07 -> 1.93 ms.
- fog.frag: pixels too near for visible fog leave at once. 1.12 -> 0.30 ms.
- Sun rays: the 32 steps run at half size, new godRaysComposite.frag blends at full size. 4.66 -> 0.7-1.1 ms. OpenGL: one pass as before.
- Sun glare: no pass while all its depth taps are off screen (0.3-0.5 ms); it changed nothing there. speedstreak.frag 0.80 -> 0.45 ms,
  or 2.04 -> 1.97 ms where the streak shows. The last pass writes the back buffer itself, no copy (0.1 ms).
- The clear before the reflection faces joins the next back buffer pass. The own car's reflections redraw one face per frame from
  inside it (all six in other views and for other cars): its exterior glass reached at most a few pixels there.
Frame times, owner settings, 3000 frames per run, base and new alternating, in a local test build WITHOUT the final MetalFX scaling and
present (about 2.1 ms on both sides), median/p95 ms. The Mac was NOT quiet for all of them (other processes 10-300% CPU):
- Kenya 5:2 cockpit: base 11.6/16.5, 12.2/18.4, 14.3/24.1, 13.9/20.5; new 9.0/10.3, 9.1/10.6, 9.4/11.6, 10.0/12.3, 9.0/10.3.
- Kenya 5:2 demo cameras: base 6.5/10.5, 6.5/10.6, 6.5/10.6; new 5.9/8.2, 5.9/7.9, 5.9/8.2. France 2:0 cockpit, one run each: 11.9/16.1, 9.4/11.6.
With the normal present macOS held most runs at 60 Hz, base and new alike: frames over 20 ms fell from 7-8% to about 1% (Kenya cockpit).
Pixels, both ways drawn in the same frame: scene and depth equal in 60 frames (4 cars, 3 stages, cockpit and demo cameras) but for
single pixels at 1/255. Post passes, old and new shader on dumped frames: fog and streak at most 1/255, glare 0, tunnel 8/255 on
isolated pixels (at most 0.04% differ at all), sun rays 1/255 (3/255 on a made-up brighter sky).
Not checked: split screen, headlights at night, replay cockpit, a broken windscreen, Vulkan, OpenGL on screen.
The windscreen glass wrote depth here; fixed in the entry on fog behind the windscreen.
The Mac was reset by its watchdog at 19:56 while a base/new batch ran and the Mac kept falling asleep. Cause not proven. Still one submit
and one drawable wait per frame, no new fences. About 40 guarded runs after it: no reset, no GPU error logged.
# iPad touch driving: gradual, with pause, camera and gears (23 December 2026)

A review found that touch could not pause or leave a stage, that 1 mm of thumb travel gave full steering
(5% of a deflection pressed an arrow key), that a thumb past the circle had to come all the way back, and that
gears and camera were missing. AccumulateTouch now gives analog values and counts as an axis, with the
gamepad's smoothed steering (Input_IsSmoothSteering); physics untouched. TouchControls::SetScreen makes both axes
count in short edges and keeps the small buttons inside the picture. FollowThumb moves the anchor per axis.
Buttons: roles after ROLE_FIRST_SMALL_BUTTON, TouchPadView kinds 6-9, drawn by TouchOverlay_FillButtonBGRA. Race.cpp
reports the manual gearbox each step (Input_SetTouchGears). Info-iOS.plist had UILaunchScreen_Generation, which is a
build setting and not a plist key: now UILaunchScreen, or iOS would run the app in a smaller compatibility size.
Found by running it in the simulator (iPad Air 5, iOS 26.3): the overlay was gated on s_raceWorld, which the game
clears before the HUD, so no pad was ever drawn (now s_frameHasRaceWorld); the movie rectangle is in the game's
virtual screen, not picture pixels, so taps to skip only counted in the top left (screenWidth/Height added).
Simulator route: SDL_GPU refuses the simulator's GPU; a scratch copy of SDL with hasHardwareSupport = true for iOS runs
the game well enough for menus and a stage. simctl install hangs until macOS lets CoreSimulator read Documents.
Seen working there: movies, menus, name entry, driving, both circles, camera, pause/back, manual gears.
Details: docs/mobile/ios-touch-navigation.md. Feel, sizes and fps on a real iPad: UNVERIFIED.

# Windscreen dirt and cracks on the cockpit's own glass (23 December 2026)

Owner reports: dirt and cracks showed above the windscreen's upper rim with a hard diagonal edge, dirt should
be left where wipers do not reach, side glass ended mid-window. Cause of the first two: both were drawn on the
exterior model's front window, which stands in front of the cockpit's headliner and lacks part of its inner
faces on some cars. Now WgCockpitWindscreen (WindshieldGlass.cpp) uses the cockpit model's own windscreen:
largest connected sheet of node 0x19 glass (CabinInterior::Windscreen), moved to the exterior glass node's space
through local matrices, so the dirt map, wiper blades and frame keep one space. Fallback: the exterior pane.
Crack UVs are a least-squares plane map of the exterior triangles' UVs (WindshieldCrackPane::FitMap).
Dirt look (game/WindshieldPaint.h, `--windshield-dirt-fine`, default 1, 0 = old blobs): 384x256 picture from the
96x64 map, small splashes over a thin film. The swept area is traced once per stage by posing the car's own wipers
through a full stroke (CarInterior_PoseWiper, node matrix restored); inside it only 15% of the dirt shows, also
with the wipers off, and a ridge lies along the fans. The map, spatter and wiping logic are unchanged.
--cockpit-full-interior also continues the side glass rearward and mirrors it, and its parts now keep the
lighting mode already set (mesh flag 0x20) as the original interior does.
Native (Metal, Kenya 5:2): dirt in 14 different cockpits, all found their windscreen, 36-64% swept. Cracks forced
on in Subaru, Lancer, Mini and Puma. The final lighting change was looked at on the Subaru only. Not checked:
real damage in a race with the new pane, rain, split screen, FPS. Left: a faint edge in the Subaru side window
(probably the exterior side window, drawn too); side window cracks still use the exterior panes; the Stratos
camera looks over its roof and shows little of the glass.

# Shared vertex buffers grow past the original 100 (23 December 2026)

Found with --capture-tour on Finland 1 with --road-crest-rounding 1: holes in the road and stray ground.
Stage meshes live in shared buffers of 2000 vertices. The original has 100 and, when they are full, silently
draws the mesh from buffer 0. Now up to 1000 exist, the ones past 100 created on demand (Mesh_UploadVertices)
and logged ("vertex buffers: stage needs more than the original 100"). Headless survey of 84 rally stages at
the owner's detail settings: original roads and --roads round never need more; crest rounding does on 19
(FIN01/02/04-09, AUS03/04/07, ITA02/05/07/09/10, UK06/09/10), at most 130. At the default detail nothing
overflows, so a survey must use high detail. Native: Finland 1 tour, 12 pictures, clean. The other 18 stages
were not looked at. Arcade and challenge stages: see the entry on photographing every stage.

# Stage tour capture: pictures of any stage (23 December 2026)

`--attract-capture DIR --capture-stage C:S --capture-tour N` saves N stills along the route of any stage and quits
(docs/ATTRACT-CAPTURE.md). The attract demo ended at once on most stages because `Replay_LoadSelectedRun` found no
Game/DemoRuns file: with no stream playing, `Race_LeaveAndFadeOut` takes the demo for finished. In a tour no replay
is loaded and that check waits for the last picture. The replay free camera's pose is written every frame after the
simulation step (`View_SetTourPose`); height = collision ground + drawn road offset + 1.8. No physics changes.
Verified natively (Metal, M2, 12 shots each): Finland 0:0, Greece 1:0, UK 7:0, Sweden 3:0; on the road, facing along
it, scenery loaded, 40-47 s per stage. The plain demo capture (Sweden 3:0) still works.
Not verified: other stages, OpenGL/Vulkan, Windows/Linux runs, split levels (bridges) in the game.
Seen in the pictures, NOT fixed here: Finland 0:0 with `--road-crest-rounding 1` has broken road at the start (shot 0)
and missing road and ground at 3620 m (shot 8). Both are gone with crest rounding off; shot 8 also breaks with
`--roads original`. Cause not found.

# Complete cockpit interior: passenger door, pillar, roof (23 December 2026)

`--cockpit-full-interior 1` (`video.cockpit_full_interior`, default 0, not in --all-mods). The owner judged
the cabin hull alone still not good: it fills holes with flat grey body panels. Every shipped cockpit model
(14 distinct shapes, 22 cars, left- and right-hand drive) has a door, pillar and roof rail on the driver's
side only and ends behind the wheel. game/CabinInterior.h mirrors the driver-side trim to the passenger side
where that is empty and continues doors, rail, roof and floor rearward, with the interior's own textures,
normals and lighting mode. Drawn between the interior and the hull's depth pass; use both options together.
The roof steps up 0.12 behind its front edge: the Puma's camera is so close under it that the near plane
cut a flat panel open. Node type 0x18 (see-through sun strip) must never be copied.
Verified natively (Metal, Kenya 5:2 demo forced into cockpit view by a local test patch, not committed): one
frame each of all 22 cars; Subaru, Lancer, SEAT, Lancia, Stratos and Puma against the option off. The last
roof change was re-checked on six cars. Not checked: night, split screen, damage, eye shift, other stages.
Original quirks left alone: the Stratos camera sees over its roof, a grey panel in the SEAT's side window.

# Closed ends and grounded feet for 3D hedges and forest strips (23 December 2026)

Where a row of strips stopped, `--generic-strips` showed its layers as open slices and `--strip-hedge` showed
black slabs (between every two cards, too); body layers kept the card's heights and hung in the air where the
ground falls away. New game/StripSite.h, read-only over the stage's own temp.sht and the temp.c3d that will be
drawn (Race_LoadStageModel -> SceneryPack_SetStripStage; rounded roads and crests included):
- Posts: ends within 0.35 units in plan, with overlapping heights, whose cards go on in another direction and
  whose bodies are not on opposite sides, are one row. Both bodies end on one mitred line, nothing is closed.
- Free ends: layers draw in (quarter round) and the card's foliage, mirrored at the post, runs round to the back
  layer. Rows whose road side flips at a post end there. Separate-tree cards are closed by their blades.
- Feet: the ground is walked outwards from the card (bridges and lower levels are not mistaken for it), sampled
  along the card too. Drop at most 5 units and the card's height; stretch over 25% lowers the top instead; at a
  cliff the body gets thinner (0.7, 0.45, 0.25 of its depth). Offsets never pass 4 units nor near the road.
- Hedge body (fin01) and brush walls (gre01) use the same places. The walls' back layers also hung at 5-22% of
  their height by construction; fixed when placed. Without the stage files every body is as before.
Offline, C++ code on all 94 hi stages, original roads: 134,626 bodies; 23,919 open ends on solid cards -> 0
(17,219 on separate-tree cards unchanged by design); feet over 0.1 above the ground 22,583 -> 110, over 0.3
11,614 -> 21. Worst left: jap12 (25.6, cards round a platform over a far lower floor), then gre07 (5.5); 8,509
bodies have no drawn ground behind them and keep the card's height. fin01/gre01/swe01/ken03: at most 2 each over
0.1. Reading the stage and pairing posts: at most 44 ms per stage.
Cost: static vertex buffer per part (relit cards go through the scratch until colours settle), one winding where
faces are not culled, middle layers left out past 45 body depths, no body in car reflections, and the body drawn
AFTER its card (SceneryPack_DrawBehindPart): strips draw alpha tested, depth written, unblended, so the picture is
the same and hidden body pixels are not shaded.
FPS and memory of the final build: NOT MEASURED (other builds and games ran on the Mac). To do on a quiet machine:
base against this build, `--generic-strips 1`, Sweden 3:0 and Kenya 5:2. By size: under 3 MB of vertices on swe01
(CPU and GPU copy together) plus about 1-2 MB of kept ground.
Tests: strip_site (new), strip_volume, strip_hedge, scenery_generic_strip_integration, gre01.
VERIFIED natively (Metal, attract captures): Sweden 3:0 with crests off and on (254/254 parts, 827 of 827 cards
placed, 38 free ends closed) and Kenya 5:2: no holes, gaps or missing cards against main at the same moments.
UNVERIFIED natively: a closed free end seen up close (none comes near the demo cameras), fin01's hedge body and gre01's
walls (no usable demo). Those were looked at on before/after software sheets made from the real C++ output only.

# Rounded road crests and dips, drawing only (23 December 2026)

`--road-crest-rounding 1` (`video.road_crest_rounding`, default 0, in no preset). Works with
`--roads round` or original roads, not with the road packs. Collision, route, AI and replays keep the
original facets (owner: physics must not change).
Field (game/RoadCrest.h): along the stage's `.cat` route the road height is smoothed per lane over
+-5 m; offset = smoothed - original, full across the road, fading out over 3 m of verge. The default is
the balanced shape (part of the cut given back beside the crest). Cap 0.10 m: a larger crest is scaled
down as a whole, a clipped curve would show the corner again. No offset at gaps, bridges, steps, route
ends or where two legs of the route are close. Facets are bisected (longest edge first, shared edges
alike) until they follow the curve within 1 cm. Meshes near the 2000-vertex limit stay coarser (16 stages).
All 94 hi stages, 377 km of route, on top of --roads round: |offset| p50 0.3, p95 2.4, p99 4.5, max
10.0 cm; per crest/dip p50 1.3, p90 3.8, p99 8.1 cm. Pure cutting (balance 0) was p95 3.9 and p90 6.3 cm
per crest. Slope change over 2 m p99 0.043 -> 0.022. Triangles x1.6 on top of the rounding. Extra load
time worst 1.8 s. 97% of the route is covered; the low coverage of uk01/uk04 (17%), ken03, uk06 and uk08 was
the road texture pattern (entry below). Left low: jap11 72%, uk11 77%, gre11 80%.
Drawing (game/RoadCrestDraw.*): one sampler over the moved triangles. It fades from full at 0.25 m above
the ground to none at 1.5 m, so take-off and landing cannot pop. Consumers:
- Car (opponents and ghosts alike): each tyre takes the offset under it, the body the average over a car
  length; the drawn suspension takes the rest (p99 3.1 cm, bounded at 7 cm). Tyre to drawn road p99
  0.0 mm, max 1.7 cm (without it p99 4.4, max 9.8 cm). The body only shifts, it is not pitched. Written to
  scene nodes only; taken off again before every simulation step.
- Car shadow and wheel patches, tyre marks, particles, dust volume, rain splashes, knocked-over objects,
  parts that came off, camera-facing scenery, world-space strips (vertex buffer copy only), and the baked
  tree shadows (re-cut along the new facets: they sit only 1 cm above the ground).
- Cameras that ride with the car (cockpit, bonnet, chase) take the body's averaged offset, so the car stays
  still in the frame and the cockpit stays around the eye. Trackside, drone and free cameras stay put.
- 3D bodies that packs build on strips (--generic-strips, --strip-hedge, --brush-volume, strip relief, tree
  rows) use their card's own offsets, so body and card move together.
- Long cards are straight between their corners while the ground curves: 1,199 strips would have hung over
  2 cm in the air mid-card. `Footing` lowers such corners per plan position over all of temp.obj/temp.sht, so
  panels sharing a post stay joined. Now 2 of 26,882 strips float over 2 cm (max 3.1 cm). The price: 329
  strips stand over 5 cm deeper in the ground at some point than before (max 13.4 cm).
- Baked shadows are cut only where the ground under them moved unevenly, and more coarsely when a zone would
  pass the 2000-vertex limit. (The first version gave up on such zones and lost their shadows, seen in a ken03
  capture.) With --roads round about 2-3% of the baked shadow area is under the ground, the same with crests off.
- Light: glow sprites and the fog/beam light sources hang on the car's nodes and follow (read from the code);
  light pools on the ground take the offset of the ground.
Physics: tests/road_crest_parity.py drives the same scripted run with the flag off, on, and on with
--roads round. Every traced field of every car, damage, RNG and clock is identical over 1,500 ticks in ten
runs: fin01, fin02, gre01, fra01, swe01 alone, the Italy, Greece and Kenya arcade races with six cars, and the
gre11 and swe11 super specials with a CPU opponent. It needs game data (OPENCMR2_BINK_TEST_DATA_DIR), so CI
does not run it; run by hand here. tests/road_crest.cpp covers the geometry, tyres, take-off, shadows and
strip feet; tests/scenery_pack_runtime.cpp that hedge, relief and generic bodies move with their card.
ctest 248/248 on macOS arm64 (1 skipped).
VERIFIED natively: France `2:0`, Sweden `3:0` (also with packs, --generic-strips, --brush-volume and
--strip-hedge) and Kenya `5:2` captures. Kenya was also run in chase and cockpit view with a scratch build that
calls View_SwitchCamera (not committed): over a dip with 4.5 cm of body offset the car stays still in the frame.
UNVERIFIED natively: jumps, motion as opposed to stills, split screen, rain, headlights at night, FPS.
# Round roads: hairpin outsides, and the dirt roads of five stages (23 December 2026)

Two reasons corners were still sharp with --roads round, both in game/RoadRounding.h.
1. Outside corners. What held them was not the 0.5 m / 8% width cap (4 of 5,115 corners still over 10
degrees on the 94 hi models) but the height bound (4,114): cutting a corner stretched the verge triangle
into the road, and beside a sloped verge that left the real ground by more than 8 cm, so the cut was
shrunk away. Now the ground beside the road is not touched at all. The strip between the curve and the
old outline is a "ledge": the verge's texture, running on past the old edge, on the original road surface.
Only road faces are re-cut. One surface bound again, 4.5 cm. Then the width cap showed on long-edged
hairpins (gre01: flats with small arcs), so for outside corners it grows with the turn, from 0.5 m / 8% at
15 degrees to 1.0 m / 12% of the road width at 30.
2. The road texture pattern missed the dirt roads M_Gr4/M_GrT4 (uk01, uk04: 79% of the route) and Dt_
(uk06, uk08: 21% and 47%), and mud MR_ and tarmac T_ on ken03 (52%). They are 7-10 m wide between
grass, with their own collision surface (19, 16, 0). The old comment called M_Gr a field; it is not.
Those roads were never rounded. All other hi stages have at least 97% of the route on matched road.
All 188 models at variation 60, before -> after: outline corners over 10 degrees 15,299 (of 66,216) ->
2,914 (of 67,588, more road counted); cramped arcs on outside corners 1,048 with the old cap -> 86.
Overshoot stays 0.000 m at variation 0, 60 and 100. Narrowing p95 0.238 -> 0.268 m, mean 0.072 -> 0.081,
max 0.544 -> 0.940, area 1.08 -> 1.22%. Triangles x2.5 as before, load time slightly lower (mean 0.18 s).
Thin triangles (<3 degrees) 114,599 -> about 836,000: the ledges are long and narrow; they lie flat on the
road and share all their vertices, so no gaps. Each ledge costs two triangles, so some verge edges further
out lose their curve (corridor rounded 318,970 of 468,340; was 339,649 of 465,598). Left sharp: mostly
turns of 60 degrees and more (junction corners).
Tests: tests/road_rounding.cpp was red (pattern names; 60% banks beside the road kept the corners sharp).
ctest 247/247 on macOS arm64 (1 skipped). VERIFIED natively: France `2:0` capture (10 frames, no gaps
or flicker seen in the stills). UNVERIFIED: hairpins and the five dirt-road stages natively.
# Reflection faces and tree card colour: cheaper, same picture (23 December 2026)

Encoder map (video.gpu_pass_log, PR #470), France race frame: B0 upload, R1 shadow, R2 scene,
R3-R8 the six car reflection faces ("scene target 64x64", ~300 commands each before this, the
original cube map re-rendered every frame, game/Graphics.cpp Graphics_RenderNodeCubeMapFaces),
R9 main scene part 1, B10 backdrop copy, R11 main scene, then dust volume/composite, spatial AA,
fog, post, MetalFX.

What the faces draw (the original path): view-mask nodes, sector ground meshes, objects within
20 m (camera-facing ones as the original cards: the 3D tree shells, SceneryPack_Draw, are not
used there), sorted nodes (0 draws seen). Dust is not drawn there. The only scenery-pack geometry
in the faces is the fixed-part relief (FixedStrip, Greece1 brush walls, strip hedge) via
SceneryPack_DrawFixedPart; it stays (removing it would change the reflection) but is computed once.
Every face drew every sector within 272 m although each is a 90 degree view; all six had the same
draw counts (France: 7 mask + ~150 ground + ~155 object draws per face).

Changes (all exact; tests red first):
- SceneryPack_BeginReflectionFaces/End: relief vertices filled at a part's first face draw, drawn
  again byte for byte in the other five. Checking mode (gpu_pass_log, 1 render per 600).
- Gfx_SetOffscreenCull (gfx_core RecordDraw): during the faces, a 3D triangle draw whose vertex
  box is outside one clip plane (8 px margin; near plane z=-w, valid for Metal and GL) is not
  recorded. Static VB range boxes cached per buffer version (erased on destroy); relief copies pass
  their box (Gfx_DrawPrimitiveInBox). video.reflection_cull=0 restores.
- fixed.frag: stage 1 = MODULATE(CURRENT, TFACTOR) / SELECTARG1(CURRENT) (the trees' card colour,
  video.tree_match_lighting) computed directly instead of the general stage-1 path.
- Opt-in, visible: video.reflection_faces_per_frame=1..6 (default 6), faces redrawn in turn.
- Diagnostics (gpu_pass_log): "cube reflection (600 renders ...)" CPU/draws/tris/culled per face,
  "gpu binds (...)" per frame (draws, pipeline binds/distinct, uniform pushes, sampler/VB binds),
  and "scenery at attract capture N" + binds at each attract capture: the same stage moment in
  every run, so counts compare exactly between runs (race-frame logs do not: fps differs).

Numbers (native M2, attract demo, vsync 0, preset run line, scratch user dir). Background CPU was
250-620% (another agent building) so frame intervals are noise; GPU is per frame, divided by the
same frame's MetalFX_Scale (fixed work; cancels the GPU clock), from Metal System Trace (5 s):

| | before | after |
|---|---|---|
| France 2:0 reflection CPU per frame (quietest A/B, mean of 600-render windows) | 2.62 ms | 1.25 ms (relief copy alone 1.28) |
| France 2:0 sample: main-thread samples in the cube function (6.7 s) | 1427 | 825 |
| France 2:0 reflection draws per frame | ~1860 | ~410-440 (~1300-1520 culled) |
| France 2:0 reflection GPU (x MetalFX_Scale), 3 pairs | 0.42-0.45 | 0.27-0.31 (about -35%; ~0.83 -> ~0.5 ms) |
| France 2:0 geometry upload GPU (x MFX), one pair | 0.32 | 0.22 |
| France 2:0 reflection GPU, faces_per_frame=2 (opt-in) | 0.45 | 0.12 (-74%) |
| Sweden 3:0 reflection draws per frame | ~1400-1600 | ~260-290 |
| Sweden 3:0 reflection GPU (x MFX), 2 pairs | 0.34 | 0.19-0.20 (about -43%) |
| Sweden 3:0 reflection CPU (no relief there) | 0.40 ms | 0.40 ms (noise) |
| Sweden 3:0 main scene GPU (x MFX) tree_match_lighting on / off, old shader | 4.30 / 3.63 | 3.82 / 3.79 |

Tree-match-lighting (Sweden, attract-capture counts on vs off): same tree shell draws, same fitted
meshes (27/25 at the start, 52/52 later), same pipelines (13), same vertex pushes and vertex buffer
binds; only fragment uniform pushes differ (+60-150 per frame, one texture factor per tree).
Variants (main scene x MFX): constant factor, so no extra pushes, 4.37 (as on); no stage-1 factor
3.80 (as off). Cause: the uber-shader's general stage-1 path per tree fragment. RULED OUT:
batching/instancing (none exists, draws equal), unique fitted meshes from the #465/#468 lit fit key,
fragment uniform pushes, and (earlier session) vertex lighting and the stage-1 tex1 fetch.

VERIFIED natively: reflection counts above; relief copy checks 1535-3550 per France run, 0
differed. ctest 248/248 (inrace_font_glyphs skipped as before). GL pixel harnesses on this Mac
(OpenGL 4.1 over Metal): tests/offscreen_cull_render.py, 4000 triangles at the face projection,
cull on vs off 0 of 4096 pixels differ (1699 culled; a margin 2 px inside the edge fails);
tests/stage1_factor_render.py, fast vs general path 0 of 12288 differ (a 0.1% change fails).
UNVERIFIED natively: pixel identity of culling and of the fast path on Metal (no deterministic
native frame: attract captures differ run to run even for one binary); look of
reflection_faces_per_frame < 6. Next: if CPU matters more, the relief's first-face fill (~300
samples) and SceneryPack_DrawFixedPart's per-call Stem()/option reads are what is left.

# Round roads: the visible road is never wider than the real one (23 December 2026)

Owner rule: err towards the road looking narrower. Grip comes from the collision triangle, and the
old curve ran through the original outline corners, so on the outside of bends it drew road over
grass. Checked against every stage's HPC (188 hi/lo models, variation 60): 44.7% of the outline lay
outside the original road, p95 0.241 m, max 1.255 m, 89,401 m2; 92% of those samples were on another
collision surface than the road beside them. Now 0.000 m and 0 m2 on all 188, at variation 0, 60 and 100.
How (game/RoadRounding.h): an outside corner's vertex moves toward the road (quadratic Bezier arc with
the old corner as control point, in every mesh that shares it); an inside corner keeps its vertex and
the curve bulges into the road; outline wobble only eats into the road. Offsets are never negative, so
a point cannot leave the road. Points sit at equal shares of the curve's own turn. Curve narrowing per
side: at most 0.5 m and 8% of the local road width, plus up to 0.08 m x variation of wobble. Measured at
60: p95 0.238 m, max 0.544 m, mean 0.072 m, 1.08% of the road area (before: p95 0.175, max 1.071, 0.50%).
Not moved: corners at open, folded or multiply shared mesh edges, junction tips (not exactly two
outline edges) and turns over 60 degrees; their edges stay on or inside the old line.
Road against road (tarmac/gravel, `kind 2`) and rows inside one road (`kind 3`) keep the curve through
the corners: both sides are road, so neither direction is safer. Verge/grass edges are unchanged.
Surface tolerance is still 4.5 cm on the road, now 8 cm on ground triangles: the verge reaches into the
cut corner, and with 4.5 cm many corners on sloped verges stayed sharp. Outline corners still over 10
degrees: 66,216 in the originals, 15,829 with the old curve, 15,299 now. Mean turn 10.4 -> 2.7. Same
triangle count (x2.49); slivers (<3 degrees) 97,585 -> 114,599. Load cost no higher than before.
Tests: tests/road_rounding.cpp was red (overshoot) and now checks overshoot, narrowing bound, cut
corners, stitching and roundness for shoulders/lanes, variation 0/60/100, three stage seeds. The probe
(`road_rounding_probe`, tests/road_plan_metrics.h) reports overshoot/narrowing, fails over 1 cm of
overshoot, and `--hpc DIR` compares collision surfaces. ctest 247/247 on macOS arm64 (1 skipped).
VERIFIED natively (France `2:0` attract capture, before/after): 503 corners cut, bends look round, no
gaps seen in 10 frames. UNVERIFIED: other countries natively, the owner's view of the new look.
# Finland1 and Greece1 leftover strips (23 December 2026)

Stacked on the generic-strips coverage PR. strip_inventory.py plus a per-part hash check found:
fin01 temp.sht holds only hashed `tresh*` strips (786 parts, all in FixedStripSources), handled
by the strip hedge (`--strip-hedge`, all-mods): 2,209 quads extruded with the wide side test,
222 far/side-on left as relief. gre01: Gre01BrushSources pins 38 parts, but only 17 are single
quads (the brush path declines the 21 with 8-24 vertices), and ~700 more `bsh_sh1*`/`tre_s1_*`
parts (1,846 quads) are unhashed and matched no path at all, so most of gre01's roadside brush
was flat in every mode. Changes: strip hedge and brush volume use AwayFromRoadClear (fin01
2,431/2,432 quads; gre01 walls 13 -> 17); gre01's row gains kGenericStrips; France1Textures
marks a ground-row source as a strip cutout when its hash and output are in
StripCutoutSources; SceneryPack_DrawFixedPart runs generic-only on stages without kBrushWalls,
and on gre01 adds the generic body to any strip cutout part the reviewed fixed/brush paths
did not draw. Tests red first: scenery_strip_integration (hedge 500 units from the route is
extruded, away from it), new scenery_gre01_generic_integration (hashed strip keeps its relief
on a stage with both rows; unhashed bsh_sh1a/tre_s1_b get the body; gates), stage_gates (gre01
features). ctest 246/246 on macOS arm64.
VERIFIED natively: gre01 attract capture (`1:0`, demo ends at once) logs `generic strip volume
active bsh_sh1a`, 12/12 strip parts drawn with volume in the frames it rendered, so the strip
marking of gre01's own sources works. UNVERIFIED: fin01/gre01 look and FPS (no demo replay),
the all-mods look change on both stages.
# Generic strips: nearly every strip and hedge quad gets a body (23 December 2026)

`--generic-strips 1` (default off, not in all-mods; flag unchanged) covered about half the
strip quads. New tools/scenery-patch/strip_inventory.py mirrors the runtime rules offline over
every stage (numbers only) and found why the rest stayed flat: (1) strip_rollout.py's stage
pattern was `[a-z]{3}\d\d`, so uk01-uk11 had no kGenericStrips rows (only cha08 used UK cards);
(2) fin02-10 `tresbg1*/tresfg1*` forest strips and `bsht1a-e` brush rows were not strip cutouts;
(3) ~30% of quads are trapezoids (bottom edge follows the ground; four corners on one vertical
plane but not an affine parallelogram), which ScenerySourceFit refused; (4) Australian hedges
are 1.0-1.5 units tall (min was 1.5); (5) the strict 60-unit facing test left far and side-on
cards flat. Fixes: regex `[a-z]{2,3}\d\d`, tresbg/tresfg in EXISTING_STRIP, 'fin' bsht1a-e
in REVIEWED (215 generic rows, 91 stage rows); FitQuad takes both vertical edges, min height 0.9,
bottom corners within 0.25 x width of the top edge's vertical plane; new
BrushRelief::AwayFromRoadClear (strict, wide, then any side whose middle and ends never come
nearer a road point or stay >= 25 units from all of them; a road close on both sides, or the
route in the card's own plane (equal gain both ways), declines).
Offline, hi archives: per country 92-100% of strip quads get a body (before 22-65%, UK 0%).
Tests red first: strip_volume (far, side-on, trapezoid, bent, 1-unit hedge accepted; folded,
leaning, roads on both sides refused; no body vertex nearer the road than the card),
brush_relief (AwayFromRoadClear), stage_gates (uk01/uk11/UK07 rows), test_uprez_prepare,
new test_strip_inventory (mirror = C++ cases). ctest 245/245 on macOS arm64.
VERIFIED natively (Metal, attract capture, scratch user dir, `--asset-upgrades --generic-strips 1`):
swe01 254/254 strip parts with volume, 827 quads; ken03 233/233 parts, 697 quads; both equal the
offline mirror's counts exactly. Sweden forest looks layered, no floating layers seen in 7 shots.
UNVERIFIED: FPS (another agent was measuring on the machine), UK/Australia/Italy/Finland 02-10/
Greece/Japan look (no demo replay), floating layer bottoms on ground falling away behind sparse cards.
Software contact sheets (scratch only) reviewed for uk01, aus03, fin03, gre04, ken04.
# GPU encoder names in video.gpu_pass_log and Metal labels (23 December 2026)

Goal: name every encoder Metal System Trace shows (~22 per France race frame: B0, R1-R8 small,
R9 1.5-1.9 ms, B10, R11 main scene, dust R13-R15, post, MetalFX) to find the heavy R9 and the
1-in-500 France spike after an upload-only blit command buffer. All SDL_GPU command buffers and
encoders in src/render/gfx_gpu.cpp now go through one helper block (`// gpu-encoder-helpers`):
AcquireCommandBuffer(name), BeginRenderPass, BeginCopyPass, Blit (SDL_BlitGPUTexture opens its own
render encoder) and MetalFXPresent. tests/gpu_encoder_labels.py (red first) fails on any raw
SDL_BeginGPU*Pass/SDL_BlitGPUTexture/SDL_AcquireGPUCommandBuffer/metalFXBlit outside the block or
outside gfx_gpu.cpp. cmake/metalfx/patch_sdl.py gains a second, independently marked stage
(`OPENCMR2_METAL_LABELS`, applied to already-MetalFX-patched trees too; CMAKE_CONFIGURE_DEPENDS on
the patch): `OpenCMR2.MetalLabel(cmd, what, label)` sets MTLCommandBuffer.label (what 0) or the open
encoder's label, else queues it for the next encoder (render/blit/compute creation all consume it).
MetalFX's own encoders cannot be labelled; a command-buffer debug group "MetalFX spatial scaler"
brackets them and the log prints them as unnumbered `X=`. Scene passes are named with their first
command index ("scene back buffer from command 3"). Pipeline names gained temporal AA, clouds,
sun glare (were "post-process"). Log format: `gpu passes (Metal encoders in order, frame F, race
frame N): | cmd buffer 0 "frame": B0=upload geometry R1=shadow map ...`.

VERIFIED: ctest 245/245; patch applied to pristine 3.4.18 and to a MetalFX-only tree gives the same
file, and is idempotent. One native France attract run (2:0, vsync 0): the log printed at frames
600/3000/6000, all three the SAME 5-encoder non-race frame (B0 upload geometry, R1 shadow map, R2/R3
scene back buffer, R4 present blit) - uncapped, 6000 frames passed before the race. That is why the
old log showed only 4 passes. Fixed after that run: logs at frame 600 and race frames 600 and 3000.
UNVERIFIED natively: the race-frame log (the ~22 names), the labels in xctrace/Metal System Trace.
Next: run with video.gpu_pass_log=1 on France, map R9 by name; record xctrace and check labels.

# Round roads: interior road rows (23 December 2026)

Follow-up to the shoulder/verge entry below (branch stacked on it). Edges
between two road triangles of the same texture (kind 3) now bend when they
are longitudinal: within 35 degrees of the nearest road outline edge (40 m
search, 20 m grid) and continuing smoothly (< 25 degrees) into another such
edge at both ends, length >= 3 m. Diagonals and cross edges never qualify,
so the road texture only bends along its rows. The same "longitudinal" test
now gates the wobble: tile seams across the verge or the road (Finland's
checkerboard verges) no longer wobble, which frees budget. Budget tier order:
far wobble, far curves, near wobble, interior rows, verge curves, outline.
`Options::interiorRows` (default on); Stats::interiorEdges/interiorRounded;
probe prints interior=, --no-interior. tests/road_rounding.cpp was red
(no Stats::interiorEdges/Options::interiorRows); new two-lane bend: centre
row gains points off the old straight rows, cover exact, on ground, none
with interiorRows off. Offline 188/188 OK at variation 0 and 60. Hi totals
at 60: outline 93338/93536, corridor 170081/233816 (some far verge edges
give way to rows within the 2.5x budget), interior 18975 rows rounded of
202016 same-texture road edges (most are diagonals and cross edges and stay),
mean outline turn 10.4 -> 3.0, worst surface deviation 0.045 m, triangles
x2.49. Stages whose roads are one triangle column per texture (fin01, ken02)
have no interior rows; Greece and the UK do. UNVERIFIED native look.
# Round roads: shoulder/verge edges, natural variation, polygon cuts (23 December 2026)

Owner (Finland replay, chase view): "corners still appear kinda sharp ... make
em appear more natural, not the same smooth shape every time". The kink in
the shot was the dirt shoulder against the grass, which #440 never touched.
game/RoadRounding.h now rounds every texture boundary of the road corridor:
road/ground (outline, kind 0), boundaries between two non-road textures up to
`Options::corridorRings` (3) triangle rings from the road (shoulder, verge,
grass edges; kind 1) and between two road textures (kind 2, curve only).
Chains follow one kind; at a branch the smallest turn under 60 degrees
continues. Variation (`video.road_round_variation`, `--road-round-variation`,
default 60, read by CurvedRoad_Begin): per-corner tension 1 +- 0.45v (hash of
stage id and vertex position), wobble of 0.08 m (outline) / 0.3 m (corridor)
times v from 2D value noise (14 m wavelength) windowed by sin(pi s), and apex
wear (shoulder/grass bulge on the inside of bends cut by up to 0.9v, never
reversed so the corner stays round). Same stage id = same shape (hi/lo too).
Points may now sit on any flat triangle around the edge's ends; each face with
split edges is cut as a polygon by a max-min-angle DP over valid diagonals,
and two same-record faces in one mesh may be cut together as a strip.
Every cut is checked: simple polygon, all triangles keep the plan
orientation, no overlap with any triangle around it, and the surface within
4.5 cm of the original triangles (centroid and edge midpoints). A failing
face shrinks its edges' offsets by 0.7 per round, then straightens them.
Same-side folded edge pairs (same winding, same side) are now skipped; #440's
check missed them. Budgets: < 2000 vertices per mesh (each distinct end pair
counted), triangles <= min(65000, 2.5x + 4000), trimmed far wobble first,
then far curves, near wobble, verge curves, the outline last.
Tests: tests/road_rounding.cpp was red (no Options::variation /
Stats::corridorEdges). New: shoulder strips on a 90 degree bend, both
boundaries rounded with and without variation, exact cover (abs area), no
cracks or flips, on the ground; variation deterministic, case-insensitive,
different per stage and from plain; corridorRings 0 = outline only; strips
fatter than single-face cuts. tests/enhancements.cpp pins the CLI option.
tests/road_rounding_probe gains --variation/--outline-only/--no-merge and a
surface check (fails past 5 cm) and sliver count. Offline over all 188 local
hi/lo models at variation 0, 60 and 100: 188/188 OK each. Hi models totals at
60: outline 93318/93536 rounded, corridor 191305/233816, mean outline turn
10.4 -> 3.0 degrees, worst surface deviation 0.045 m, slivers (<3 deg)
17532 -> 50155, triangles x2.48 (max 48824). The #440 code under the same
probe: worst sink 0.52 m and lift 3.27 m on steep banks, slivers 75530.
Load cost mean 0.28 s, max 0.55 s (gre01) per stage on the M2. ctest
232/232 on macOS arm64. Previews (scratch only): Finland hairpin and a
Kenya bend, outline and verges visibly round on both sides.
UNVERIFIED: native Metal look, frame time with ~2.5x stage triangles near
the road, z-fighting with decals. Interior rows of one road texture stay
straight; mesh-boundary edges cannot move.
# Round roads: UK pattern (23 December 2026)

`--roads round` skipped the whole UK: the stage ids are `uk01`..`uk11` and
`uki-ch` (cha08), and RoadPattern keyed on three letters with no "uk" entry.
The earlier "164/166" count never included uk01-uk11 because the scratch
extractor only matched three-letter stage stems. RoadPattern now compares a
key of any length; new key "uk": tarmac T_/TL_/TLJ_/TJ_/T32T/T_M/G2T_/tc_/tsr_
(collision surface 0), gravel G_ (15) and mud road M_<digit>/M_so (20).
Verges Gr_G/Gr_M/tw_ (21), mud-grass fields M_Gr (19), grass Gr_ (21-24) and
lakes Lk_ never match. Surface ids come from pairing render and HPC triangles
over every UK hi/lo file; widths from area/perimeter (tarmac 8-16 m, gravel
11 m, mud 10-13 m, 2-6 km long per stage). tests/road_rounding.cpp was red
(line 135, no pattern for uk01) before the entry. Offline probe over all 188
local hi/lo render models (166 + 22 UK): 188 OK, no cracks, flips or off-plane
points; UK mean outline turn 7.7-14.4 -> 2.4-4.2 degrees. UNVERIFIED: native
look on a UK stage.
# UBSan trap build: three undefined-behaviour fixes (23 December 2026)

A clang -fsanitize=undefined -fsanitize-trap=undefined build (what zig cc's
debug safety does; flags: -fno-sanitize=function,vptr plus
tools/sanitizer-ignorelist.txt) trapped in five ctest tests. Fixed, no
behaviour change (same bytes read, same values):
- game/FixedPoint.cpp declared `extern FixVector g_chaseCameraOffsets[4]`
  over the [6] definition in HudDash.cpp and indexed [2 + index] up to 5
  (ChaseCamera_BuildMatrix; fov_dolly_record_view_runtime trapped). Now [6].
  New tests/extern_array_size_lint.py checks every sized extern array in
  game/ against its definition (red on the old declaration; this was the
  only mismatch among 447).
- game/Input.cpp read keys[action] with action 0..9 over BYTE keys[9]
  (AssignUnmappedControllerActions, IsControllerActionBound; enhancements
  trapped). The tenth read is keyNames[0][0], as in the original; it now
  reads the same byte through the record (ControllerKey, static_assert that
  keyNames follows keys).
- tests/motion_blur_uniforms.cpp packed a MotionBlurUniformParams whose
  interiorView was never set (header/rect lanes failed). Value-initialised.
- third_party/enet's offsetof idiom &((ENetProtocolHeader *)0)->sentTime
  trips UBSan's object-size check (net_session, net_frontend): ignorelisted
  for enet's sources, enet untouched.
Under that build ctest is 233/233 (inrace_font_glyphs skipped, needs data).
# Cockpit cabin hull: fill the interior model's open edges (23 December 2026)

Owner: "the inside model isn't extensive enough for when the camera pulls back"
(speed FOV 25, eye shift, camera move). New `video.cockpit_cabin_hull` /
`--cockpit-cabin-hull 0|1`, default 0, not in --all-mods. Generic for every car:
the car's own exterior part meshes (CarPartSet, damage-deformed) drawn from the
inside, back faces only, flat dark tint scaled by scene ambient, no wheels
(1-4), no window node 7, no lamps 0x0e, no triangle with a damage swap (glass:
offline over the shipped exteriors), no node-6 cabin dressing without 0x8000. Depth
cannot let the interior win: on some cars the exterior roof is nearer the eye than
their headliners (offline ray cast), so Game_DrawSortedNodes wraps the cockpit
interior root (own view 0/1, type 3, own camera): hull colour without depth
write before it, hull depth only (ZERO/ONE) after it. Pure rules game/CabinHull.h,
runtime WindshieldGlass_DrawCabinHull. Tests: tests/cockpit_cabin_hull.cpp
(mutation-checked), tests/cockpit_cabin_hull_wiring.py, GL pixel harness
tests/cockpit_cabin_hull_render.py (run on macOS GL 4.1 over Metal, M2: off shows
the hole, fixed fills it, keeps the window, interior behind the hull still wins;
a naive pass hides that interior). The old cockpit_window_render harness no
longer links (missing Input_SetTouchPicture stub, -fuse-ld=lld on macOS); not
fixed here. UNVERIFIED native Metal: Subaru plus the cars whose roof sits in front of the headliner,
--speed-fov-cockpit 25 with --camera-move-cockpit negative, flag on vs off.
Tint is a first guess. See docs/cockpit-cabin-hull.md.
# Particles lit by car lights (22 December 2026)

Rain, dust plumes, wheel spray/splash and tyre debris now respond to head and
rear lights like fog, snow glints and air motes already did (coverage matrix
below). One flag, video.particle_light 0|1 (default 0; CLI --particle-light,
rebuild.sh passthrough, Atmosphere menu row 15, F10 row, on in
--test-preset atmosphere). Shared model, no fork: game/ParticleLight.h sums
SnowGlint_ConeBoost over g_fogLightSources (the light field the glow update
records) and multiplies each particle's colour per channel by
1 + cone * gain * HG-phase * lamp tint, capped at 3x. The only per-class
difference is the Henyey-Greenstein anisotropy (rain 0.6, spray 0.5, dust
0.4, chips 0 = even) with half an isotropic floor, so the own headlights seen
from the chase camera still lift particles and looking into a beam lifts them
most. Hook sites, all draw-time colour only (no particle state, no rand, no
dt: replay-stable and frame-rate independent): Particle_DrawAll (pool types
0x04-0x0d clouds, 0x0e/0x0f/0x18 spray, 0x10-0x17 and 0x1d/0x1e chips, the
dust plume and baseline dry-wheel sheets; GPU dust volume lobe colours before
Gfx_DrawDustVolume), StageWeather_DrawViewPrecipitation (rain streak quads and
splash billboards, original pool and sidecar, templates restored before the
body sparks), and the port rain overlay on both renderers (gfx_gpu
RenderParticles and GL RenderWeather, the existing WeatherGlint_LightBoost).
No shader change: colours ride the existing vertex colours on SDL_GPU/Metal
and GL. Tests: tests/particle_light.cpp (maths, red without the header),
tests/particle_light_wiring.py (hook sites, flag, statelessness),
tests/particle_light_render.cpp (+ .py, manual: real gfx_core -> GL executor
pixels; beam lifts rain/dust/spray/chip, out-of-beam and flag-off
byte-identical, red rear lamp red-only; passes on native macOS OpenGL 4.1 on
the M2), tests/gl_effects_runtime.cpp rain-overlay block (passes on mac GL;
the harness's older "beam pixel stays below clipping" and occluder checks fail
on mac GL at HEAD too, unrelated). ctest 213/219 on macOS arm64, the 6 failures
are numpy-missing tool tests. UNVERIFIED: native Metal look in a night/rain/
dust stage, whether 3x cap and gains read right, FPS (per-particle cost is up
to 8 cone tests per lit-class particle on the CPU).
# Fog beam thin-leaf leak: 2 px occluder tap step (22 December 2026)

Follows "Fog beam foliage leak: per-beam occluder-edge fade" (8 November),
whose remaining limits were "leaves narrower than ~3 px between rings can
still slip" and "the GPU cost of the 12 depth taps is unmeasured". fog.frag's
occluder evidence now samples raw depth on the four screen axes at 2, 4, 6,
8, 10 and 12 px (24 taps, occluderTapOffset; reference Fog_OccluderTapOffset
in render/fog_math.h) instead of 4/8/12 px. A 2 px step leaves no 2 px
window, so a 2 px leaf within 12 px along an axis always covers a tap. The
taps are fetched lazily: once per pixel, the first time a beam with
wedge > 0 and a passing gate needs evidence (textureLod, because the fetch
is in non-uniform control flow). Pixels outside every lit beam fetch none;
before, every pixel fetched all 12 whenever fog lights were on.
Classification (occluderCounts), reach (12 px) and fade maths are unchanged.

Why not a per-pixel jittered/rotated 12-tap pattern (the first idea): 3 taps
per half-axis reach at most 6 of the 12 pixel offsets, so any per-pixel
pattern still misses half of the 2 px leaf positions somewhere. Jitter turns
the stripes into a fixed screen-space dither that crawls under camera motion.
textureGather would double coverage per tap, but the GL path is GLSL 330 /
ES 300, which has no gather. A min-depth downsampled buffer needs a new pass
in both executors.

Red first: tests/fog_beam_render has a 2 px leaf case (24x1 texture, leaf
columns found from the control frame and asserted 2 px wide). On the old
shader 11 of 22 hole pixels within 11 px leaked, exactly at 1-2, 5-6 and 9-10
px on both sides, worst +58 at 10 px (leaf itself +0). Now 0 leak and worst
+0. fog_math pins the coverage criterion: the new taps cover every 2 px
window on all four half-axes; the old rings fail at 1-2/5-6/9-10. That test
was red before the helper existed (no symbol). All other fog_beam_render
output is byte-identical before/after: foliage hole(27)/hole(32)/strip(29)
+0, forward camera matrix, clipped/backward/short/horizon/stub/transverse
numbers. cockpit_window_render passes, including the opaque interior shell
beam occlusion case. It did not link on main on macOS (missing
Input_SetTouchPicture stub, now added, the same stub as fog_beam_render).

Cost (static, from the build's SPIR-V/MSL): before 14 sample ops (scene,
centre depth, 12 unconditional taps), 1429 SPIR-V instructions. After 3
sample ops (scene, centre depth, one in a 24-iteration lazy loop), 1226
instructions. Per pixel: outside every lit and gated beam wedge 2 fetches
(was 14); inside one 26 (was 14). Whether that is a net win depends on how
much of the frame the wedges cover. UNVERIFIED: timed native Metal cost,
whether the Metal compiler unrolls the 24-float tap array or spills it (the
local Metal toolchain is not installed, so the MSL was not compiled here),
and the native look at the replay 2:57 foliage spot. No new flag: this fixes
the existing video.fog_lights occluder fade (fog_lights 0 still turns the
whole path off), and output changes only where the old pattern had no
evidence. Local run: Apple M2, OpenGL 4.1 (Metal-backed GL) harnesses.
fog_beam_render ok, cockpit_window_render ok. gl_effects_runtime fails "beam
pixel stays below clipping" identically on main and this branch on this Mac
(pre-existing, not touched). ctest 211/217; the 6 failures are numpy missing
from the host Python (cap_loader_integration, enhancement_prepare,
scenery_converter, scenery_tree_preview, france1_prepare_recipe,
tree_row_converter).
# Windshield wipers clean the real blade sweep (23 December 2026)

Open item from the glass-registered dirt entry: the clean zone tracked a normalised blade angle about fixed pivots (kPivotU 0.34/0.66, kPivotV 1.04, outward sweep from vertical), so glass between the pivots stayed dirty. Now (`video.windscreen_wiper_geometry`, `--wiper-geometry 0|1`, default 1) Windshield_UpdateView projects each cockpit wiper node onto the front glass every frame: WindshieldGlass_WiperPointsInGlassSpace builds the wiper subtree from the nodes' `current` matrices (rewritten every frame by CarInterior_AnimateWipers) on the parent's world, times the inverse of the same exterior glass node world the dirt pane is drawn with, and maps the mesh vertices through WsGlassFrame_UV. Pivot = node origin, tip = farthest vertex, rubber from kBladeRubberStart (0.5) of the length to the tip; the sector between last frame's and this frame's blade is cleared (Windshield_WipeBlade, angle unwrap across +-pi, span = wider of the two frames since a tilted axis projects to varying lengths). Single-wiper cars use one blade; blades that fail Windshield_BladeUsable (stub, pivot far off the glass, tip off the glass) fall back, and with no real blade the old fixed-pivot path runs unchanged (also with the flag at 0). With the flag on, the rest-angle frame of every stroke is swept too (the old path skipped angle 0). F10: `bl<N>` after the wipe line (real blades, 0 fallback, -1 not wiping yet); one log line per blade per stage with pivot uv, rubber span, tip angle and used/rejected.

Offline evidence (stage_probe against the private install, default car = original Subaru cockpit; temporary probe hook driving CarInterior_AnimateWipers over the angle range, not committed): glass z -0.729..0.729, y 0.184..0.622, aspect 0.670; wiper 0 pivot uv (0.833, 1.010), wiper 1 (0.493, 0.970); both park along the bottom pointing u- (-1.44 / -1.56 rad) and sweep to +0.10 / +0.36 rad (max angles 1080 / 1217, not reversed); projected length 0.54..0.63 width units; arm vertices at 0.15 and 0.29-0.33, tip 0.53-0.54. So the real layout is a tandem pair, nothing like the symmetric approximation. Note: that car resolves no interior glass part (feature off, WindshieldGlass reason "no interior glass part"), so in game the Subaru shows no dirt pane at all; other cars were not probed (the probe picks the default car).

Tests: tests/windshield_dirt.cpp (red before: WsBladeUV/Windshield_BladeFromUV undefined) - blade from vertices, plausibility gate, unwrap; tandem layout with the measured Subaru numbers: three between-old-pivots cells stay 200 under the old approximation and clear under the real sweep, overall 61% of the glass cleaned, cells next to a pivot (inside the rubber start) and the out-of-reach upper-left corner stay dirty; single central wiper cleans centre and both sides; seam crossing sweeps the short way. tests/wiper_geometry_wiring.py (red on main: option missing) pins default-on, the sampler's node/matrix sources, fallback gating and constants, F10, CLI/rebuild passthrough, and that StageObjects.cpp (wiper animation) never reads the option. ctest 212/218 on macOS arm64; the 6 failures are numpy missing on this host (cap_loader_integration, enhancement_prepare, scenery_converter, scenery_tree_preview, france1_prepare_recipe, tree_row_converter). UNVERIFIED: native look (does the cleared arc sit under the drawn blades from the driver's eye on a car with a dirt pane, e.g. one whose log says "2 real blades"); kBladeRubberStart is from one car; render-only, no physics/replay change.
# Replays: damage follows the race's own timeline (23 December 2026)

Known bug 4 (replay damage re-accrual can differ from the race). Measured
first with stage_probe on the owned data (OPENCMR2_PROBE_REPLAY_AT_TICK, damage
grid/values compared tick for tick, race vs replay aligned on the replay's
start offset): the re-run was bit-exact in every case tried - single stage at
30/60/variable fps, two scripted crash runs, a 6-car arcade race and a
two-stage championship. So no divergence source was reproduced; the remaining
candidates are paths the probe cannot drive (lane boundaries of long stages,
network cars, a buffer re-recorded or reloaded under the same stream, native
timing). Fix, so the replay shows the race's damage whatever the re-run does:
game/ReplayDamageTimeline.h samples the car's dent grid and eight
broken/damaged flags once per simulated step while a type 0 stream records
(Replay_AdvanceLiveRecordingStreams, read only), keeps the changes in memory
and fingerprints the stream's controls at Replay_StopRecording. The two
replay-viewing entries (Race_StartPlayerAndOpponentReplays, the final stage's
closing replay) arm streams whose fingerprint still matches; each replayed
step then sets the part table to the race's sample of that step
(StageTiming_ApplyReplayDamageSample: grid + RebuildDamagePartValues, flags +
submesh visibility, shards/glass sound for breaks the re-run missed), and
StageTiming_FlagCarPartBreaks may only set flags the race had after the step,
so an exact re-run is untouched (traces byte-identical before/after in three
probe scenarios, live and replay). No timeline (replays loaded from files,
ghosts, CPU runs, overflow): unchanged re-accrual. The file format is
unchanged; nothing goes to disk. Tests: replay_damage_timeline (unit, incl. a
synthetic divergence that re-accrual gets wrong and the timeline fixes),
replay_damage_timeline_wiring.py, and runtime_scenarios
recorded-replay-damage(-jolt): the jolt fakes a stray re-run dent and
windshield check at replay tick 700 - red with arming disabled (slot 0 broke,
grid off), green with it. UNVERIFIED: native look of a full replay, saved
replays reopened from the menu (fall back by design), multiplayer.
# Rounded road corners on every stage, at load (23 December 2026)

Owner: "track geometry, corners, is still blocky, angled". Why the old
curves still looked angled: they were off by default, Finland1/France1
only (`--roads finland1` in --all-mods, `--roads curved` for Ballon), and the
recipe added one midpoint per road-edge segment, capped at 0.35 m.
New `--roads round` (set by --asset-upgrades and tools/all-mods.flags):
CurvedRoad_Begin runs game/RoadRounding.h on the stage's own temp.c3d before
the loader. It needs no per-stage data. Road triangles are matched by texture
name (one pattern per country prefix). The outline is the set of welded edges
between a road triangle and a ground triangle. Each outline edge gets up to 6
points on a centripetal Catmull-Rom curve, one point per 3 degrees of turn.
Both triangles of the edge are re-fanned to the same points, so there are no
cracks. A point stays inside the edge's two original triangles, takes its
height from that plane and never sits on steep (bank or wall) triangles.
Folded pairs with opposite winding, and faces that already have a split edge,
keep their straight edges. Per-mesh vertex limit (<2000) respected. Original
vertex/light prefixes are byte-identical. Contact/FIN/route/physics untouched
(no contact buffer, exact edges off).
tests/road_rounding.cpp was red (no header) before RoadRounding.h. It now
pins a synthetic bend: rounded (max turn more than halved), stitched (open
edge count unchanged), on the original sloped ground, originals kept,
deterministic, and refusals leave the output untouched.
tests/enhancements.cpp was red before `round` existed.
Offline: tests/road_rounding_probe over every owned hi/lo temp.c3d (extracted
to scratch, never committed). 164/166 pass all checks: re-parse, plan area
conserved (no flips/overlaps), no new open edges, added vertices on an original
plane, outline turn reduced (mean about 8-15 to 3 degrees per vertex). cha08
(uki-ch) has no pattern and stays original. Load cost is under 0.1 s per stage.
220/220 ctest on macOS arm64.
UNVERIFIED: native Metal look, frame time, z-fighting with road decals. Known
limits: road interior and verge outer edges stay straight between rows.
Kenya/Italy/Australia/Japan road patterns come from texture/surface
inspection only.

# Stage gates as per-stage tables (22 December 2026)

Curved roads and exact-source ground textures were hard-keyed to fin01/fra01
(CurvedRoad.cpp) and fra01/fin01/gre01 (France1Textures.cpp) with inline hash
comparisons. Both now look up game/StageGates.h: one row per stage with the
original member hashes (temp.c3d per hi/lo variant, HPC, FIN, SRF) and, for
roads, the reviewed output file and hash each original render model maps to,
plus whether the row is paired (contact replaced, exact research edges on) or
visual-only (contact never allocated). No behaviour change: the rows are the
previous constants. tests/stage_gates.cpp was red (no header) before the table
and pins fin01 visual-only hi/lo, fra01 paired, gre01/fin01 uprez-only
textures, and refusal of unknown/empty/near-miss stage ids and cross-stage
hashes. Log line for Finland1 now names the stage id (fin01) instead of
"Finland1". 217/217 ctest on macOS arm64 (numpy venv Python). Native run not
needed for a no-change refactor; no drive-through done.

# Windshield: replays re-accrue damage instead of showing the end state (18 November 2026)

Olli's Nov 5 replay: the windshield was already broken at the replay's first
frame even where the recording had it intact. Mechanism (verified in code):
the crack state is read fresh every frame from the live parts table
(Windshield_UpdateView -> StageTiming_GetCarReplayRecord(slot)->partBroken/
partDamaged, WindshieldDirt.cpp), and those flags are cleared only in stage
setup while the accrual pass (StageTiming_FlagCarPartBreaks) only ever sets
them, re-deriving them from damageValues - so a replay opened with the race's
end state. Fix (option A, approved by Olli 18 Nov): the live part table
resets at the replay-viewing boundary - Race_StartPlayerAndOpponentReplays
(Race.cpp), the race-end fade callback that starts stream playback, before
the first lane init. Session-transition gates were tried and rejected via
Devin review: flags 26/27 are race configuration (modes 5/6, stage 10) and
game mode 4 is also live knockout, so both erased live carryover or missed
actual replays. The generic lane init (Replay_SelectAndInitializeLane) was
rejected next: ghost playback restarts (Replay_RestartGhostCar) pass it
during live sessions. The
reset (StageTiming_ResetPartDamageForReplay): the existing mesh rebuild
restores exterior appearance and CarPartDamage_ClearAccumulated (CarParts.h)
zeroes flags, damage values/biases, dent grid and glass counters, so the
replay re-sim re-accrues the recorded damage history. Performance scales are
untouched; championship carryover flows from the one-shot finish snapshot
(CarDamage_CaptureStageSnapshot), not the live table. tests/car_part_damage.cpp
was red before the clear existed and pins flags+values clearing and scale
survival; windshield_reset_wiring.py pins the playback-boundary call site.
UNVERIFIED: native
look through a full replay (re-sim accrual can differ from live, known bug 4);
222/222 ctest on linux.

# Speed streak: keep the player car sharp (18 November 2026)

Olli's chase-view "double shape around the car": the radial speed streak's clear
zone is a circle around the focus ("not a car mask", the shader's own comment),
so the car's rear at r>0.30 smeared into a translucent offset copy. The pass now
uploads the player car's view-depth band (the vapor-trail block already collects
the car bounds and view/projection; the collection condition widened from
trail-only to trail-or-streak) as a carProtect vec4, and the shader fades the
streak and speed lines out over that band (SpeedStreak_CarProtect in
speed_streak.h, mirrored in speedstreak.frag). depthInfo near/far is filled for
protection-only frames so the shader can recover view depth with no trails.
GL backend: uniform block grew to 1056 bytes, carProtect stays zeroed = off
(same precedent as the trail data it never fills). tests/speed_streak.cpp was
red before the mirror existed and pins the band/fade behaviour; the three
layout-pinning wiring tests moved to the 264-float block. Visual only, no
physics. UNVERIFIED: native look (Metal), band tightness at extreme drone
zooms; 219/219 ctest on linux.

# Brake disc glow (18 November 2026)

Asked for 11 November ("brake discs glowing red"), verified never built: no PR,
issue or code path existed. Per-wheel heat model in game/BrakeGlow.h (pedal x
bias-axle share x speed in, heat-proportional radiation + airflow cooling out,
frame-rate independent through g_physicsTimeStep); an additive radial quad is
drawn on each hot wheel's disc plane at world-end of the 3D pass
(Game.cpp, before the dust flush), depth tested, no depth write. Resets with
Windshield_ResetAll at session/restart/stage boundaries. video.brake_glow=0
disables. tests/brake_glow.cpp was red before the model existed (no target)
and pins braking-heats, bias axle split, cooling, clamping, dt scaling and the
disc-quad geometry (threshold gate, up/forward plane, steered-wheel axes).
Visual only: no physics, replay or render-state writes outside Push/PopState.
UNVERIFIED: native Metal look, and the disc-plane axis assumption (quad spans
the wheel node's up/forward plane, axle = node right axis) - the user's native
check; if discs read as hubcaps, swap the spanned axes. 220/220 ctest, 113/113
python on linux.

# Texture memory stats in the F10 panel (18 November 2026)

The 10 GB process-memory report needs texture retention separated from other
growth. Gfx_GetTextureMemoryStats walks the live texture registry: CPU bytes
are the retained level copies, the GPU figure is the decoded 4 bytes/pixel the
upload path writes (exact on Metal, upper bound where BC stays native). The
panel gains a "Textures N | cpu XM | gpu ~YM" header row. Native
texture_memory_stats test was red (undeclared) before and green after; budget
wiring generalised from the hardcoded 7:6 header count. On-device reading and
the vmmap attribution are the user's.

# Touch driving action routing (11 November 2026)

Driving pads injected raw keyboard state, but action bindings polled physical
SDL keyboard state through KeyDown and missed TouchKeyDown. Include touch in
that internal polling path too; no new gestures or pad geometry. input_actions
now exercises a floating drag through Input_GetAction throttle/steering and
release. Local extracted-production KeyDown harness is red before the fix and
green after, with touch/physical/test-keyboard/release/held-key checks. Touch
layout unit tests pass. Full SDL action suite and iPad run await CI/device tests.
The actual user's build head is unknown; this is a code defect, not proof of
which gate failed in that binary. No merge.

# iPhone/iPad AppIcon from existing art (11 November 2026)

Reused res/opencmr2.png, the existing opaque 1254px rally-car icon, with only
Lanczos resizing. Added an AppIcon asset catalog with iPad home/Pro/notification/
Settings/Spotlight slots, iPhone universal slots and 1024px marketing icon.
Xcode selects AppIcon through the asset-catalog build setting. Unsigned Ninja
presets run actool then merge its icon metadata into the generated Info.plist.
Signing team, bundle identifier and user data paths are unchanged.
Verified PNG dimensions and RGB/no-alpha metadata, inspected a contact sheet.
No Apple actool/Xcode execution, built .app inspection or iPad icon rendering
has been tested here. Regenerate with tools/generate_ios_appicon.py (Pillow).

# iOS Documents ownership repair (11 November 2026)

Devin found a real ownership error in Platform_Init: SDL_GetUserFolder returns
SDL's cached const pointer, freed by SDL_QuitFilesystem, not caller-owned memory.
Removed the invalid SDL_free while preserving the owned candidate string copy.
Verified against the pinned SDL release-3.4.18 implementation, not only the wiki.
A new source contract fails before the repair and passes after it. Native Apple
startup, allocator behavior and Files import remain unverified here. No merge.

# Finland1 audit texture-slot mapping (11 November2026)

Devin found a real omission in the read-only placement audit: triangle texture
slots follow texture-record load order, not name-table order. Parse groups after
vertices/light levels/vertex flags/collision records, following Sector.cpp and
Graphics_LoadTextureRecordList. Resolve entry name indices into load slots and
reject truncated groups, invalid indices and triangle slots without a mapping.
Synthetic reordered mapping was red (zero tree placements) and now counts the
correct tree. Tests also cover multiple groups after nonempty geometry arrays.
This is still an audit only: no real Finland asset counts, true3D classification,
geometry changes or native coverage acceptance. No merge.

# Finland 1 tree placement audit (11 November 2026)

OC7 is actual 3D trees throughout Finland 1, not crossed cards. This PR is only
the audit prerequisite: a read-only Python inventory for fin01hi/fin01lo stage
models. Counts are scene-node/stage-object references per candidate mesh, not
individual trees or successful replacements. Sector references, unknown names
and parser refusals remain visible; hi/lo alternatives are never summed.
The converter's all-tree path still emits crossed cutouts for some sources, so
conversion counts cannot certify OC7. No rendering, collision, data, physics or
pack generation changes. Full Linux build and 199 CTests pass, including the
synthetic parser tests. Real Finland data and native Mac output are untested.
Run the inventory command in docs/SCENERY-PACK.md against owned data to continue.
# Clipped vector edge assertion repair (11 November 2026)

The iPad Debug stack reaches StageUI_LoadCoDriverArrows and VectorSprite_Replace,
not a font glyph. ARROWS4.TGA is traced to contours, then rasterized by vendored
stb_truetype v1.26. The screenshot has sy1=424.625 and y_final=424.748138:
clamping to scanline bottom misses an overshoot beyond the clipped edge endpoint.
Clamp both intersections to sy1 and avoid the unused adjacent-pixel division by
zero. Assertions remain unchanged. Debug sprite rasterization logs the sprite,
cell, layer, dimensions, scale and all input vertices before the call; these
local diagnostic logs can be verbose. No original artwork is committed.

The standalone stb_edge_endpoint CTest uses a synthetic edge, not captured game
vertices. Its checks remain enabled with NDEBUG. Original header fails the same
assertion; repaired header passes both winding directions at -O0/-O2, including
-DNDEBUG, with finite bounded contributions and preserved fill height.

No iPad run, real-asset reproduction or visual arrow/font comparison has been
performed. The exact failing cell and layer remain unknown. Shared-header changes
also affect fonts. Run vector_sprites and diagnostic_font alongside the new test;
full project configuration needs CMake 3.24+, Clang and SDL3, absent on this host. Do not infer
native rendering correctness from the synthetic arithmetic regression.

# First iPad run and unsupported picker (11 November 2026)

User compiled/installed 51f8d14 with Xcode 26.3/iPhoneOS SDK 26.2, selected own
team and bundle identifier, and reached Game setup on the physical iPad.
SDL's folder picker returned "That operation is not supported". This proves
startup, not successful data import or gameplay. iOS setup now explains the
Finder Files > OpenCMR2 > Data copy route rather than offering that unsupported
picker. Startup already checks Documents/Data. SDL_GetUserFolder returns an SDL-owned cached path; keep only the std::string
copy and never free the borrowed pointer (corrected after review). Six source contracts pass; updated Apple build/UI not tested.
The user is currently copying data; don't force pull/regeneration or reinstall,
which could lose manual signing settings/data. Keep his existing app for now.

# iOS requested text-entry keyboard (11 November 2026)

Devin identified that the global iOS screen-keyboard disable prevents requested
save-name/password fields from showing the software keyboard. Removed the global
disable; Sys_OfferTextInput retains its temporary suppression and reset. Source
contract reproduces red and now passes. Four iOS source/build contracts pass.
No Apple compile, software-keyboard interaction or device gameplay verified.

# Current-main iOS device preparation (11 November 2026)

Ported only iOS platform preparation from the old PoC onto current main; no
old gameplay files or web changes copied. Separate simulator/unsigned device
presets, static SDL, Metal-only renderer, Files Documents/Data discovery and
correct SDL entry-point ownership. Local Xcode-signing preset is opt-in; no
team/account/device is assumed. Current-main external-tool calls now decline on
iOS instead of referencing unavailable desktop process-spawn APIs. Source
contracts and desktop build/tests are checked; current iOS compile, signing,
installation, touch design, real assets and device gameplay remain unverified.
The historical PoC's successful boot/unsigned compile is not this head's proof.
No new CI jobs/artifact storage/signups/spend. No merge authorization.

# Android dependency catalog repair (11 November 2026)

Removed the duplicate `junit` library key that made Gradle reject the TOML
catalog before compilation, plus its repeated `testImplementation` declaration.
Dependency versions, workflows and gameplay are unchanged. The lightweight
`android_catalog` CTest uses Python 3.11+ tomllib; older Python skips these checks.
It covers the real catalog, duplicate-key rejection and the single JUnit use.

Before repair, local current-main Gradle failed with "junit previously defined".
A first repaired trial passed configuration and reached resource compilation.
Full APK compilation and Android unit tests did not finish: this host could not
sustain the build. The emulator also could not start within available memory
and had no KVM acceleration. Do not restart heavy builds/emulator here. No APK,
boot, install, data-import, gameplay or phone-performance success is claimed.
Native Android validation remains required. No new workflow/upload, paid service,
private game assets, touch redesign, web work or merge is included.

# Fog beam foliage leak: per-beam occluder-edge fade (8 November 2026, reworked after review)

Follow-up to the #350 repro (merged this morning): the beam gate leaked through alpha-cutout foliage because cutout texels write no depth, so holes keep the far background depth and `step(segRef, depth)` passed there (leaf +0 / hole +77 in the harness). fog.frag now fades each beam's light by occluder evidence sampled in RAW depth space (the GL effects path passes fog.z == 0, so only raw-buffer comparisons against segRef are valid on both executors) at two rings, 4 px and 12 px, so cutouts wider than 4 px are caught; the harness keeps a regression assertion on the original x=32 wide-hole pixel. A neighbor counts as an occluder for a beam only when it is IN FRONT of that beam's per-pixel segment reference (a silhouette BEHIND the segment - road at 50 beside a tree at 10 with the segment at 5 - never darkens anything) but not drastically nearer (raw >= 30% of the segment's: the car's own interior shell/dashboard beside a distant beam is not an occluder, so open road next to the cockpit frame keeps its light - pinned by the cockpit_window_render shell case). Fade magnitude is the relative view-depth gap (25%): distant skyline transitions keep the beam, a far background through a near cutout fades fully, and light ON the occluder itself is never faded. False-positive control: the open-scene yawed assertions (uniform depth, no near occluders) are unchanged. Harness flips: hole(27) +39 -> +0, hole(32) +77 -> +0, leaf +0; ctest 199/199, all six GL harnesses pass on the local Mesa build. Trade-off to judge natively in the replay 2:57 spot: background within 12 px of a foliage silhouette can dim when the silhouette sits just in front of the beam segment - physically right, but worth a look. Second review round (Devin on b5950db) drove two more changes. (1) The shell exclusion is no longer a raw-depth ratio - full-range GPU depth maps the same geometry to different ratios (leaf at 1.4 units -> raw 0.287 vs segment at 30 -> 0.971 fell under the 30% cutoff and leaked). fog.frag now classifies via occluderCounts (pure-maths reference Fog_OccluderCounts in render/fog_math.h, unit-tested in fog_math.cpp against the exact full-range/half-range cases): a neighbor counts when its raw buffer depth is in front of the beam's per-pixel segment reference AND, with a known projection (fog.z > 0: SDL_GPU always, GL when the WORLD_END voting recovers it), its view distance is at least 1.0 world unit - nearer geometry is the car's own interior and blocks beams only inside its own silhouette; with an unknown projection (GL recovery fallback, the harness ortho case) it degrades to the raw 30% band. (2) A third evidence ring at 8 px closes the 5-11 px sampling gap between the 4 px and 12 px rings; the foliage texture grew a middle v-band with a narrow 6 px leaf strip so the hole pixel at x=29 sits 5-11 px from the nearest leaf - with the 8 px ring disabled it leaks at +50, with it +0. Remaining known limits: leaves narrower than ~3 px between rings can still slip, and the GPU cost of the 12 depth taps is unmeasured (D-run material). Same shader runs on Metal via SPIRV-Cross; native confirmation is the user's. Note: harness shader changes need a ninja run to regenerate shaders_spirv.h before the .py harnesses pick them up.

# Fog beam x alpha-cutout foliage: gate leak reproduced (8 November 2026)

User screenshot (replay 2:57, todo-01M6CBSPF7GA33Z7SN4JM4TF4D): pale halos and dark cutout patches around foliage near light beams. Mechanism, proven in rendered pixels: the beam gate in fog.frag is `step(segRef, depth)` - beam light lands wherever buffer depth is farther than the beam segment. Alpha-cutout foliage texels write no depth, so cutout holes keep the far background depth and the gate passes for beam segments BEHIND the foliage: light paints the background inside the silhouette (pale patches) while opaque leaves gate correctly (dark cutout patches). tests/fog_beam_render.cpp scenario 7 renders an alpha-tested quad nearer than the yawed lamp: leaf pixel lift +0 (gate correct), hole pixel lift +77 (the leak), asserted as current behavior with the flip target (holeLift <= leafLift + 8) documented for the fix. Fix itself not designed yet - post-process cannot distinguish background-through-hole from background-beside-tree without extra occlusion info. Local Linux GL harness (llvmpipe/Mesa); same fog.frag runs on Metal via SPIRV-Cross, so the mechanism applies there, but native confirmation is the user's.

# GL render harnesses: repair stale stubs (8 November 2026)

The standalone GL render harnesses are not in ctest, so CI never compiles them and they had silently rotted: windshield_render missed a WindshieldGlass_DrawCockpitMesh stub after #343 added the call from WindshieldDirt.cpp; fog_beam_render, dust_plume_render, particle_rate_render and snow_material_render missed a TouchOverlay_RecordFrame stub after gfx_core.cpp started calling it; fog_beam_render also needed g_sqrtTable once beam direction normalization went through FixVecLength - the harness now fills the table with the formula Scene_InitFixedMathTables documents. All six harnesses (windshield, fog_beam, dust_plume, cockpit_window, particle_rate, snow_material) now link and pass on the local Linux GL harness, headless Mesa. Test-only changes under tests/; no game code touched.

# Blender helper add-on for the cockpit add-on mesh (7 November 2026)

Option B follow-up ("do B", phonemsg-01M6PSV9KEPV8RPMYMCJA1EHDM). tools/blender/cockpit_mesh_helper.py: a Blender add-on (3.6+/4.x, sidebar tab "OpenCMR2") with two operators - "Import interior scaffold" imports interior_dump.obj with the documented axis settings (Forward X, Up Y) into a locked "OCMR2 scaffold (do not edit)" collection so the scaffold cannot be edited or exported by accident; "Validate + export add-ons" exports only the user's own meshes (selection-based, same axes, UVs, triangulated) as cockpit_mesh.obj, refuses faces whose material is not tex<N>, then re-reads the exported file with a pure-python mirror of the game parser (game/CockpitMesh.h CockpitMesh_ParseObj: v/vt/f, negative indices, n-gon fans, tex<N> acceptance incl. Blender .001 suffixes, 100k triangle cap) so a file the game would reject is caught in Blender. Pure validator unit-tested in tests/blender_helper.py; registered in tests/CMakeLists.txt. Docs: docs/COCKPIT-MESH.md section 2. Contains no game assets. Unverified: Blender itself was not run here (no Blender in the authoring environment), so the bpy operator layer is untested - only the pure validator is; native end-to-end (dump -> Blender -> cockpit_mesh) still awaits the user's dump (D1). Integration compile is CI-verified only; no GL harness run; native Metal untested.

# Windshield dirt fade on cracked glass (7 November 2026)

Undecided item from 5 November (dirt at crack state 1: hide or fade). Shipped as a toggle so he can judge on native: `--windshield-dirt-fade-cracked 0|1` (ini video.windshield_dirt_fade_cracked, default 0 = unchanged, full dirt on cracked glass). On, the dirt film draws at half alpha (128) on cracked (state 1) glass; broken (state 2) still hides the overlay entirely. Pure helper Windshield_DirtAlphaScale in game/WindshieldDirt.h (tests/windshield_dirt.cpp), used in the dirt pane texture write in WindshieldDirt.cpp. CLI flag whitelisted/parsed/documented in enhancements.h and rebuild.sh passthrough (tests/windshield_dirt_fade_wiring.py). Render-only; nothing feeds physics, replay or the original wiper logic. Unverified: pure-logic tests only, integration compile CI-verified only, no GL harness run, native Metal untested. His call whether fade becomes the default.

# Cockpit add-on mesh and interior dump (5 November 2026)

User request (voice, 23:14, phonemsg-01M6PRZY6XPJ87DF6AF62143PA) for a way to view and edit the car interior, then "do B" (23:29): a lighter route than a new editor. `--dump-interior 1` writes the interior as `<user dir>/interior_dump.obj` (scaffold, interior root space, game axes, groups `n<node>_p<part>`, material `tex<N>`); he models extra pieces in Blender; `--cockpit-mesh 1` draws `<user dir>/cockpit_mesh.obj` in the cockpit 3D pass with the interior root's world matrix, hot reloaded on file timestamp (polled every 30 draws). Pure parser/writer/matrix helpers in game/CockpitMesh.h (tests/cockpit_mesh.cpp, synthetic OBJ; round trip, fans, negative indices, bad index). Hooks: WindshieldGlass.cpp, call in Windshield_DrawCrackPane. Defaults on a Subaru, Blender, add-on pieces only (Q3, edit-existing-vertices, unanswered). Steps and Blender settings: docs/COCKPIT-MESH.md. Unverified: no game run, no GL harness, native Metal untested; the dump was never run against a real a5.c3d (no assets here), so the node-space maths (row vectors, node.world * inverse(root.world)) is from the engine code and the unit test only.

# Android effects screen (1 November 2026)

Lane: feat/android-effects-gui, Android-only (android/) plus one workflow
change, no game code, physics, originals or desktop files touched. User
request (voice, 1 November 09:17-09:19, phonemsg-01M6AZHQT84GHJS1F2GGQVXPE6
+ follow-ups): "wire each one of them up to the GUI", favourites being the
tunnel-vision blur ring with speed lines, "the air strips that the car
draws" (vapor trails), "the camera angle changing", then maybe fog, and
"definitely the 3D trees" plus "obviously the animated people"; he also
floated disabling F10 on Android and asked what we think.

Design: a launcher Effects screen (EffectsActivity + EffectSettings) stores
tri-state choices (Default/On/Off, Default passes nothing) in their own
SharedPreferences and hands them to the game as launch flags in
GameActivity.getArguments. CLI flags win over opencmr2.ini by design
(Sys_GetOption), so the ini and the desktop GUI are untouched and every
change applies on the next game start, which is every launch from the
launcher. v1 rows: tunnel vision strength 0..200 (off = game default 130), speed FOV
widening 0..100 (default-on-enable 40, matching the atmosphere preset - the
grounded reading of "the camera angle changing", the dynamic-FOV favourite
from the same list; corner tilt/roll is the alternative reading and stays
out until he corrects), radial tunnel lines, vapor trails, fog. Flag syntax
matches src/platform/enhancements.h exactly; the pure argument builder has
JVM unit tests and a Robolectric screenshot test renders the screen to a
PNG that CI uploads as the OpenCMR2-Android-UI artifact (first Android-side
tests; junit/robolectric/compose-ui-test added as test dependencies).

NOT in v1, deliberately: 3D trees and animated spectators need a prepared
scenery pack, and preparing one requires the desktop build (the platform
layer runs Python tooling; without a pack the game refuses to start), so
exposing those toggles on Android would break launch until a pack delivery
route exists. That route is now the scenery-pack import on the effects screen
(lane feat/android-scenery-import): the user prepares the pack with the
desktop build, copies the folder to the device, imports it in the launcher,
and GameActivity passes --scenery-dir. Read-only, save-independent, never
combined with the automatic preparation flags. Camera-angle changes were an ambiguous transcript item and
stay out until the user confirms which cameras. F10 assessment: the tuning
panel is keyboard-driven and unreachable on touch-only Android. Nothing is
removed: launch flags and live tuning are different things - these rows set
starting values, they do not replace adjusting a live race, and the exact
replacement UX for that on Android is not approved yet.

CI: the Android leg now also runs on pull requests that touch android/**
(new android-changes gate job; other PRs skip it, so no extra build time),
and the leg runs the new unit tests. Before this, Kotlin changes were first
compiled after merge. Kotlin was NOT compiled locally (no SDK in the
authoring environment); the PR's android leg is the first compile. Native
on-device appearance and effect behaviour remain UNVERIFIED.

# Fog-light beam/glow geometry repair (1 November 2026)

Update (1 Nov 2026, later): glow bubbles REMOVED on user steering
("keep just the beams"; native screenshots showed the lamp glows still read
as silly bubbles). The fog shader drops the halo term entirely; the wedge
owns the beam from the lamp (0.01 onset ramp replacing the 0.05 halo-owned
gap). CPU-side, halo uniform slots are pinned to the lamp anchor with the
lamp's own gate - layout unchanged for both render paths (single fog.frag
feeds SPIR-V and MSL via spirv-cross). Scene-matrix sweep still CLEAN;
render-test bubble pixel assertions removed with the effect. Native visual
acceptance of beams-only remains OUTSTANDING. Lens flares were raised by the
user as a possible separate optional effect - NOT in this lane.


Lane: fix/fog-beam-true-projection (PR #256), render-only (game/FogBeamProjection.h,
game/LightField.h, tests/). No physics, gameplay, originals, assets or shader
changes; the 35-vec4 FogUniforms layout is untouched.

Player report with 8 screenshots: "headlights still pointing all over, as well
as backlights" - glow bubbles floating above the car in chase view, detached
glows mid-corner, red rear glows adrift, no beam in cockpit.

Root causes (confirmed by an executed scene matrix driving the production
projection with the real race FOV over 6 views x yaw -40..40 x pitch -12..12):
the e65a48d wedge-length formula re-amplified any beam past ~2 degrees off the
view axis to a full-screen wedge up/down/sideways; the 3-unit forward halo
anchor put rear-lamp halos ~1 unit from the chase camera so the gate reference
went negative and the shader silently disabled occlusion; the near-plane clip
landed at exactly z=0x10000 and a 1-ulp round-trip loss turned bonnet/bumper
lamp uv's into the (-100,-100) sentinel.

Fix: wedge length is now the true foreshortened projected beam end (direction
stays the continuous transverse component; ~6-degree axial fade band), halo
anchors sit 1.25 units along the beam with view-depth clamping so the depth
gate is always valid, and the clip margin is 0x10100. Regression coverage:
tests/fog_beam_scene_matrix.cpp (CPU-only, in ctest) fails 508 checks on main,
0 here; tests/fog_beam_render.cpp assertions re-derived from executed values.

Verification state: CPU/synthetic scene geometry only - the shader math is
unchanged but the NEW UNIFORMS have NOT been rendered natively; Metal and GL
share only the CPU-side uniform computation, rendered equivalence is not
verified. The GL pixel harness (fog_beam_render.py) needs a real SDL3/GL
environment and is not wired into CI. Native visual acceptance on the user's
Mac is OUTSTANDING - this is not a completed repair until the user confirms
the look.

# Adjustable Android touch controls (1 November 2026)

Lane: feat/touch-controls-adjust, Android-only (android/), no game code,
physics, originals or desktop files touched. Player-reported pain (upstream
issue pablocpas/OpenCMR2#37, echoed on fork PR #239): pads held off the screen
sides by display-cutout padding, buttons small, no customization.

Adds a touch layout section to ControllerActivity: control size (0.8-1.6x),
distance from screen edges and from the bottom (0-25% each), opacity
(0.2-1.0), a camera/cutout keep-clear switch (default on, the original
behavior) and reset. Settings live in the controllers SharedPreferences as
plain values (touch_scale, touch_margin_x, touch_margin_y, touch_opacity,
touch_avoid_cutout) so a future non-Android overlay can reuse the model.
TouchControls applies them live via a preference listener; pads shrink before
they would overlap on narrow screens. Cutout handling moved from whole-overlay
padding to per-pad side margins, same effect at defaults.

Design follows shipped precedents: Lemuroid (same RadialGamePad library:
scale/margin/rotation settings), PPSSPP (layout editor, opacity) and the
Android 48dp touch-target guidance. Per-button drag placement (PPSSPP-style)
is NOT in this lane: it means replacing the RadialGamePad views with a custom
overlay. No upstream submission. No WhatsNew/CHANGELOG entry, matching the
earlier Android-only commits.

Hit-area floor: exact geometry from the RadialGamePad 2.0.0 source (primary
circle radius = (view - 16dp)/2.652; four buttons partition the whole circle
into nearest-anchor touch wedges, so the real hit area is the wedge, not the
visual circle). At the 0.8 minimum on a 1080p phone (2.625 density) the wedge
is ~51dp - at/above the 48dp guidance; at 0.6 it fell to ~44dp, so 0.8 is the
floor. Visual button diameter is ~36.5dp at the floor on 1080p phones: the
radial four-in-circle layout cannot show 48dp visuals there at any reduced
scale; the wedge, not the visual, is the target. Default geometry is
bit-identical to the old code in landscape (view size and origins, any
asymmetric cutout); portrait clamps differently by design (old code let the
pads overlap; the game is landscape-locked so this is unreachable in-game).

Native on-device appearance and usability remain UNVERIFIED: local
Robolectric pixel renders only, no device or emulator run.

# Integrated asset candidate (30 October 2026)

Claim: feat/runtime-uprez-finland1, current main plus PR182 render-time drone fix.
`--asset-upgrades` selects supported broader tree/bush replacements, animated 2D
spectators, exact-source opaque ground2x textures and Finland1 visual-only curves.
No originals, saves or settings are rewritten. GitHub contains code/metadata only.
All changes remain PR-only; human-led merges. No CI dispatch, release or artifacts.

Golden goal: add audiovisuals/feel, never change physics/gameplay. Finland1
retains original HPC contact, FIN barriers, AI route and surface data. It never
enables the exact-edge physics experiment. Legacy `--roads curved` Ballon is
still a separate unaccepted paired-contact experiment, not part of this preset.

Finland hi/lo kept separate by exact original C3D+quartet hashes. Generated
render retains original vertices, lights, texture tail, sectors, mesh counts,
and visual-only triangles. New points projected onto original terrain; outside
footprint candidates discarded. Private tests: 1036 new points, no outside
points, <=0.009mm height quantization error at those vertices. Changed-triangle centers measured max3.65cm visual/contact height difference;
original collision remains untouched. Native appearance/performance unverified.

Runtime2D is a safe first subset: 82 Finland hi/lo ground sources plus4 France
road sources, exact source/output hashes, complete mips, original UV dimensions.
No whole-atlas foliage/people/font filtering. Those remain original except the
existing dedicated scenery recipes. This is interpolation, not recovered detail.
Existing broader helper generated132 mappings:84 trees/bushes,48 spectators;
76 multi-tree strips and6shadow masks remain original. Barrier/hedge conversion
and source-specific atlas uprez remain open. Greece source recovery remains open.

Local build succeeds; full140suite has135passes and5previous Zig safety aborts
(net_session, service_park_weather, gamepad_layout, frontend_language,
net_frontend). Real owned-source helper dispatch, upload/reset checks and native
C3D relocation/parts/bounds/free probes pass. Native Mac Metal driving, culling,
reflections, appearance and frame time remain unverified. No full-pack completion.

# Handoff - OpenCMR2 rendering enhancements


## Current graphics coordination (29 October 2026)

Owner: current optional graphics work. This section is the coordination record
for these lanes; the completed batch below is historical, not a claim that all
current experiments have shipped. Read this file and `docs/DEVELOPMENT.md`
before changing these areas. No AGENTS.md, CODEX.md, board, roadmap, TODO or
bugs coordination file was present at this revision. Preserve other owners' work.
All patches are PRs. Merges remain human-led. Never commit original game bytes.

| Lane | Current state and next handoff |
| --- | --- |
| ELF wrap isolation gates | Claimed on fix/elf-wrap-test-platform-gate, main3a094f7 after merged PR50/51. Windows Clang is not MSVC, but its COFF lld-link cannot implement GNU ELF --wrap/Itanium symbol interception. Replace compiler-brand guesses with explicit Linux GNU/Clang gate across all eight affected blocks. Keep native Windows portable tests; unsupported isolation harness coverage remains a documented gap. No game change. |
| Tree test standard header | Claimed on fix/tree-test-string-header, main1e2a625 after merged PR49. Windows now links scenery test and game, then tree collision test fails std::to_string because it omitted string header. Add direct standard include, no behavior change. Linux/Android pass, Mac remains queued. |
| Windows scenery test linkage | Claimed on fix/windows-scenery-test-linkage, based merged PR48/main4dd2c90. Windows advanced to scenery_pack_runtime link failure: private-to-public macro changes MSVC access-qualified static symbol names. Replace macro with narrow friend test accessor, preserving real private linkage. No runtime behavior change. |
| Windows dust test follow-up | Claimed on fix/windows-dust-recording-env, based human-merged PR47/main00b4ca8. New first Windows error in dust_volume_recording.cpp: POSIX unsetenv. Use Windows _putenv_s for that test, retaining Unix path. No other unguarded POSIX environment calls found in current tests. Linux native/ARM/x86 and Android CI pass after PR47; Mac pending; Windows requires follow-up CI. No rendering/runtime/default changes. |
| CI portability repair | Claimed on fix/portable-ci-regressions, current main b74c8065. Failed run40840862203: missing optional Pillow in enhancement preparation test, macOS temporary-root symlink fixture, Windows POSIX setenv, x86 stale Particle size assertion after runtime-only dust tag. Repair tests/fixtures only; no native acceptance or workflow/release changes. Validation: isolated full79/79CTests; prepare8pass/1skip without optional Pillow and9pass with it; road contract10pass with symlink-ancestor refusal; actual32-bit Particle header compile-only probe passes. Mac/Windows/fullx86 CI still required; no native gameplay claim. |
| Curved road CLI | PR #45 merged by the owner. `--roads original` and the default retain original geometry. Experimental `curved` is exact-source Ballon only, jointly selects render/contact buffers, and preserves original FIN. Isolated full suite: 79/79 tests; actual binary prepare-only and loader/session probes passed. Native Mac graphics, driving, culling, barrier alignment and frame-time acceptance remain unverified. Do not treat Linux probes or merge as native acceptance. |
| Reactive crowd/person layers | Claimed, local inactive research only. Existing accepted forearm animation stays unchanged. Source-authored transparent person seam and lossless rest partition checked privately. Head tilt/hop needs extra canvas and matched UV/geometry; neck joins, source-cell layout, single-update integration, car-relative orientation, occlusion, reflection and performance remain open. Single-view art cannot supply true head yaw. No runtime activation or ready-to-merge claim. |
| Scene-only grading | Claimed, local inactive research only. Pure snapshot/transaction and compiled shader checks cover viewport bounds, alpha, failure refusal and later synthetic HUD composition. No game caller. Native SDL_GPU/Metal execution/copy failures, stage/weather eligibility and performance remain open. Preserve original full-frame effects and default settings. |
| Bitmap upscale | Retained private candidates only, no runtime installation. Road seam/mip periodic filtering and exact source identity integration remain open. Foliage, people and fonts stay quarantined from generic atlas filtering. Do not duplicate asset-owner processing or publish owned art. |
| Trees/font source gaps | Preserve accepted tree baseline and human-merged PR #44. Missing exact source exports remain separate; no guessed replacement bytes or blanket acceptance. |
| Atmosphere (fog + air motes + beams + fog lights) | PR #202 merged (fog + air motes). Native feedback follow-ups: PR #203 (fog gated to race frames - it washed the Bink splash/menus because both render paths skipped the raceWorld gate; plus PR #201 libstdc++ build fix), PR #204 (docs: fog_amount is a look dial, not a perf mitigation), PR #205 (atmosphere preset now enables god rays at 80 - the occlusion-masked shafts were built but never in the preset; new video.fog_clear near-field clear distance 0..200 world units, global not road-only, default off; motes alpha 130->190; then native 'smaller and more plentiful, like small bugs': size 0x3800->0x2000->0x1000 (native 'much smaller' after testing the 0x2000 build), amount ceiling 300->500 (cap 144->240, pool budget half->three-quarters, motes still evicted first so original particles keep priority), per-speck overdraw down, count up, net FPS unmeasured; then native 'bugs or dust specs that float and fly around on their own instead of looking like black spots we drive into': mote texture swapped from dark exhaust smoke to bright snow cloud (the black-spot look against bright fog), per-mote seeded wander flight (own turn rate/speed/bob, no sink) on top of a shared car-following drift, deterministic per seed, render-only), plus experimental opt-in video.fog_cull far-plane clamp (99.5 percent fog shell, 150-unit and 1.25x clear-distance floors, sector culling keys off the far plane, route easing preserved, render-only; 15 percent far-plane silhouette band caveat documented). Dynamic fog (video.fog_spatial pockets along the route, video.fog_evolve start-to-finish trend by route progress - both per direct user request, deterministic per stage, replay-stable, reversible; fog_cull keys off the clearest reach so clear stretches cannot pop in; prototype pending native look). rebuild.sh passes the atmosphere dials through to the game (--fog-amount/--fog-glow/--fog-clear/--fog-cull/--air-motes-amount, combining with --all-mods; the gap bit a user launch command before this). Correction to the earlier 'beams never enabled' note: --all-mods sets --effect god_rays=on at the default amount 39, so combined launches had weak rays; the atmosphere preset raises the amount to 80. fog.frag verified with real pixels on llvmpipe incl. clear-distance and rays-occlusion assertions; suite 151/152 with only the pre-existing replay_controls_wiring failure. Native Mac Metal pixels, FPS and mote/beam appearance remain unverified. Open: native FPS measurement (user A/B, minimal specific ask once build ready). Fog lights (video.fog_lights): car head/rear lights cut the fog - light field recorded from the glow update, projected per view, radial in-scatter in fog.frag coupled to local fog, depth gate on SDL_GPU (GL unoccluded approximation); suite 153+/154 with only the pre-existing replay_controls_wiring failure; fog.frag re-verified to translate to MSL with the project's spirv-cross flags. Snow glints (video.snow_glint): snowbanks sparkle via a true micro-facet half-vector model on the untouched collision normals, flakes twinkle with forward scatter, car light beams boost both from the shared light field; suite 154/155 with only the pre-existing replay_controls_wiring failure; native pixels unverified. Weather overlay glints + mote light response (video.snow_glint/video.air_motes): port-layer flakes and air motes twinkle toward the sun and brighten in car beams, shared light field; pixel-verified on llvmpipe via the GL executor harness (beam/sun/disable assertions pass; the harness's older god-rays occluder assertion fails in this sandbox on parent commits too - llvmpipe environment issue to recheck natively, not a regression); atmosphere preset is now the durable accepted+under-test bundle (fog_clear 60, spatial 1, evolve -40 folded in; fog_cull stays opt-in). Details: docs/ATMOSPHERE.md. Snow surface material (video.snow_material, prototype, default off): the snow GROUND itself responds to light - visible terrain triangles are tagged snow only on collision-mesh evidence (raw surface ids 0x17/0x29/0x18 at the triangle centroid, on-ground height tolerance, upward face normal; misses and non-snow stay untouched, so banks beyond the collision corridor and trees/cliffs/buildings never lift), a vertex shared with any non-snow triangle is never lifted (tagged triangles cannot bleed into neighbours), and tagged vertices get a sun half-vector glint (merged SnowGlint maths, weather-gated) plus a car-beam cone boost from the light field, written into the per-vertex diffuse channel and refreshed per frame; colours recompute from a saved original every frame (no accumulation) and restore on option-off/stage exit. Rendered-pixel verified on the GL executor (tests/snow_material_render.cpp/.py): quads coloured by the same SnowMaterial.h inlines the game calls, drawn through the real gfx_core -> GL fixed3d path and read back - sun-facing lifts by the computed response, beam boost lifts toward peak, option-off and view-facing-away are exact identities, the shared-edge case glows only on the snow side, restore returns the baseline exactly; review frames dumped. MeshVertexF/GfxVertex layout is also static_assert-locked, and both backends compile the same fixed3d.vert that shades color1 (snow_material_wiring); native Mac Metal/OpenGL pixels remain unverified. Range 0..200 like the other amount dials; no perf claims (whole-mesh refresh cost unmeasured, hence default off). Suite 157/159 with only the pre-existing replay_controls_wiring failure (+ net_session sandbox flake, passes isolated); native Mac Metal/OpenGL pixels unverified. Particle overdo (in review, feat/particle-overdo): per direct user request to overdo ALL particle FX first and tone down later - tyre debris dial 0..2000% default 800% (8 chips/wheel/step, 2x the old 400% ceiling; count, not size) and new video.dust_plume_amount 0..300% default 200% (plume rate + live cloud cap 96->192). Pool 400->1200 (~+86KiB Win32, Particle=108B pinned); composed guard: chips 60% budget, plume 64-slot reserve, motes evict-first; emission on the fixed 25Hz step (frame-rate independent, executable-simulation pinned). Rendered-pixel harness tests/dust_plume_render.cpp/.py (GL executor, white-texture substitute for the cloud art): density, warm dirt tint, bright snow pins pass, sampled draw cost printed (sandbox-relative). Remaining emitters (air/speed motes, snow glints, weather, exhaust, splash/spray, skid smoke) untouched - scope inventory in the PR. Native perf/pixels unverified. Merged as #223. Follow-up (in review, feat/more-particle-overdo): wheel spray interval scaling (video.spray_amount 0..300 default 200, min one step, 0 off) and exhaust smoke puff repeat (video.exhaust_smoke_amount 0..300 default 200, cap 3, 0 off) - both 25Hz-step-based, pool unchanged, backfire sparks/splash/skid/weather-precipitation (original fixed 400-slot array; later lifted without an ABI change by the port-owned sidecar e75b4d1) untouched. What's New rev 6. Merged as #226. Round 3 (in review, feat/particle-overdo-3): splash spawn repeat + backfire spark repeat dials (same 0..300 default-200 shape), air motes and snow glint defaults raised 100->200 (previously native-tuned to 100; overdo-first instruction wins, tone-down path documented). No distinct skid-smoke emitter exists beyond spray/trail coverage - reported, not invented. Weather precipitation: original fixed 400-slot array; resolved by the port-owned precipitation sidecar (e75b4d1, density to 300%, original pool untouched). Rendered evidence for the round-2 rate dials in tests/particle_rate_render.cpp (PR #227). What's New rev 7. |
| Atmosphere GUI (fog menu on Graphics options + fog light beams) | PR #217 (feat/fog-light-beams, open): directional fog light beams - the fog light response becomes a wedge-shaped beam in front of head/rear lamps (axial falloff, never shines backward, halo near the lamp, 30 percent of the previous radial response as floor), producer keeps lamps whose projected beam crosses the frame (cockpit own-headlights fix), and MESH_FLAG_GLASS_NO_ZWRITE (0x100000) plus a per-part semi-transparent alpha scan skip z-writes on cockpit glass so the fog pass does not black out interior transparency (video.cockpit_glass_fog, ini-only, default on - the real-asset glass attribution stays a labeled hypothesis; the synthetic harness proves the mechanism, not that real car interiors use offending glass polys). Atmosphere menu glass row ships inside #217. Pixel evidence: GL executor road frames, beam corridor lifts, outside-beam unchanged. PR #218 (feat/fog-gui-menu, open): Atmosphere submenu moves from Advanced graphics > Effect amounts onto the Graphics options page (user request; 9 rows, under the 22-item layout cap; the advanced menu is exactly at cap so the fog toggle could not join it). Building the required render harness caught a real bug: the new row's value hit the draw switch default and rendered BLANK - fixed via FrontendMenu_DrawGraphicsOptions case 0x10 (same idiom as the advanced page's case 0x30). tests/graphics_menu_render.cpp renders the real Graphics options page and the real Atmosphere submenu through the shared menu machine with label/bounds assertions and pixel + drawn-line dumps; block-glyph and DejaVu-substitute-font frames reviewed (substitute fonts - not native fonts or native pixels). No merge-order dependency: #218 has no glass row, #217 carries it. Suite 161/162 with only the pre-existing replay_controls_wiring failure. Native Mac menu pixels and cap/readability acceptance remain unverified. |

## Replay chase arrows dead after F10 (1 November 2026)

Claim: fix/replay-chase-arrows, based main 00e2a5f, todo replay arrow-key
input (user screenshot: type5 drone chase replay, arrows dead). ROOT CAUSE:
RallyData.cpp zeroed the orbit input whenever TuningPanel_PreviewActive() -
but that predicate returns g_tuneEngaged, STICKY after the first F10 press of
the session ("the tuned look stays live"). One F10 use killed replay chase
arrows until restart; the user's on-screen debug readout proves tuning was
engaged. The orbit machinery itself was always fine (replay_chase_runtime
drives mode 5 drone variant green - the harness calls View_ReplayChaseFrame
directly and never exercised the gate). FIX: both gates (KeyIsFreeCamKey and
the Update zero-path) now use ReplayChaseOrbit::InputCaptured(menuOpen,
TuningPanel_IsOpen()) - the OPEN adjust panel still captures arrows, matching
Input.cpp's own Tuning_FilterKeys(IsOpen) precedent; the sticky preview no
longer does. tests: replay_chase_orbit gains InputCaptured policy checks;
replay_controls_wiring.py had TWO stale substring expectations (the
View_ReplayChaseReset addition and the Input.cpp:748 filter mechanism) -
updated to pin the current correct mechanism, so the long-standing permanent
failure is genuinely resolved: full suite 170/170, ZERO failures (first
green). LOCAL ONLY per main 1:26; WhatsNew rev 11 collides with
#235/#239/motes rev 11, renumber at survivor rebase.

## Tree wind distance falloff (1 November 2026)

Claim: feat/tree-wind-radius, based main 00e2a5f, todo rainy replay 14-22 fps
(user's rainy chase replay: scenery CPU 17.7 ms, wind math 11.17 ms,
2,018,592 rustled verts/frame, executor encode+submit 26.2 ms, swapchain wait
17.1 ms). Cause boundary: the replacement-tree path has NO distance handling -
every replaced tree draws at full detail and pays per-vertex wind math every
frame; dense Finland forest pushes 672,864 tree tris/frame. The fix adds
video.tree_wind_radius (world units, default 150, 0 = unlimited): wind
amplitude (WindFrame.ampScale, scales BOTH sway offset and gust rustle) fades
linearly from full at 60% of the radius to zero at the radius, where the tree
takes the existing STATIC draw path and skips WindPart entirely - no feature
removal, near trees move exactly as before, no sway pop (fade band).
SceneryPack_BeginBatch now takes the camera eye from the Game.cpp caller
(g_viewNodes stays out of SceneryPack so tests link it standalone).
tree_rustle/tree_wind/tree_wind_radius remain config-only options, no menu
row (advanced page layout-locked at 22 rows, amounts page capped at 20, both
full). Counters unchanged; the rustled-verts OSD line now shows the drop.
tests/tree_wind_radius green; suite 170/171 with only the then pre-existing
replay_controls_wiring failure (fixed by #241). One frame does not prove the whole slowdown;
executor encode (2.3M verts) and GPU swapchain wait point at total tree tri
volume as the next lever (distance LOD to original cards), deliberately NOT
bundled there. That lever is now video.tree_3d_radius (world units, default
250, 0 = unlimited): past the radius a tree declines the 3D shell replacement
and the original card draws instead, with a 0.8x/1.2x per-tree hysteresis band
(first sight uses the plain radius) so boundary trees do not flicker. Added
after the 5.9 fps Finland run where trees were 1.85M of 1.9M frame triangles
(crown caps + inner core from the non-hollow crown change roughly doubled crown
geometry) and the whole-trees path took 20.7 of 20.8 ms scenery CPU. The debug
overlay's Tree draws line now ends with far cards N (declines since stage
load). Config-only option like tree_wind_radius, no menu row.

## What's New changelog (31 October 2026)

PRs #211/#212/#213 (fog lights, snow glints, weather/mote light response +
durable atmosphere preset) merged by the owner at 21:33 EET; main is 673cb4a.
feat/whats-new (#215) and feat/drone-tuning-range (#214) rebased onto it;
suites 157/158 and 155/156 with only the then pre-existing replay_controls_wiring
failure (fixed by #241).

Claim: feat/whats-new, based main 673cb4a. A "What's new" screen shows once
per content revision when the main menu is entered (ui.whatsnew_seen in
opencmr2.ini; recorded when queued so a crash cannot loop it) and stays
reachable from Options > Graphics > Screen ("What's new..." row, localized
labels). Content is curated literal lines in game/WhatsNew.h - bump
kWhatsNewRevision and add lines whenever user-visible changes ship; only
merged, truthful changes. Screen options items are looked up by value, so the
added row disturbs nothing; the auto-show hook is one marked line in
FrontendMenu_EnterMain using the same Menu_SetNextAction path as attract
mode. Pure-logic pins in tests/whats_new.cpp; suite 153/154 with only the
pre-existing replay_controls_wiring failure (net_session flakes in the full
run, passes isolated). Menu wiring, fonts and the transition have no native
or GL coverage - needs a native look. 

Update the relevant lane with tests, blockers and next handoff as it changes.
Do not overlap these claimed lanes silently or combine inactive experiments into
a road follow-up. Changes to eligibility/defaults need their own reviewed scope.

## Fog light beams + cockpit fog (31 October 2026)

Claim: feat/fog-light-beams, based main d8c25d0. Replaces the radial,
fog-factor-coupled car-light glow in fog.frag (the horizon blowout + dark
near-road mechanism) with a directional screen-space wedge per lamp
(brightest at the lamps, axial ramp so it never shines backward, halo for
foreshortened lamps), a 30% floor decoupling beams from local fog (near
road + cockpit glass show beams), soft shoulder + headroom so a bright
horizon cannot clip to white. Producer projects each beam (pos+dir*30 world
units) and keeps lamps whose beam crosses the frame (fixes own-headlights
drop in cockpit view; behind-camera drop kept). Interior cockpit meshes get
MESH_FLAG_GLASS_NO_ZWRITE (bit 20, port-side) and the parts draw paths skip
z-writes only for parts with real semi-transparent vertices (per-index alpha
scan; opaque parts and interior self-occlusion unchanged), gated by ini-only
video.cockpit_glass_fog (default 1) - the windscreen-glass poly cause stays
HYPOTHETICAL until verified against real a5/c5 interior assets natively.
The wedge is a screen-space approximation of lit air, NOT volumetric or
world-space road illumination. FogUniforms grows to 23 vec4 (beams at
offset 76) on both backends; GL keeps viewZ=0/no depth gate. Tests:
tests/fog_math.cpp beam/shoulder/headroom pins; gl_effects_runtime drives
the production fog.frag - beam brightens along direction, decays, no
backward shine, floor lights clean air, headroom dims bright scenes,
mid-beam stays unclipped, review frames frame-fog-beam.ppm +
frame-fog-road.ppm (4th frame = beams) dumped and inspected. Suite passes
with only the pre-existing replay_controls_wiring failure and the known
llvmpipe god-rays occluder environment failure (fails on parent commits
too). Native Mac Metal pixels unverified; interior transparency/sorting
regression check needs a native cockpit run with real assets.

## France1 first asset test

Claim: feat/france1-asset-test. User selected France1 first. Exact hi/lo quartets
recovered and verified; hi matches existing Ballon hash, lo differs and currently
fails old unique-contact-triplet converter guard. Keep lo road original, do not
relax it. Opaque t_1a/b2x periodic-filter/mips only, exact four high/low source
hashes, CLI --textures original|france1, stage-name+originalC3D gate, originals
preserved. No restored detail claim. People/tree motion is now mergedPR54.
Hedge/bank depth proposal accepted; regional strips are not
yet bound to screenshot's actual mesh. Native appearance/performance unverified.

## Current request: full supported scenery motion

Claim: feat/stronger-supported-scenery, based main7efec63. Keep accepted source-fit
3D tree geometry and authored arm frames. All verified spectator placements now
animate (remove Finland65%placement gate), plus fixed-feet geometry sway moves
all people on each supported card rather than one arm on a multi-person atlas.
Tree crown amplitude increases1.5%to4.5%height, applies to fitted replacement
geometry too, with fixed base and immutable source/cached vertices. Same stage
simulation clock and deterministic phase; no render-clock or physics RNG use.
This does not claim every game's asset/track is source-covered or add unrelated
object motion. Native culling/reflections/appearance/performance remain open.

## Deliberate custom-camera operator

Claim: feat/deliberate-camera-operator on main15308db. Existing camera_effects
is shake, not anticipation. New opt-in Human operator row in actual custom
camera menu saves separately on accept, Cancel does not save. Only custom
mode4 gets bounded, acceleration/slew-limited orientation lead from heading
trend and actual travel direction. No position movement, random jitter or
extra spring lag. Existing height/distance/pitch/lag and terrain-clearance
paths retained; operator suppresses old chase jitter only while active.
State per camera index, reset start/restart/disabled/discontinuous heading.
Source and actual update/apply harness tests pass; full83/83 Linux tests on
merged main ddeec08. Native feel/menu/seek/split-screen acceptance unverified.

## Historical completed batch

## Summary
User-adjustable draw distance, in-GUI debug stats (FPS + draw calls + vertices), expanded Advanced graphics options ("juice"), breakable trees, camera effects (dirt on lens, lens flare, human-operator shake), animated idle bitmaps (crowds/trees), motion blur, bloom, rain/snow particles, and directional shadows are all implemented. Everything is gated behind `[video]` settings in `opencmr2.ini` and marked `// OpenCMR2:` per the README.

## Status
- Baseline build fixed (macOS zlib `Byte` typedef was undefined under `TARGET_OS_MAC`; `game/zlib/zconf.h`).
- All 27 tests pass (22 original + `graphics_options`, `render_stats`, `tree_break`, `camera_effects`, `animated_scenery`).
- Build is clean on macOS preset (`-DOPENCMR2_SHADERS_MSL=OFF -DOPENCMR2_RENDERER_GL=ON`).
- Handoff complete: nothing in this batch remains outstanding.

## Completed changes
| Area | Files | What |
|------|-------|------|
| Draw distance | `game/FixedPoint.cpp`, `game/FixedPoint.h` (removed), `game/GraphicsOptions.h` | `video.draw_distance` 25–400% clamp, scales far plane in `View_SetPlayerProjection` |
| Debug stats | `src/render/gfx_core.cpp`, `src/port/gfx.h`, `game/Graphics.cpp/.h`, `game/Game.cpp`, `game/RallyData.cpp` | per-frame draw calls/vertices/indices/triangles; `Graphics_DebugDrawWanted()` (debug flag bit 2 OR `video.debug_draw`); FPS overlay now honors setting; draw calls + vertices on gameplay overlay |
| Texture filtering | `src/render/gfx_gpu.cpp`, `src/render/gfx_gl.cpp`, `src/render/gfx_internal.h`, `src/port/gfx.h` | anisotropic default 1→8, always requests feature, `Gfx_SetAnisotropy()` runtime setter |
| Breakable trees | `game/StageObjects.cpp`, `game/Game.cpp` | hard hit (>0x20000 speed) sets `STAGE_OBJECT_BROKEN` flag bit; tree stops colliding and is no longer drawn; default on via `video.tree_break` |
| Camera effects | `game/FixedPoint.cpp`, `game/RallyData.cpp`, `game/Race.cpp`, `game/GraphicsOptions.h` | dirt on lens (accumulates on shake, decays), additive lens flare at screen centre (sun visibility), handheld camera jitter in `ChaseCamera_BuildMatrix`; gated by `video.camera_effects` |
| Advanced graphics menu | `game/FrontendMenus.cpp`, `game/FrontendScreens.cpp` | rows: Draw Distance, Debug HUD, Texture Filtering (Off/2x/4x/8x/16x), Breakable Trees, Camera Effects, Animated Scenery, Motion Blur, Bloom, Particles, Shadows; saved to `opencmr2.ini` |
| Pure helpers | `game/GraphicsOptions.h` | clamp/round-trip helpers for draw distance, anisotropy, lens dirt, shake amplitude, flare brightness, motion-blur mix, bloom intensity, shadow bias |
| Tests | `tests/graphics_options.cpp`, `tests/render_stats.cpp`, `tests/tree_break.cpp`, `tests/camera_effects.cpp`, `tests/animated_scenery.cpp`, `tests/motion_blur.cpp`, `tests/bloom.cpp`, `tests/shadows.cpp` | TDD for clamp mappings, renderer counters, broken flag, dirt/shake/flare helpers, anim frame advance + texture indexing, blur/bloom/bias mappings |
| Animated bitmaps | `game/GraphicsOptions.h`, `game/Game.cpp`, `game/Sector.cpp`, `game/Graphics.h`, `game/FrontendMenus.cpp`, `game/FrontendScreens.cpp` | `video.animated_scenery` Off/On row in Advanced graphics (default off). `STAGE_OBJECT_ANIMATED` flag bit; per-object frame/timer state in a global table (cleared on stage unload); `AnimObject_Texture()` swaps the current cycle frame into the draw path (immediate and deferred); menu row saved to `opencmr2.ini`. |
| Motion blur | `src/render/gfx_gpu.cpp`, `src/render/gfx_core.cpp`, `src/render/gfx_internal.h`, `src/port/gfx.h`, `src/render/shaders/motionblur.*`, `game/GraphicsOptions.h`, `game/FrontendMenus.cpp`, `game/FrontendScreens.cpp`, `tests/motion_blur.cpp` | `video.motion_blur` Off/On row; full-screen blend of current frame into previous frame (mix factor from strength); SDL_GPU implementation, OpenGL stub |
| Bloom | `src/render/gfx_gpu.cpp`, `src/render/gfx_core.cpp`, `src/render/gfx_internal.h`, `src/port/gfx.h`, `src/render/shaders/brightpass.frag blur.frag composite.frag`, `game/GraphicsOptions.h`, `game/FrontendMenus.cpp`, `game/FrontendScreens.cpp`, `tests/bloom.cpp` | `video.bloom` Off/On row; bright-pass extract, separable Gaussian blur, additive composite into the scene; SDL_GPU implementation, OpenGL stub |
| Particles | `src/render/gfx_gpu.cpp`, `src/render/gfx_core.cpp`, `src/render/gfx_internal.h`, `src/port/gfx.h`, `src/render/shaders/particle.vert particle.frag`, `game/GraphicsOptions.h`, `game/FrontendMenus.cpp`, `game/FrontendScreens.cpp` | `video.particles` Off/Rain/Snow row; simulated and rendered entirely in the port layer (screen-space billboards), no game-code changes; SDL_GPU implementation, OpenGL stub |
| Directional shadows | `src/render/gfx_gpu.cpp`, `src/render/gfx_core.cpp`, `src/render/gfx_internal.h`, `src/port/gfx.h`, `src/render/shaders/common.glsl fixed.frag fixed3d.vert fixedtl.vert shadow.vert shadow.frag`, `game/GraphicsOptions.h`, `game/FrontendMenus.cpp`, `game/FrontendScreens.cpp`, `tests/shadows.cpp` | `video.shadows` Off/On row + depth bias; 1024x1024 shadow map from a directional sun light rendered before the normal pass, sampled with PCF in the fragment shader; SDL_GPU implementation, OpenGL stub |

## Key references
- `StageObject` struct: `game/Sector.h:36` (disk record 0xa0 bytes; `pMesh` at 0xc, `flags` at 0x10)
- `SectorObjectEntry`: `game/SectorObjectEntry.h:20` (runtime; `pObject`, `pBounds`)
- Collision/draw share `StageObject` instances (RallyData.cpp:7422 draw list build, 7458 collision entry)
- Draw loop: `Game_DrawStaticStageObjects` Game.cpp:2321; object draw via `Graphics_DrawMeshLOD` or queued `StageObjectDraw`
- `g_sunVisibility` (StageObjects.cpp:6156, set at 6814) for flare brightness
- Settings: `Sys_GetOption`/`Sys_SetOption` (src/platform/sys.cpp:1204)

## Build/test commands
```
cmake --preset macos -DOPENCMR2_SHADERS_MSL=OFF -DOPENCMR2_RENDERER_GL=ON
cmake --build build/macos -j 8
ctest --test-dir build/macos
```

## CI execution efficiency handoff

Claim: ci/deduplicate-native-checks-final. Preserve six native build targets,
existing tag release dependencies and artifacts. Remove feature-push/PR duplicate
execution, ignore docs-only automatic changes, cancel obsolete PR checks only,
and bound jobs/individual CTests. Manual full checks remain available. No new
cache/storage/upload permissions. Six policy tests and actionlint pass; revised
workflow execution remains unverified. Existing credential cannot write workflow
files, so this change is a user-applied patch on a separate branch/PR, not a
published workflow. Windows portability repairs remain separate PRs. Revert
this one commit through a PR if the execution policy needs to be rolled back.


## Current requested steering

Claim: feat/wiper-w-toggle. User requests stronger people/tree motion, all-track
rounding, W wiper toggle and actual in-app remapping. Wiper change is isolated:
physical W default, saved explicit key retained, rising-edge continuous toggle
independent of dirt strength. Does not clear any driving bindings. W may conflict
with user WASD presets; current source-only review cannot inspect their saved
controller file. In-app original driving reconfiguration exists through Controls
and device configuration, but wiper is outside its nine actions. Controls now adds a separate wiper-key capture row, with release-before-capture,
Escape cancel and refusal of driving-key conflicts. Implicit W is disabled when
active keyboard driving uses W, rather than stealing acceleration; explicit saved
choices are retained. Native menu pixels/navigation remain unverified.
All-track rounding remains source-gated Ballon only until paired source/layout
and FIN/native validation can extend safely. No arbitrary object animation.

## Cockpit W toggle failure follow-up

Claim: fix/cockpit-wiper-toggle. Native owner report: 3D blades always on in
rain and W has no effect. Confirmed source mismatch: PR53 toggles the added
screen-dirt overlay; CarInterior_UpdateWiperSweep independently re-enables the
actual cockpit blade modes from rain and ignores that option. Fix the shared
control path and test actual rain/press/held/release/off/park/on transitions,
not only a pure bool helper. Preserve rain-dependent speed, CIN blade limits,
remapping and driving conflicts. Native behavior remains failed acceptance
until a new build is tried. Dust cost regression is the other current priority;
hedge/bush/grass additions remain saved and paused, not lost or complete.
## Driving remapping menu reachability

Claim: fix/driving-bindings-menu. Native report says only Wiper rebind is
available. Source reproduction: Controls exposes two opaque controller rows;
the device configuration's sole link to ten existing binding actions is labeled
Back (localized 0x67). Selecting apparent Back actually enters bindings, so code
existence was not a usable UI. Make that action explicitly Rebind driving
controls, label the bindings save action and player rows. Test constructed menu
links and actual action traversal/capture/save. Native pixels/navigation still
need owner's check; do not tell them an unverified hidden path is usable.
## Heavy dust cost follow-up

Claim: perf/dust-shared-detail-noise. Native screenshots show lower FPS during
heavy dust; varying camera/time and recording mean this is not a controlled
bottleneck measurement. Inspect actual kernel and reduce repeated work without
changing density/shape first. Shared world detail noise is independent of lobe
and now computed once per ray sample before the lobe loop. The lazy branch
variant was byte-identical but slightly slower on llvmpipe, so was rejected. Preserve depth/HUD,
fallbacks, sample counts/defaults and compare actual shader pixels, not source
syntax alone. Mac same-camera/weather frame-time acceptance remains required.
Wiper PR57 and Controls PR58 stay separate; scenery additions paused.

Local synthetic240x160 draw-query evidence, not Mac gameplay FPS: interleaved
40timed samples each, dense32lobes original median6.410ms vs shared5.157ms;
sparse3smalllobes original.0943ms vs shared.0856ms (noisy short draws).
These measure llvmpipe/software rasterization only.120 before/after actual
compiled-kernel outputs byte-identical across dense/empty/occluded/orbit cases.
No sample-count, shape, pool, compositor, default or fallback change. Native
same-camera/weather heavy-dust comparison remains open.

## Helicopter camera operator refinement

Claim: fix/helicopter-camera-framing. Owner screenshot/steering asks stable
helicopter following, occasional late reframing after a turn and slight
overshoot, not continuous anticipation or shake. Test bypass of original spring
only while customized operator mode is on; never overwrite saved lag. Native
label lost its uppercase H/O. RESOLVED (23 Dec 2026, root cause in the original data):
in-race menus draw with font slot 1, which is general\\hel_20pt from
Game/Bigfiles/com640/com1024(+C).bfl. In all four archives that font maps no
uppercase letter (82/84 codes: lowercase, digits, punctuation), and
Font_DrawText skips unmapped characters, the same as the original. The loader,
glyph table and distance field are not at fault. Lowercase is the in-race style
(the label is now "drone: on/off"). Capitals would need glyphs the font does
not have. tests/inrace_font_glyphs.py (OPENCMR2_DATA, skips without data)
fails on "Human operator: On" and passes on the current labels. Native feel,
projection and menu acceptance stay open. Dust59 and cockpit57 remain separate.

Refinement validation:86/86Linux tests. Actual ChaseCamera_Update confirms custom
operator spring bypass and immediate original-lag restoration while keeping saved
lag unchanged; temporary isolated INI only. State fixture confirms mirrored turns,
cut/NaN/dt resets, per-view independence, bounds, return to stable framing and a
small single overshoot. Synthetic .3rad/s turn after calm produces -8.4deg lag,
+.32deg overshoot, then zero; not a native gameplay claim. Label regression calls
actual Font_DrawText with a deliberately lowercase-only glyph map: old uppercase
H/O vanish, new lowercase label emits both. Original font pair unavailable, so
this is a source-path regression, NOT native-font/pixel acceptance. Loader slot1
is Fonts/general/hel_15pt in frontend, hel_12pt in-race (.pcf+.tga). Native
menu and helicopter feel must still be checked in owner build.

## PR59 CI repair follow-up
All failed Linux job logs show recipe tests missing PIL. Exact desktop workflow
requirements-install patch held separately because credential lacks workflow
scope. Linux CI dependency gap since closed: build.yml and verify-main.yml install
tools/scenery-patch/requirements.txt (Pillow, numpy) before CTest.
Windows enhancements_test link failure came from redefining private as public,
changing static member mangling. Use existing public SetGameHDPath, same save
assertions. Explicit string headers repair wiper and camera Windows tests.
Both human-merged camera/wiper and dust notes retained above. Native CI pending;
no merges, dispatches or reruns performed.

## Accepted graphics CLI options follow-through
Claim: fix/graphics-cli-options. User command used --textures=france1, silently
passed through rather than selecting texture preparation. Accept equals syntax
for recognized valued enhancement flags, preserving separate-token form. AA
CLI overrides were accepted/logged but GPU constructor read saved-only settings;
use the same override-aware startup selector in constructor and runtime tests.
No saved defaults/profile change. Test full user's combined flags with synthetic
helpers, not proprietary artwork or a claimed native renderer acceptance.
Validation87/87Linuxpass: full user's combined argument form through actual binary
with isolated synthetic helper outputs dispatches textures/roads/scenery/cars.
Invalid/empty equals values fail. Actual Platform_Init per-launch AA request feeds
same GPUStartupOptions::Read used by GPU constructor, saved-only reader stays0,
INI remains byte-identical and subsequent no-flag launch restores saved0.
No native frame or active AA/MetalFX success claim. MetalFX still needs compatible
upscale/extension and reports encoded/fallback; input render above output is not
an upscale recommendation. Font174/174 vectorized log covers existing glyph cells,
not proof of uppercase code coverage; native lowercase label check remains open.

## Native camera rejection: world-space inertia
Claim: fix/world-inertial-helicopter-camera. User rejected rear-attached aiming;
requires independent camera inertia, car can turn before camera follows, distant
helicopter/long lens, wider turns/tighter fast straights. Previous spring bypass
and orientation-only offset were wrong. Replace with simulation-owned world
position/velocity, trailing heading, damped aim and actual projection zoom. Off
restores untouched original settings. Verify real built records, not graph only;
synthetic visuals cannot establish native feel or terrain clearance acceptance.
Validation87/87Linuxpass, finalfocused4/4 after saved-tilt regression. Real
ChaseCamera_Update/BuildMatrix now shows car yaw30deg without immediate camera
world orbit/forward rotation, viewpoint farther back and projection zoom wider
with steering. Repeated draws don't step world physics. Original spring path
restored, saved lag untouched/off returns original custom path; per-view state,
teleport/cut/bad-input resets covered. Saved custom tilt offset relative to
original default carried into independent look-at basis. Synthetic geometry/path
pixels inspected (world trajectory and lens1.46turn vs1.85straight fixture), NOT
native game/terrain/collision/feel proof. Steering is an input cue before body
rotation, not route knowledge or guaranteed anticipation of an unseen corner.
Native rejection remains open until owner tests this distinct architecture.
## Wiper binding beside driving actions
Claim: feat/wiper-driving-control-row. Move shared wiper-key row from Controls
landing page into the actual driving bindings list beside camera/look-back.
Retain extension INI key, never enlarge nine-key packed save layout. Both player
binding pages expose same global wiper binding; not independent new per-player
wiper actions. Preserve release-before-capture, Escape/conflict behavior and
actual merged cockpit update. Include current unsaved driving edits in conflict
checks. Tighten list spacing32 vs36 to retain Save row, verify actual draw layout.
Verified actual Menu_Update selection into W capture from both player pages,
release-before-capture, unsaved edited driving-key rejection, Escape, preserved
nine-key tables. 88/88 Linux tests pass. Actual draw-call layout fixture confirms
keyboard11rows+joystick12rows fit480p at32px spacing (last baseline442 for12).
Synthetic preview inspected; native atlas/Mac pixels still acceptance gate.

## Tracking-drone framing and terrain follow-up

The optional human-operator camera still has its independent world position,
velocity, orbit heading and steering-sensitive lens. It now follows closer
(9-14 nominal units, height 7-10, 1.3x transient tether), aims ahead, and keeps
normal-projection player framing near the lower third. Saved custom pitch/FOV
can intentionally change that framing. Other camera modes and saved settings
are not changed.

Simulation update checks collision-ground height along two 24-sample corridors
(player to camera and forward aim to camera), plus the predicted camera point.
A bank can pull the camera closer along its inertial direction before requiring
more altitude. Rise clearance is immediate, descent limited to 2 units/second.
Grounded corridor endpoints prevent a forward aim buried in a crest from
creating runaway altitude. Previous lift is removed before advancing the free
world spring, then reapplied as a constraint. Draws never advance it.

This is heightfield terrain avoidance, not a general scene raycast. Off-mesh
samples are unknown, not a clear-view certificate. Very thin geometry, vertical
faces and tree/hedge billboards outside collision terrain are not guaranteed.
Native Mac validation on the user's bank/crest/fast-curve case remains required.
The synthetic framing probe is a diagnostic, not game footage.
## Shared graphics-strength interfaces (work in progress)
MacOpenGL+Metal requested. GLexecutor owner uses existing effect setters plus
SetSunScreenPosition(x,y,visible), normalized top-left screen coordinates, and
SetShadowQuality(resolution,softness), softness0..100 maps PCFradius0..4texels.
Sharedfixedshadowshader uses shadowParams.z as texelradius and sampler7.
Mac builds now default OpenGL inclusion ON, Metal remains default primary.
This interface step alone does not claim working new controls or Macnativeproof.

## Metal-first effect activation checkpoint
Saved/per-launch requests now call actual SDL_GPU setters after device creation,
and Detail Apply uses the same reader. No INI/profile writes at startup. Nonzero
grade requests use restrained non-neutral temperature/tint/saturation/contrast;
zero blend is neutral. Added bounds and explicit amount keys (menu work separate).
Motion history is seeded before first blend, reset on toggle/resize. Bloom blur
now supplies a real integer tap count in a padded block, not float0 in that slot.
Shadow target/viewport/scissor honor selected resolution and PCF texel radius.
Rays use projected visible stage sun, not fixed screen location; offscreen skips.
Per-frame state changes log encoded passes and submission acceptance separately.
Neither encoding nor submission claims completed GPU work or native pixel proof.
MetalFX remains fallback on unsupported/downscaling presentations. Grounded
native case 2214x1440 -> 1280x832 is a downscale, not an upscale success.
GL executor/controls are a separate upcoming patch, not claimed by this one.
Native Mac stage/gameplay and frame time still require owner test.

Actual generated fullscreen vertex UV test catches quarter-image sampling:
old p*.5 did not span source. Fixed to p; GL-translated real shader test passes.

## Route-aware lateral drone refinement
Native feedback likes base inertia but requests physically moving outside a bend
for road visibility, including left of car in supplied right bends. Read actual
selected-stage .cat route and each car's race-progress segment. Preview12/30units
ahead across at most16nodes; don't nearest-search across hairpin legs or use
body yaw during a slide. Upcoming bend drives bounded6unit lateral target in the
existing world spring, route tangent steers orbit, route point steers damped aim.
Ground corridor also checks farther route point. Missing/degenerate/far/stage-end
preview falls back to existing inertia. No always-left rule, rigid attachment,
route rewriting or car physics change. Mirrored bends, drift-opposite-heading,
loops/finish/missing data and actual runtime matrix wiring covered.89/89Linux
pass; synthetic projection inspected, native road/vegetation visibility remains
acceptance gate. Route is coarse and not a full render-geometry visibility solver.
## Launch choices and runtime effects OSD
OSD has Off/FPS/Detail choices. FPS remains one line. Detail adds sanitized
launch choices (trees, crowd, wind, roads, textures, names, car-skin presence and
CLI effect override count), never absolute paths or raw command line. Requested
vs encoded states come from previous actual SDL_GPU frame, including precipitation,
submission acceptance and MetalFX fallback. Encoded does not mean completed pixels.
Mode/reset clears stale status; unsupported/unwired executor reports unknown.
Layout width expands for detailed diagnostics, bounded at640/480 and higher.
Tests cover source-summary privacy, CLI override count, status roundtrip and
13line glyph bounds. Native font/pixels remain required. GL status joins with
its separate executor integration, not falsely reported active in this patch.

## OpenGL effect executor integration
Integrate reviewed GL-only executor atop human-merged Metal66/camera67/OSD68.
No SDL_GPU file changes. GL startup and Detail Apply now use same bounded reader;
entering menu no longer forces effects off. Bloom, temporal history, depth blur,
projected sun rays, analytic grade, added rain/snow, opaque-only shadow path and
quality/softness setters have real execution. First history frame seeds without
blending; toggle/resize resets. GL3.3-safe fullscreen source orientation/whole UV,
std140 padding, feedback avoidance and complete state-cache invalidation covered.
OSD encoded bits follow successful GL calls, not option requests. Shadow excludes
alpha foliage; depth includes HUD and is nonlinear; fixed shadow origin/direction
remain limited. AA request honestly skips in GL, MetalFX not applicable.
Actual synthetic runtime pixels inspected and tests pass forced GL3.3/GLSL330
llvmpipe. Full Linux build/tests pass. Native Mac GL compile, game pixels and frame
time remain acceptance gates, not inferred from software Linux tests.

## GL spatial AA omission corrected
The AA pass in PR69 was omitted, not impossible on OpenGL. Reuse generated
spatial_aa.frag GLSL330 via existing post framework at effect8, before bloom.
Read override-aware option at device creation, keep defaultoff. Separate target,
linear clamp, reciprocal resolution and padded UBO; success sets encoded bit1.
Failure retains source, never claim executed from request. Actual GL3.3 executor
pixel tests cover changed edge pixels, alpha, exact flat colors, off identity,
stacked effects/ordering, resize and normal draw state restoration. Full90tests
pass. Native Mac output/performance acceptance remains open.
## Strength-controls checkpoint
Effect amounts subpage18rows/3pages, bounded22itemMenu capacity. Uses actual
keyboard/controller menu navigation, all-size draw tests and no writes on Enter.
Real shared effect strengths and shadowquality, conservative35%blurUIcap. Split
camera shake/lens dirt/flare with legacyfallback; scaleactualRGBadditiveflare
insteadineffectivealpha. Windscreendirtfractionalaccumulation scaled, dustvolume
density+fallbackopacityseparatefromweather/debris, cubeStage/64/128/256reloadquality.
No profile/save migration. BothGL/Metalruntimefoundationshumanmerged69. Actual
menu-coordinateillustrationinspected, notnativeatlas. Lensoverlaysretainexisting
projectedchallengepath, nofalsegameplayclaim. Auto-weather/autofocus/reflection
blend/distance+shadowgroupingnotinthischeckpoint; see docs/EFFECT-AMOUNTS.md.
## Session checkpoint (PRs #137-#145)
Merged to main, all source-only and not native-verified on the Mac: #137 camera readout, per-type camera move, F10 panel, tyre debris, tyre-track length/history; #138 `--all-trees`, `--tree-coverage`, `--spectator-gain`; #139/#140 bush index entries; #141 test-only CI fix; #142 F10 panel drawn on sprite layer 3 (layer 4 draws before the 3D scene); #143 `--tree-rustle 0..300` (default 100) and `--spectator-irregular 0|1` (default 1), texture-coordinate shift only.
#144 caches the crowd mesh template (counts logged, no timing claim). Bush converter path: no stem when the source canopy reaches the ground, crossed planes for the Finland leaf-strip bushes.
Open: whole-stage tyre-track persistence, Hi/Lo and other-rally exporter coverage, bsh_st1/forest/hedge strips, drone FPS profile (needs native profile), curved-road generalisation, native confirmation of #137/#142/#143, macOS CI never started.

## Gameplay-first drone follow (30 October 2026)

Claim: feat/drone-gameplay-follow, based on the batch-9 CI-fix lineage.
The clarified voice request supersedes the independent route-tangent orbit:
steering readability wins, with light inertia rather than a detached TV camera.
Normal continuous-turn orbit lag stays near two degrees; abrupt inputs may
briefly exceed that rather than snap onto a hard angular clamp. A substepped
world-position/velocity spring bounds acceleration, with angular-velocity
feed-forward for fast lateral tracking. Route preview still supports lift,
but no longer selects an outside-bend orbit. Acceleration creates a small
fall-back; braking approach settles without overtaking the car. A behind-car
emergency boundary remains for extreme discontinuous inputs, not normal stops.
Existing terrain, reset, opt-in/classic and per-camera paths
remain. No new setting or default enablement.

Four focused local CTests pass, including actual ChaseCamera_Update and
CameraOperator_Update/Apply wiring. New fixtures cover 25/60/120Hz, turns,
reversals, heading wrap, left/right symmetry, emergency stopping and settling.
Old tests requiring a detached orbit were replaced because they contradict
the clarified request, not relaxed as a substitute for intended behavior.
Native Mac gameplay/feel/graphics/performance remain unverified. No hosted
run or publication until the approved CI limits are merged and verified.

Broad local build was attempted, not green: unchanged SceneryMotion.h lacks
a direct size_t declaration under this compiler (animated_scenery tests).
A standalone compile of the base header reproduces it. No suppression or
unrelated fix is included in this camera patch.

Continuity follow-up: removed the initial hard angular and fore/aft clamps.
World-position finite-difference acceleration stays below 850 units/s^2 in
25/60/120Hz discontinuous heading-wrap, reversal and braking fixtures; normal
trace max orbit 1.73 degrees, view 2.31 degrees, lag -0.44..0.035 world units.
Approximate gameplay feel is not a literal two-degree invariant. Adjacent
SceneryMotion cstddef fix has its own commit with standalone red/green proof.
Full build now succeeds; full CTest run is 125/130, with five aborts in
network, frontend and controller paths (Zig runtime safety checks in unchanged
code). Those failures are not suppressed and baseline reruns remain needed.

Exact baseline comparison completed: all files changed by this candidate were
restored to 3861bc9, retaining ONLY the isolated cstddef build prerequisite;
the same compiler, runtime configuration and five test targets were used. All
five failures reproduced at the same unchanged code paths. Candidate source
was then restored and four focused camera tests passed again. The acceleration
assertion now derives from the actual 800-unit/s^2 integration cap plus 5%
finite-difference/float tolerance, not an arbitrary margin above one trace.
That cap is an unvalidated gameplay tuning choice, not physical proof of feel.
Emergency braking is mathematically continuous but still rapid in the trace.

## Current native-regression candidate (30 October 2026, 16:11 EET)

Integrated merged batch9 ef25e57. User screenshots show drone with tunnel and
streak active; View_IsDroneCamera incorrectly used player index for arrays
indexed by alternating camera-record slot. It now maps active slot + player*2
and requires actual type5. Linked regression covers both players/slots, stale
record/classic rejection and speed-FOV bypass; old query fails, fix passes.
Space replay helper was already fixed in batch9; added linked actual raw-key
update pause/hold/release/resume/reset test, passing without runtime code edit.
Terrain samples could raise by 8 units immediately but descend slowly. Added
alternating sample red/green test; limit rise to3units/s, preserve2units/s
descent. Ground corridor remains heuristic: abrupt true obstacles may clip.
Nine focused CTests pass. Native screenshot's FPS drop remains open: nested
scenery/tree/wind timers cannot be added or subtracted into a GPU conclusion.
Camera roll is separate future opt-in work, not in this candidate. All patches
reviewable, merges owner-led, CI intentionally skipped on old stack workflow.

Startup identity: compiled Git SHA/branch/exact-tag/tracked-dirty status now
prints before startup and with --version. Always-run CMake generator refreshes
on rebuild (write only on change), no runtime Git dependency. Source archives
explicitly report metadata unavailable. Temp-repo regression covers commit,
branch, exact tag, dirty edit, detached checkout and stable unchanged output.
Current full build succeeds; 127/132 tests pass, same five previously reproduced
local Zig runtime baseline aborts. Nine focused camera/replay checks pass.


## Fixed Finland1 strips and cutout texture follow-up (30 October2026)

Separate from pinned PR184208ffae, never changing that delivery. Added82
full-canvas2x cutout variants:76forest-strip variants across Finland/France
hi/lo source archives, six Finland wooden-fence variants. Source/output hashes,
rectangular dimensions and full mip chain are checked. Premultiplied RGB and
nearest-achievable alpha-test coverage mips; interpolation, not invented detail.
No original or derived artwork is included. Six shadow masks stay original.

Fixed Finland1forest material runs take a separate exact original position/UV
hash allowlist and strict four-corner planar/full-canvas fit. Ninefold
triangulation adds shallow relief and perimeter/feet-fixed optional wind, all
clamped within original quad axis-aligned bounds. Original mesh/collision
records, physics, placement and material/light/fog binding are untouched.
Two degenerate-axis parts cannot sway; one nonplanar part stays original.
This is NOT individual3Dtrees or completed universal geometry coverage. Fence
work is texture-only. Other track geometry is unchanged. Greece sources arrived 1 Nov
(gre01hi/gre01lo/grehit/grelot, verified CMPR + content-identified). Greece1
bush/tree sheet relief is on feat/greece1-brush-strips: 51 strip-part
identities (hi==lo geometry) extracted by the new committed
tools/scenery-patch/strip_sources.py (validated 58/58 against the Finland1
tresh hashes), 12 exact-source cutout recipes in uprez-textures.json,
stage/stem gates extended (gre01 temp.c3d hashes, bsh_sh1/tre_s1).
Screenshot wall mapping: bsh_sh1* are the roadside bush cards by texture
review; native visual acceptance still owed. Existing command opts in; --trees original disables this
geometry, --textures original disables these texture and strip paths.

Full local build passes;136/141tests pass, same five known baseline Zig
aborts. All144Finland indexed textures passed actual runtime upload/all-mip
comparisons and stage/identity/reset guards. Actual original temp.sht probe
accepted785material runs, retained one, submitted43,740triangles;783runs show
wind motion and all source bytes stay immutable. Runtime executor stubbed,
not native Metal acceptance. CPU-rasterized submitted vertices/source pixels
inspected privately. Native appearance/performance/culling remain open.
Actual binary --asset-upgrades --prepare-only resolves all three private
cache roots from owned archives. No merge, hosted run or release requested.


## France1fixed hedge/tree-wall follow-up (30 October2026)

Separate candidate off185bef5ab3, prior pinned deliveries unchanged. Live owned
France1hi/lo originals recovered; stage identities match runtime gates. Original
fixed `bsh_st1a-f` hedges and `tre_w2a-d`/`tre_wla` walls added to exact
position/UV allowlist. Most source quads are warped, so preserve both original
triangle domains/diagonal, barycentric mapping and edge coordinates rather than
relaxing full-canvas billboard planar fit. Warped support only after exact source
gate; Finland stays strict planar. Source vertices/physics/collision untouched.
All generated positions remain within original quad AABBs. Material/world/live
light/fog states remain original. This is shallow relief, not a solid3Dhedge.

Added12hedge and6France barbed-wire texture variants. Total186indexed private
2xoutputs, all actual hi/lo runtime upload/all-mip comparisons, stage/identity/
reset guards pass. Six shadow masks original. Both France hi/lo actual temp.sht
runtime probes accept749material runs, submit50,868triangles;748parts move,
one degenerate-axis part stays still; source bytes immutable and bounds pass.
Finland regression remains785accepted/1nonplanar retained/43,740triangles/
783moving. Runtime executor stubbed, native Metal/culling/FPS unverified.
Private CPU raster of actual submitted France hedge/wall vertices inspected.
Greece still source-blocked, no repeated ask. All-track/solid reconstruction
remains open. No human merge, hosted run or release requested.


## France1opaque terrain2x follow-up (30 October2026)

Separate off186b527069, no prior pin changed. Actual original France1temp.c3d
material/UV/alpha inventory found51uncovered opaque terrain materials after
excluding bridge/cropped/alpha materials. New hi/lo102outputs bring exact-source
2xmanifest to288. Explicit edge-clamp filtering follows original material clamp
routing, UV dimensions and originals unchanged. No new detail/physics claim.
Runtime manifest bound raised32KiBto128KiB: expanded manifest exceeded old bound;
real upload test caught the all-textures refusal before publication. Added test
for runtime metadata synchronization, unique output names and51-per-archive
coverage/policy. Six focused recipe tests pass, full build succeeds and136/141
normal tests pass with same5baseline Zig aborts. All288owned-source runtime
uploads/all-mips/stage/identity/reset checks pass, including rectangular terrain.
Inspected actual uploaded mip0vsoriginal pixels privately, no native GPU claim.
Original broad644scope not claimed; object/atlas texture coverage, other stages,
solid geometry and Greece originals remain open. No merges, tags, dispatches,
releases or artifact writes requested. Exact commands/source PR for human test.


## Cohesive terrain/trackside2x follow-up (30 October2026)

Build on187cd91bdb (not yet delivered to user; user last has186). Add50original
fixed temp.shtmaterial hi/lo variants:10Finland banner variants,40France wall/
guardrail/banner/static-ribbon variants. Full-canvas source UV usage verified
from actual stage meshes.338indexed2xoutputs total including187terrain.
Texture-only, no source/geometry/physics change. All338actual runtime owned-source
upload/all-mip/stage/identity/reset checks pass. Premultiplied alpha/mip histogram
optimization byte-identical across all338payloads plus manifest; avoids repeated
pixel scans. Seven recipe tests pass; full136/141same5baseline Zig aborts. Actual
uploaded output pixels inspected privately, not native gameplay. Scope still
excludes unknown object/atlas textures, other stages, solid reconstruction,
shadow masks and Greece source dependency. Prior184-187pins unchanged. New
cohesive command should replace186for user, including held187terrain coverage.

## Native338texture preparation repair (31 October2026)

User mainb17749cc8aa6build succeeded, then source-checked texture preparation
refused a reviewed output mismatch. Exact native ARM cause not reproduced.
Old338recipes pass local Pillow10.4/11.3/12.3. Avoid assuming cache corruption.
Portable integer-only resampling replaces native float Lanczos for stage-uprez;
all338digests regenerated/reviewed and runtime upload/all-mip/stage/reset tested.
11helper tests pass. Full application build,136/141CTest with5same known Zig
baseline aborts. Native ARM/gameplay/FPS still unverified. This repair targets
main338directly;190opaque-object expansion stays separate and unchanged.

## Native frontend camera readout lifetime crash (31 October2026)

User ARM report pins crash to View_GetCameraCarOffset Car.cpp8419, via debug
readout during frontend challenge scene after world replacement. Null-only
Car_Getchecks permit stale freed slots/unspawned matrix pointers. Presentation
lookup now checks current buffer/count, exact slot membership and embedded
physicsMatrix identity before reading. Also guards adjacent speed-FOV/move
presentation readers. No legacy allocator/physics/source geometry changes.
Regression uses freed pointer poison, exact reported invalid pWorld, new table
before spawn, smaller replacement allocation and both valid views. Old main
aborts the regression on invalid-pointer dereference (Zig null-page check);
repair passes. Full build and137/142CTest,
same5baseline Zig aborts. Native Mac stage transition retest still pending.

## User reference settings (2026-11-01, native M2, NOT defaults - respect in fog/light work)
From four user screenshots (Finland1 snow, chase cam type 4, Subaru):
- fog: encoded amount 70, glow 100; fog evolve 60 (100 neutral clears thickens); fog light response 100
- air motes on, amount 500; snow glints 100; snow material OFF (video.snow_material=0)
- speed fov 100; speed streak 100; tunnel vision 130; motion blur 60; dof off; radial speed lines off; vapor trails on
- tyre debris 400; dust/snow plume 200; wheel spray 200; exhaust smoke 200; wheel splash 200; backfire sparks 200; rain/snow amount 200; cockpit speed fov 25
- camera chase type 4 (move family 0.05 units:0); corner tilt 30; drone distance 50, height 100
- fog culling row NOT visible on tuning pages 1/43, 19/43, 43/43 at the time; since then the F10 panel has a "Fog draw cull" row (game/TuningPanel.h, video.fog_cull)

## Fixed: fog beam wedge direction (rear lamps)
FIXED (verified 23 Dec 2026): near-plane lamp clip 4442ae8, true projection #256,
world-distance forward falloff #375, backward-beam gate 820c5e2. Original report:
Beam end 30wu along lamp dir can sit behind the camera (rear lamps in chase view);
FixMatrix_ProjectWorldPointToView returns sentinel (-100,-100)px, producing a wedge
drawn toward the upper-left corner = red streak up the left snowbank (user report
2026-11-01). Fix: clip lamp->beamEnd segment at the near plane in view space
(StageObjects.cpp fog-light projection block) before projecting.

## Fog light camera fixes (1 November 2026)

Lamp-side near-plane clip (bonnet/bumper cams no longer drop lamps within 1u when the beam crosses into view; anchor at the crossing, no depth gate on a clipped anchor) and projection-independent depth gate: GfxFogLight.viewZ (world units, SDL_GPU-only, vote-dependent) replaced by depthRef (raw depth-buffer value 1 world unit in front of the lamp, from CGraphics::m_projection33/43 game-side; GL executor remaps into its half-range buffer), so the gate runs on BOTH renderers even when the near/far vote is ambiguous - the cockpit dash-spots failure mode. Rendered-pixel evidence: tests/fog_beam_render.cpp scenarios (near-plane-crossing rear beam, occluded-lamp gate-off, near-plane lamp wedge) through the real GL executor + fog.frag. Residual: if a real cockpit dash does not write depth, the gate cannot see it - needs native verification. R look-back glow: harness scenario added (camera 180 degrees, rear beam toward the camera) - the wedge keeps its true screen side and never mirrors to the upper-left; the pre-#233 sentinel geometry is consistent with the glow beside the left spoiler support, and the corrected mechanism is pinned by pixel assertions; the user's exact screenshot-specific cause and real-asset lamp alignment stay unverified natively.

## Windscreen dirt and real wiper sweep (1 November 2026)

Branch feat/windshield-wipe. Replaces the old flat fullscreen windscreen
tint with a per-glass dirt map that only the real 3D wiper blades clear.

- game/WindshieldDirt.{h,cpp}: 96x64 per-view dirt + wetness maps, a
  trapezoid glass mask (v 0.04..0.66 with pillar taper - approximate; exact
  per-poly glass mapping is a native follow-up), driving spatter hooked
  into the two existing Race.cpp dirt-accumulation sites, and a wipe that
  removes dirt along the blade's arc band: wet sweeps smear part of the
  removed dirt to the trailing rim, dry sweeps leave up to 1/8 residue.
  Wetness follows StageObject_GetViewWeatherField54; dirt decays over a
  64-frame sweep so it does not accumulate forever.
- Clearing is driven by the REAL blade state (g_carWiperStates +
  g_carInteriorProfilePointers, cockpit slots only, direction-reversed
  handled): in dry weather the blades stay parked and dirt only decays.
  This is a behavior change from the old 2D white-bar overlay, which moved
  regardless of the 3D blades and is removed from CameraEffects_DrawOverlays.
  The 3D blade animation itself is original behavior, untouched.
- The overlay draws a 96x64 BGRA grime texture as one alpha-blended TL quad
  through gfx_core, so it runs on GL and SDL_GPU alike; cockpit only
  (camera type 3). The old g_windscreenDirt global is now write-only
  (kept; removing it is a separate cleanup).
- Evidence: windshield_dirt unit test (masking, determinism, wetness,
  wet/dry wipe, decay) and windshield_render, which builds a real dirt map
  and runs the real Windshield_DrawOverlay through gfx_core -> GL with
  readback: glass darkened toward the grime tint, the wiped arc stays
  clean, the dash band untouched. Harness GL, not native Mac Metal/OpenGL.
- Pivot position and arc band are an approximation of the original blade
  sweep (profile maxAngle as the band); exact blade-tip tracking against
  the interior model is a follow-up.
- **Glass-registered dirt (5 November 2026, native feedback on #336):** the
  full-screen 2D quad is gone. Native reports: dirt looked like it was on the
  driver's visor and appeared where there is no glass; wipers did not clear
  it; cracked glass keeps it. Causes: the quad covered the whole frame with a
  fixed screen-space trapezoid as the "glass", and the blade radius (0.72)
  was applied to both u and v although the map is not square, so the reach
  ended near v = 0.30 and the upper glass was never wiped. Now the dirt map is
  glass-local (WindshieldGlassFrame.h, built from the real front-glass
  triangles) and is drawn on those triangles in the 3D pass, depth tested
  (WindshieldGlass_DrawDirtPane, called from Windshield_DrawCrackPane), so
  the dash, pillars and wheel occlude it. Wipe maths use the glass aspect and
  a reach computed from the glass corners, and sweep the interval between the
  previous and current blade angle. F10 shows `wipe t.. clr.. asp..`. Cracked
  (state 1) still keeps dirt, pending the user's decision. Open: blade pivots
  and sweep direction are still the normalised-angle approximation (the area
  between the two pivots may stay unswept); registering to the real wiper
  node geometry needs native evidence. Verified: windshield_dirt unit test,
  wiring tests. Integration compile by CI only; windshield_render (updated,
  not in CTest) not run; native untested.

## Fog light beam stability and forward halo (1 November 2026, late)

Branch fix/fog-light-axial-halo (stacked on #235). User replay report on
clean main 00e2a5f (WITH #233's clip): "lights jump all over, pointing up
one second and down the next" plus bonnet/body glow overlap.

- Mechanism (source-grounded, then pixel-pinned): the wedge direction came
  from the projected beam END; when the end crosses the near plane the
  projection is noise, so near-axial beams flipped side frame to frame and
  stretched across the sky. Now: direction = the beam's transverse
  view-space component (continuous), length = foreshortened world length at
  the lamp depth, capped at 0.6 of the screen; exactly axial beams collapse
  to the halo. The praised near-axial look (reverse lights in dust,
  phonemsg-01M6A3C88QJ0VEGFFAC0PATE3M) is preserved: toward-camera beams
  keep a bounded shaft toward their closest-approach side.
- Halo: the glow bubble anchors 3 world units forward along the beam
  (haloX/haloY/haloRef in GfxFogLight; FogUniforms 27->35 vec4 = 140
  floats, single shared packer; GL remaps haloRef like depthRef). The
  bubble floats in the lit air in front of the car; bodywork occludes it.
  The wedge gate reference moved from 1 unit in front of the lamp to half
  a unit behind it so the car's own panels (within ~1 unit) occlude.
- Harness (tests/fog_beam_render.cpp): 6 scenarios incl. axial collapse,
  20-degree yawed transverse wedge, camera-cut side/length continuity,
  bonnet forward halo, gated occlusion, look-back halo. Rendered-pixel
  asserted and frame-inspected. GL on Linux, not native Mac Metal.
- Native attribution: user's frames were on 00e2a5f (pre-#235); the
  residual direction/body-overlap defects existed there. This branch +
  #235 are UNVERIFIED natively; no "fixed for you" claim until a native
  run on a build containing both.
- FixMatrix_RotateVector moved unchanged into FixedMatrixCore.cpp (same
  pattern as #234) so the harness links the production primitive.

## Greece1 brush walls: why #232 could not fix them, and the depth path (1 November 2026, late)

User report on clean main 00e2a5f (with #232 merged): "greece 1 flat bush near
1st checkpoint is still flat bush". Investigation against the user's own
verified gre01 archives (stage + texture), using the repo's generator
(tools/scenery-patch/strip_sources.py) and the SceneryPack runtime gate:

- #232's FixedStrip relief targets temp.sht strip parts. gre01's temp.sht has
  ZERO strip-eligible parts; the roadside brush lives in temp.sht as stage-object (corrected: an earlier note said temp.obj)
  parts (bsh_sh1a x12, bsh_sh1c x16, bsh_sh1z x10 = 38 wall parts; tre_s1_*
  trees separate). 0/38 part hashes appear in game/FixedStripSources.inc, so
  the relief could never activate for them. The .inc comment naming Greece1
  overstated coverage; #232's Greece effect was texture cutouts only.
- The brush walls are literally single flat vertical quads (~17x3 units)
  with an alpha-cutout sheet: any perimeter-preserving relief keeps the
  straight-card silhouette (probe-verified, decision-grade only).
- fix branch feat/greece1-brush-depth: BrushRelief (game/BrushRelief.h) draws
  each wall quad tessellated with interior alpha displacement (heuristic:
  alpha = cutout coverage, not physical depth) plus a taller, darkened back
  layer from the same verified sheet ("skybreak") that breaks the silhouette
  and adds parallax. Gated: video.scenery_overrides/tree_overrides/
  texture_uprez + verified cutout + gre01 part hash + video.brush_relief
  (0-100, default 100; Atmosphere submenu row). GL+Metal via the shared port
  draw path. Unit test tests/brush_relief.cpp; game-render frames pending.

## Cross-effect light coverage matrix (todo for the shared principle)

Responds to light today: fog (fog.frag), falling snowflakes, snow-surface
glints, air motes; and, behind video.particle_light (default 0, see the
22 December 2026 entry), rain streaks/splashes, dust plumes (sheets and GPU
volume), wheel spray/splash and tyre chips. Still unlit: exhaust smoke,
glass/body debris (0x1c, already scene-lit), sparks (emitters).

## CI test repairs (branch fix/ci-test-platform-repairs, 1 Nov 2026)
- tests/fog_uniforms.cpp: guard-page allocation now uses VirtualAlloc/PAGE_NOACCESS
  on Windows (was POSIX-only sys/mman.h; broke the windows-x64 build leg at
  compile time after the fog-uniforms test merged). Same guard-page coverage
  on both platforms.
- tools/scenery-patch/test_uprez_prepare.py: temp roots resolved
  (Path(tmp).resolve()) because macOS runner TMPDIR lives under /var ->
  /private/var, and the prepare() symlink guard rejected the symlinked
  parents. Tamper/reuse coverage unchanged; 11/11 pass locally.
## Shared SDL touch controls (branch feature/sdl-touch-controls, 1 Nov 2026)

One touch implementation for every SDL platform (iPhone/iPad and a browser
build first; Android migrates when its Kotlin overlay is retired).
src/input/TouchLayout.* is the pure, SDL-free logic: floating circles
(driving = steer+accel+brake; brake circle = brake/handbrake/both, neutral
at touch-down, direction-based states with brake->handbrake reversal),
aggregate brake across pointers (only the last release ends braking),
handedness mirror, classic fixed pads as a selectable mode. Settled
semantics come from the user's 2026-11-01 messages; every size/threshold in
TouchConfig and the "most recent driving pointer steers" ownership rule are
PROVISIONAL placeholders pending the user's design decisions.
src/input/input_sdl.cpp feeds SDL finger events (routed from
platform/sys.cpp) into it and merges the result into the keyboard state the
game polls, under the default arrow/Space bindings, so no game-code changes
are needed. input.touch_controls auto/on/off (auto = touch device exists,
except Android where the Kotlin overlay owns the screen), input.touch_mode,
input.touch_handed. tests/touch_layout.cpp covers the settled invariants
(7 cases). NOT DONE at the time: on-screen rendering of the pads (since done:
src/render/touch_overlay.cpp, 1a494f7), analog steering via joystick bindings, settings GUI entries,
Android overlay retirement. No CHANGELOG/WhatsNew entry: nothing user-
visible until the pads render.
## Merge state + follow-ups (1 Nov 2026, late morning)
- #243 (SDL touch foundation) and #244 (CI repairs) are MERGED (main e0a7710).
  #244 landed at 1a692b0; its final two windows test fixes are in #245
  (fix/test-leg-followups): replay_controls_wiring reads UTF-8 (README gained
  curly quotes in 73fc51f; Windows cp1252 default) and tuning_runtime closes
  its ini readback handle before later saves/cleanup (Windows: rename over an
  open file is denied, remove_all then throws -> abort 0xc0000409; Linux
  unlinks open files, hence windows-only) + explicit <string> for libc++.
- iOS PoC (poc/ios-sim-build): Stage 1 compile green; Stage 2 = unsigned sim
  .app boot smoke in CI (marker from main() + no crash signature; no Data in
  CI, so process-start only, no menu/gameplay claims) + documented Documents
  route via SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS) (NSDocumentDirectory on
  Cocoa). First smoke run failed on device-type pick (iPhone-6s-Plus is
  refused by current runtimes; now highest-numbered iPhone type).
- rebuild.sh: --textures accepts original|france1|uprez (game vocabulary) and
  uprez is the default when --data is given (#246); opt-out --textures
  original. Uprez coverage: owned Finland1/France1/Greece1 archives only.
- What's new (#247): no more main-menu popup; localized row at the bottom of
  the main Options menu (above Back); full log listed; rev 16.

## Greece1 brush volume (EXPERIMENTAL, video.brush_volume=1, default 0)
With video.brush_volume=1, gre01 brush walls (38 bsh_sh1a/c/z parts) get depth only AWAY from the road: the road-facing face stays the original quad, then relief, the back card and 4 slices (0.8 units apart) stack away. Side = nearest stage route segment within 60 units vs the quad normal (never winding). Default off keeps the previous relief + back card behaviour. Collision untouched.
Coordinate contract (CORRECTED from a real gre01hi.bfl; earlier statements that the walls are temp.obj object meshes placed by a scene node worldF were wrong, caused by a stride bug in strip_sources.py): the 38 brush walls are stage-object meshes in temp.sht (no scene nodes, no ordinary meshes). Each stage-object record has its position at 0x0, pMesh at 0xc and a 4x4 fix matrix at 0x18; in that archive the matrix is identity and the vertices are already world-space. Game_DrawStaticStageObjects draws them with Graphics_DrawMeshLOD and sets no world matrix of its own, so the ambient WORLD transform applies (expected identity, not proven natively). The runtime reads Gfx_GetTransform(WORLD), requires it rigid, takes the quad and normal to world space, picks the side against the route polyline, declines unless the wall is within 60 units, faces the road (|side|/dist >= 0.7) and the extrusion would not approach any road point, and maps the away direction back to local space.
Real-data result (gre01hi, 506 route nodes after the RallyData trim): 23/38 walls are within 60 units of the route (nearest 14.5 to 136.7); with the facing and approach guards the runtime extrudes 19, declines 15 as too far and 4 as not facing the road/approaching it. The quad winding normal is unreliable (faces the road for 22, away for 16), so the guard uses geometry, not winding. Offline harness (software, not native): the runtime matches the exporter on all 38 walls and extruded perimeter vertices stay on the fixed road-facing edge with slices displaced only away from the road. Route count: the runtime uses the trimmed count (g_routeNodeCount, 506 here); using the raw 526 nodes would give 24 within 60 and 20 extruded (one more wall), so the runtime figure is 19. Draw-time frame traced in source: Game_DrawCulledSectorShadows sets identity just before Glow_Draw/Quad2D_DrawLayer (neither sets WORLD) and Game_DrawStaticStageObjects (billboards only use pObject->matrix, walls have mesh flag 2 clear); the runtime now declines unless the live WORLD matrix is identity. STILL UNPROVEN natively: and the look/direction in the game. gre01lo and the user's other archives were not examined.

Default now: gre01 brush walls draw as the original flat quads (the earlier relief + back card pushed along the quad-winding normal, which was never checked against the road side, so it is opt-in only via video.brush_relief_legacy=1). video.brush_volume=1 is the route-grounded experiment.
Real-data check (no game bytes copied, JSON numbers only): `python3 tools/scenery-patch/export-brush-placement.py --data "/path/to/owned/game-data" --output /tmp/gre01-brush-placement.json` reads gre01hi.bfl/gre01lo.bfl read-only, locates the 38 wall parts by hash, their placing scene nodes and the route (.cat), and prints a `checks` summary (walls found, one placing node each, matrix unit rows, nearest route distances, walls within 60 units). Only a synthetic fixture has exercised it so far.

## rebuild.sh brush options
`--brush-volume 0|1` (launch flag -> video.brush_volume; help in enhancements.h; default 0). `--all-mods` passes `--brush-volume 1` (user request, experimental, direction on real data still unverified; later explicit `--brush-volume 0` wins). `--export-brush-placement` runs tools/scenery-patch/export-brush-placement.py read-only as a standalone mode (fresh output, outside data, no build/launch). Tests: tests/rebuild_options.py, tests/enhancements.cpp (C++ part not compiled locally, CI decides).
