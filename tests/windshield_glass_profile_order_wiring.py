#!/usr/bin/env python3
"""The order of the stage setup that the late windscreen lookup rests on. The lookup itself, both misses and the retry
are run by cockpit_draw.cpp."""
import pathlib, sys
r = pathlib.Path(__file__).resolve().parents[1]
st = (r / "game/StageTiming.cpp").read_text(encoding="utf-8")
wg = (r / "game/WindshieldGlass.cpp").read_text(encoding="utf-8")
ok = True
def need(c, m):
    global ok
    if not c: print("FAIL", m); ok = False
need(0 <= st.find("    View_SetupCameras();") < st.find("    StageObjects_Init();"), "ordering assumption changed: re-check whether the fallback is still needed")
need(0 <= st.find("    StageObjects_Init();") < st.find("WindshieldGlass_RetryPending();"), "retry must run after StageObjects_Init (CarEffects_Init)")
need("g_wgFailReason[i] = NULL;" in wg, "ResetCache must clear the stale reason so RetryPending only retries this stage's misses")
print("windshield glass profile order wiring ok" if ok else "FAILED"); sys.exit(0 if ok else 1)
