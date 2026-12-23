#!/usr/bin/env python3
"""Source wiring and shader/header constant parity for the speed streak . The pass on both renderers: race_frame_effects_render.cpp; the feed: race_speed_effects_feed.cpp."""
import pathlib, re, sys
r = pathlib.Path(__file__).resolve().parents[1]
def rd(p): return (r / p).read_text()
ok = True
def need(c, m):
    global ok
    if not c: print("FAIL", m); ok = False
h, f = rd("src/render/speed_streak.h"), rd("src/render/shaders/speedstreak.frag")
def hv(n): return float(re.search(n + r"\s*=\s*([0-9.]+)f?;", h).group(1))
def fv(n): return float(re.search(r"const (?:float|int) " + n + r"\s*=\s*([0-9.]+);", f).group(1))
need(hv("kSpeedStreakInner") == fv("INNER"), "INNER differs between header and shader")
need(hv("kSpeedStreakRamp") == fv("RAMP"), "RAMP differs")
need(hv("kSpeedStreakMaxLen") == fv("MAXLEN"), "MAXLEN differs")
need(int(hv("kSpeedStreakTaps")) == int(fv("TAPS")), "TAPS differs")
need("aspect" in h or "settings.y" in f, "shader must aspect-correct the radius")
need(re.search(r"length\(c \* vec2\(settings\.y, 1\.0\)\)", f) is not None, "radius must be aspect corrected")
need("previous" not in f, "the streak must not read a previous frame")
need("k *= smoothstep(0.0, carProtect.z, sdist);" in f, "radial taps must reject samples whose own depth is in the car band")
g = rd("src/render/gfx_gpu.cpp")
need(re.search(r"SpeedStreakPipeline\(\), streakTarget", g) is not None and
     "!gradeRuns && !glareRuns && presentSource != backColor ? backColor : gradingTarget" in g,
     "streak writes gradingTarget, or the back buffer when it is the last pass and does not read it")
need("streakApplied ? godRaysBuf1 : gradingTarget" in g, "grading must not write its own input")
need('"video.speed_streak", 0, 100, 10, 100' in rd("game/TuningPanel.h"), "panel row missing or default not 0")
need("Speed streak:" in rd("game/RallyData.cpp"), "overlay line missing")
print("speed streak wiring ok" if ok else "FAILED"); sys.exit(0 if ok else 1)
