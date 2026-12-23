#!/usr/bin/env python3
"""Spectator reactions (video.spectator_react) must be opt-in, read only the replayed car
state and the stage clock (never wall-clock time or the physics RNG), react to every car
(split screen), and leave both spectator draw paths untouched when the flag is off."""
import pathlib, re, sys
r = pathlib.Path(__file__).resolve().parents[1]
rd = lambda p: (r / p).read_text()
ok = True
def need(c, m):
    global ok
    if not c: print("FAIL", m); ok = False

pack = rd("game/SceneryPack.cpp")
need('#include "SpectatorReact.h"' in pack, "SceneryPack must use the pure reaction model")
need('Sys_GetOption("video.spectator_react",0)' in pack, "reaction flag must default off")
spec = pack.split('if(asset->entry.kind=="spectator"){', 1)[1].split("return true;", 1)[0]
need("SpectatorReact::Evaluate(" in spec, "spectator draw must evaluate the reaction per card")
need("reactCars" in spec and "SpectatorReact::Car" in spec, "reaction must read every car slot (split screen)")
need(spec.count("SpectatorReact::Offset(") >= 2, "both the uniform and the irregular spectator path must apply the reaction")
need(spec.count(",reach);") >= 2, "both spectator paths must pass the raised-arm reach to the model")
need("SpectatorReact::HoldRaised(react.cheer,phase)" in spec and "asset->raised" in spec and "reach=0.f" in spec,
     "a cheering placement must hold the atlas's raised-arm frame and drop the upper-body reach for it")
need("asset->frames.size()==4)t=asset->frames[2]" in spec, "authored forearm atlases without a raised frame hold their peak pose")
need('Sys_GetOption("video.spectator_react",0)' in spec.split("SpectatorReact::HoldRaised")[0], "raised frames only behind video.spectator_react")
need("c.speed*kReactTicksPerSecond" in spec and "kReactTicksPerSecond=25.f" in spec,
     "car speed (units per 25 Hz tick) must be scaled to the model's units per second, or the cheer gate never opens")
need("billboard[0]" in spec and "billboard[2]" in spec, "look direction must use the card's own right axis (world matrix first row)")
need("Sys_GetTicks" not in spec and "rand(" not in spec, "reaction must not read wall-clock time or RNG")
need("animationTime" in spec, "reaction must run on the stage clock")
adv = pack.split("void SceneryPack_SetReactionSource", 1)[1].split("}", 1)[0]
need("animationTime" in adv and "+=" not in adv, "reaction source refresh must not advance stage time")

model = rd("game/SpectatorReact.h")
need(not re.search(r"\b(rand|time|clock|chrono)\s*\(", model), "model must be a pure function of its inputs")
need("Gfx" not in model and "GL" not in model, "model must stay API-neutral (Metal and GL)")

race = rd("game/Race.cpp")
need("SceneryPack_SetReactionSource(reactSlot" in race and "reactSlot<Car_GetOrderCount()" in race,
     "every ordered car must feed the reaction (split screen)")

enh = rd("src/platform/enhancements.h")
need('"--spectator-react"' in enh and 'overrides["video.spectator_react"]' in enh, "--spectator-react must set video.spectator_react")
need("--spectator-react 0|1" in enh, "--spectator-react must be in --help")
print("spectator react wiring ok" if ok else "FAILED"); sys.exit(0 if ok else 1)
