#!/usr/bin/env python3
"""Wiring checks for --capture-tour: off by default, view only, no replay needed."""
import re
import sys


def rd(p):
    return open(p, encoding="utf-8").read()


def need(c, m):
    if not c:
        print("FAIL:", m)
        sys.exit(1)


def code(text):
    return re.sub(r"//[^\n]*", "", text)


def body(text, head):
    i = text.index(head)
    return text[i:text.index("\n}", i)]


eh = rd("src/platform/enhancements.h")
ac = code(rd("game/AttractCapture.h"))
rc = code(rd("game/Race.cpp"))
rd_cpp = code(rd("game/RallyData.cpp"))
car = code(rd("game/Car.cpp"))
run = code(rd("game/CaptureTourRun.cpp"))
need("captureTour=0" in eh, "off by default")
need('"  --capture-tour N' in eh, "help text")
need("TourShots() > 0 && S().started && !S().done" in ac, "the tour runs only in a capture run, until its last picture")
need("return Enabled() ? Sys_GetCaptureTour() : 0" in ac, "without --attract-capture the option does nothing")
load = body(rc, "void Replay_LoadSelectedRun(void)")
need("AttractCapture::TourRunning()" in load and load.index("TourRunning") < load.index("Replay_LoadValidatedBuffer"), "no replay is loaded in a tour")
need(re.search(r"if \(AttractCapture::TourRunning\(\)\)\s*goto done;\s*}\s*available:", rc), "the demo does not end without a replay")
frame = body(rc, "void Race_UpdateFrameEffects(int param_1)")
need(frame.index("ReplayControls_Update();") < frame.index("CaptureTour_Frame();"), "the pose is set after the replay controls drop the free camera")
need("if (!AttractCapture::TourRunning()) return;" in run, "no effect in normal play")
need("!AttractCapture::TourRunning() && TuningMode_InfoShown" in rd_cpp, "debug text hidden in the pictures")
need("RoadCrest_Fixed(" in run, "the camera follows the drawn road")
# View only: the tour reads the car and the route and writes neither.
need(not re.search(r"Car_Get\(0\)->\w+(\.\w+)*\s*[-+]?=[^=]", run) and not re.search(r"g_routeNodes\[[^\]]*\][\w.]*\s*=[^=]", run), "no writes to car or route")
need(not re.search(r"Car_Get|g_carBuffer|g_pCurrentCar", body(car, "void View_SetTourPose(")), "the pose function touches only the view")
print("capture tour wiring ok")
