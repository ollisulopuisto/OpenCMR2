#!/usr/bin/env python3
"""Wiring checks for video.windscreen_wiper_geometry (default on: the wipers clean
where each car's real wiper nodes sweep; 0 or an unresolvable car keeps the old
fixed-pivot approximation)."""
import re
import sys


def rd(p):
    return open(p, encoding="utf-8").read()


def need(c, m):
    if not c:
        print("FAIL:", m)
        sys.exit(1)


wd = rd("game/WindshieldDirt.cpp")
wg = rd("game/WindshieldGlass.cpp")
go = rd("game/GraphicsOptions.h")
en = rd("src/platform/enhancements.h")
rb = rd("rebuild.sh")
rally = rd("game/RallyData.cpp")

need('Sys_GetOption("video.windscreen_wiper_geometry", 1)' in wd, "option must default on")
need("Windshield_ResolveBlade" in wd and "WindshieldGlass_WiperPointsInGlassSpace" in wd,
     "the wipe must sample the real wiper nodes")
need("Windshield_WipeBlade(" in wd, "real blades must clear through Windshield_WipeBlade")
need("Windshield_BladeUsable" in wd, "implausible projections must be rejected")
# The fallback keeps the old constants and only runs when no real blade resolved.
need("kPivotU[2] = { 0.34f, 0.66f }" in wd and "kPivotV = 1.04f" in wd, "fixed-pivot fallback constants must stay")
need("if (realBlades == 0) {" in wd, "fallback must be gated on no real blade")
fb = wd.index("if (realBlades == 0) {")
need("Windshield_WipeSector(" in wd[fb:fb + 1500], "fallback must use the old sector wipe")
# Glass-space sampling: the animated wiper chain on the parent's world, against the
# inverse of the same exterior glass node the dirt pane is drawn with.
need("int WindshieldGlass_WiperPointsInGlassSpace(" in wg and "WindshieldGlass_WiperPointsInGlassSpace" in go,
     "glass-space sampler must be defined and declared")
body = wg[wg.index("int WindshieldGlass_WiperPointsInGlassSpace("):]
body = body[:body.index("\n}\n")]
need("wiperNodes[wiper]" in body and "->current" in body and "Cm_AffineInverse" in body,
     "sampler must use the animated wiper node and the glass node inverse")
need("StageTiming_FindModelPartByNodeType(7" in body, "sampler must use the same exterior glass node as the pane")
# Diagnostics: F10 shows the blade source; the projection log resets per stage.
need("Windshield_GetBladeSource" in go and "Windshield_GetBladeSource(mv)" in rally, "F10 must show the blade source")
need("memset(g_wsBladeLogged" in wd, "projection log must reset per stage")
# CLI / rebuild passthrough.
need('overrides["video.windscreen_wiper_geometry"]' in en, "CLI flag must map to the option")
need(en.count("--wiper-geometry") >= 3, "flag needs the whitelist, parser and help entries")
need(len(re.findall(r"--wiper-geometry", rb)) >= 3, "rebuild.sh must document and pass the flag through")
# Render-only: the wiper animation itself never reads the new option.
need("windscreen_wiper_geometry" not in rd("game/StageObjects.cpp"), "the wiper animation must stay untouched")
print("wiper geometry wiring ok")
