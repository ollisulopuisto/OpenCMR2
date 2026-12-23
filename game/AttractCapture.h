#ifndef OPENCMR2_ATTRACT_CAPTURE_H
#define OPENCMR2_ATTRACT_CAPTURE_H
// --attract-capture DIR: start the attract demo at once and save the frame at fixed
// STAGE-CLOCK times (not wall clock), so an A/B pair compares the same point of the
// same deterministic-setup demo. Capture only; no gameplay or physics input.
#include "port/sys.h"
#include "port/gfx.h"
#include <stdio.h>
namespace AttractCapture {
struct Row { int target, clock, country, stage, speed, x, y, z, view, drone; };
struct State { bool init, enabled, started, done, pending; int interval, count, next, quitIn, frames; unsigned serial; Row row; char dir[480]; FILE *manifest; int run; };
inline State &S() { static State s = {false, false, false, false, false, 5, 7, 0, 0, 0, 0, {}, "", NULL}; return s; }
inline bool Enabled() {
    State &s = S();
    if (!s.init) {
        s.init = true;
        const char *d = Sys_GetCaptureDir(&s.interval, &s.count);
        if (d && *d) { s.enabled = true; snprintf(s.dir, sizeof s.dir, "%s", d); }
    }
    return s.enabled;
}
// --capture-stage C:S: the country and stage the capture demo drives instead of the demo's own
// first setup (diagnostics for repeatable per-stage runs). FALSE when not capturing or not set.
inline bool StageOverride(int *country, int *stage) { return Enabled() && Sys_GetCaptureStage(country, stage) != 0; }
// Capture runs skip the boot movies (unattended runs would otherwise wait out ~2 minutes of video).
inline bool SkipBootMovies() { return Enabled(); }
inline unsigned MenuDelayMs() { return Enabled() ? 1500u : 30500u; }
// --capture-tour N: the demo stage loads as usual, but no replay drives the car; the shown camera
// visits N points of the route (CaptureTour.h, CaptureTourRun.cpp). 0 = off.
inline int TourShots() { return Enabled() ? Sys_GetCaptureTour() : 0; }
inline bool TourRunning() { return TourShots() > 0 && S().started && !S().done; }
inline bool Started() { return Enabled() && S().started; }
inline void OnDemoStart() {
    State &s = S();
    if (!Enabled() || s.started) return;
    s.started = true;
    char path[600];
    if (TourShots() > 0) {   // the tour writes its own rows
        s.count = TourShots();
        snprintf(path, sizeof path, "%s/tour.csv", s.dir);
        s.manifest = fopen(path, "w");
        if (s.manifest) { fprintf(s.manifest, "shot,file,saved,country,stage,route_distance,route_length,camera_x,camera_y,camera_z,heading_deg,pitch_deg,ground_y,drawn_road_offset\n"); fflush(s.manifest); }
        Sys_Log("capture tour: %d shots along the route into %s", s.count, s.dir);
        return;
    }
    snprintf(path, sizeof path, "%s/capture.csv", s.dir);
    if (s.run > 0) snprintf(path, sizeof path, "%s/capture-r%d.csv", s.dir, s.run);
    s.manifest = fopen(path, "w");
    if (s.manifest) { fprintf(s.manifest, "target_s,request_clock_cs,saved_clock_cs,tick_frames_to_save,country,stage,speed_raw,car_x,car_y,car_z,view_type,drone_view\n"); fflush(s.manifest); }
    Sys_Log("capture: demo started, %d shots every %d s of stage clock into %s", s.count, s.interval, s.dir);
}
// Called when the main menu is entered again: the demo ended before all shots were taken.
inline void OnMainMenu() {
    State &s = S();
    if (Enabled() && TourShots() == 0 && s.started && s.run + 1 < Sys_GetCaptureRepeat()) {
        // --capture-repeat: back in the menu, the idle timer starts the next run.
        Sys_Log("capture: run %d ended after %d of %d shots", s.run, s.next, s.count);
        if (s.manifest) fclose(s.manifest);
        s.manifest = NULL; s.started = false; s.done = false; s.pending = false; s.next = 0; s.run++;
        return;
    }
    if (Enabled() && s.started && !s.done) {
        Sys_Log("capture: demo ended after %d of %d shots", s.next, s.count);
        s.done = true;
        Sys_RequestQuit();
    }
}
// Called once per rendered race frame while the demo runs. The renderer saves the next
// presented frame after the request, so a row is written once the save is seen: it holds the
// state at the request, the clock when the save was seen, and how many ticks that took.
inline void Tick(int clockCs, int country, int stage, int speedRaw, int x, int y, int z, int view, int drone) {
    State &s = S();
    if (!Started() || s.done) return;
    if (s.pending) {
        s.frames++;
        if (Gfx_GetCaptureSerial() != s.serial) {
            s.pending = false;
            if (s.manifest) { fprintf(s.manifest, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n", s.row.target, s.row.clock, clockCs, s.frames,
                s.row.country, s.row.stage, s.row.speed, s.row.x, s.row.y, s.row.z, s.row.view, s.row.drone); fflush(s.manifest); }
        } else if (s.frames > 120) { s.pending = false; Sys_Log("capture: shot %d not saved after 120 frames", s.row.target); }
        return;
    }
    if (s.next >= s.count) {
        if (s.run + 1 < Sys_GetCaptureRepeat()) { s.done = true; if (s.manifest) fclose(s.manifest); s.manifest = NULL; return; } // next run follows the demo's end
        if (--s.quitIn <= 0) { s.done = true; if (s.manifest) fclose(s.manifest); s.manifest = NULL; Sys_RequestQuit(); }
        return;
    }
    int target = s.next * s.interval;
    if (clockCs < target * 100) return; // the stage clock counts centiseconds (+4 per 25 Hz step)
    char path[600];
    if (s.run > 0) snprintf(path, sizeof path, "%s/demo-r%d-t%03d.png", s.dir, s.run, target);
    else snprintf(path, sizeof path, "%s/demo-t%03d.png", s.dir, target);
    s.serial = Gfx_GetCaptureSerial();
    Gfx_RequestCapture(path);
    s.row = {target, clockCs, country, stage, speedRaw, x, y, z, view, drone};
    s.pending = true;
    s.frames = 0;
    s.next++;
    s.quitIn = 8;
}
}
#endif
