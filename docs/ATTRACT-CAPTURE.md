# Attract-demo capture for A/B comparisons

`--attract-capture DIR` launches into the attract demo (it skips the 30.5 s idle wait on the main menu), saves PNGs of the presented frame (HUD and debug overlay included) at fixed **stage-clock** times, writes `capture.csv`, and quits.

```
--attract-capture DIR     output folder (must exist)
--capture-interval SEC    stage-clock seconds between shots, 1..60, default 5
--capture-count N         number of shots, 1..120, default 7 (= 0, 5 ... 30 s)
--capture-stage C:S       drive country C (0 Finland .. 7 UK), stage S (0..9) instead of the first demo setup; S 10: the special stage of Greece, Sweden, Kenya and UK; 8:10 and 8:11: Japan; 9:0..9:7: the arcade circuits
--capture-repeat N        play the demo N times (1..20) in one launch, back through the main menu
--capture-tour N          pictures along the route of the stage instead of the demo drive (see below), 1..200
```

Files: `DIR/demo-t000.png`, `demo-t005.png`, ... and `capture.csv` with one row per shot:

`target_s, request_clock_cs, saved_clock_cs, tick_frames_to_save, country, stage, speed_raw, car_x, car_y, car_z, view_type, drone_view`

The state columns (`country`..`drone_view`, raw fixed-point car position, active camera record type and whether it is the drone variant) are sampled when the capture is requested. The renderer saves the next presented frame; `saved_clock_cs` is the stage clock when the save was seen and `tick_frames_to_save` the number of update ticks it took (1 means the frame rendered right after the request). A larger gap means the saved picture can be a few frames later than the logged state. The row is the state signature of the shot, not a camera pose: the camera position itself is not logged.

The clock columns are stage-clock centiseconds (hundredths of a second, 100 = 1 s). The first version compared them to milliseconds, so shots after t=0 only fired at ten times the intended time (the 5 s shot at 50 s); this is fixed.

Why stage clock: the shot is requested on the first rendered frame at or after the target clock value, so both runs of an A/B pair line up on the simulation clock, not on wall time. The renderer saves the next presented frame, so the true clock is the logged value and can be a frame or so later than the target.

Capture runs skip the two boot movies. `--capture-stage` only keeps driving on stages that have a replay in `Game/DemoRuns` (France `2:0`, Sweden `3:0`, Kenya `5:2`); elsewhere the demo ends at once. Runs after the first of `--capture-repeat` write `capture-rK.csv` and `demo-rK-tSSS.png`; the stage is unloaded and loaded again between runs, which is what a memory-growth check across restarts needs.

For frame times, set `OPENCMR2_PROFILE=frames.csv` in the environment: the game writes one row per frame (interval, work, tick and present ns) on exit. `opencmr2.log` gains a `memory:` line every 10 s once the memory diagnostics change is in.

## A/B example

Run it twice with the same flags except the effect under test, into two folders:

```
./build/macos/src/opencmr2 --data "/Users/dst/Documents/games/CMR2" <your usual flags> \
  --effect depth_of_field=off --attract-capture /tmp/ab/dof-off --capture-interval 5 --capture-count 7
./build/macos/src/opencmr2 --data "/Users/dst/Documents/games/CMR2" <your usual flags> \
  --effect depth_of_field=on  --attract-capture /tmp/ab/dof-on  --capture-interval 5 --capture-count 7
```

Then compare the two `capture.csv` files row by row before looking at pictures. `country`, `stage`, `view_type` and `drone_view` must be identical, and `car_x/y/z`, `speed_raw` and the clock columns should be close. Close time and speed alone do not make a pair comparable: the screenshots from a native run showed the demo camera can differ between shots. If any row differs, treat that pair as not comparable. The demo setup rotates through four fixed setups per launch and starts at the first; the AI drive is not verified frame-for-frame repeatable.

## Stage tour: pictures of any stage

`--capture-tour N` with `--attract-capture DIR --capture-stage C:S` works on every stage, also those without a
replay in `Game/DemoRuns`:

```
./build/macos/src/opencmr2 --data "/Users/dst/Documents/games/CMR2" <your usual flags> \
  --attract-capture /tmp/tour --capture-stage 1:0 --capture-tour 12
```

The stage loads as for the demo, but no replay is played and the car stays parked at the start. The shown camera
goes to N points spread evenly along the driving route (first and last 20 m inside it), 1.8 m above the road as
drawn (`--road-crest-rounding` included), looks at the route 12 m ahead, waits 45 rendered frames (150 before
the first picture) and saves. The debug text is hidden. Then the game quits. Files: `tour-000.png`... and `tour.csv`:

`shot, file, saved, country, stage, route_distance, route_length, camera_x, camera_y, camera_z, heading_deg, pitch_deg, ground_y, drawn_road_offset`

Distances and positions are world units (metres); heading 0 looks towards +z, 90 towards +x. The points depend only
on the stage and N, so two runs with different options show the same places (moving trees and spectators differ).
The PNGs keep the frame's alpha channel: on a white background trees get white outlines. Remove it before looking
(`magick in.png -alpha off out.png`). The car's headlights stay at the start, so dusk stages are dark along the way.
A key press in the game window ends the demo and with it the tour. `--capture-interval`, `--capture-count` and
`--capture-repeat` do nothing in a tour. Geometry and sequence: `game/CaptureTour.h`; game side: `game/CaptureTourRun.cpp`.

## Limits

- Capture only: it reads the stage clock, the stage and the player car speed. It changes no gameplay or physics input.
- The demo runs the AI attract drive and the demo camera; the drone camera knobs only apply if the demo uses the drone camera.
- If the demo ends before all shots, the log says how many were taken and the game quits.
- Not run natively by the author; the first real captures come from a native run. On the OpenGL backend the frame readback is the existing frame-dump path and its row order is unverified.

## Clock semantics and the regression test

The stage clock advances +4 cs per 25 Hz simulation step with a random -1..+2 cs jitter (about 100 cs per second on average). A shot fires on the first tick whose clock is at or above `target_s * 100`, so the real time of a shot can be a few centiseconds late, never early. Whether the clock reads 0 before the stage countdown ends was not verified; the first shot is requested at the first tick. `tests/attract_capture.cpp` (non-Windows; ctest `attract_capture`) drives the scheduler with representative ticks, checks targets 0,5,...,30, the 499/500 cs boundary, completion and quit, the `_cs` CSV header, and that a demo ending at 60 s still yields all 7 shots (the old millisecond comparison yields 2).
