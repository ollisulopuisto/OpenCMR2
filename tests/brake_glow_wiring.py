#!/usr/bin/env python3
"""Brake glow: the texture failure path. Heat per physics step, the freed car table and the size of the discs are run by
race_fresh_start.cpp."""
import pathlib, sys
glow = (pathlib.Path(__file__).resolve().parents[1] / "game/BrakeGlow.cpp").read_text()
ok = "Gfx_DestroyTexture(tex);" in glow and "s_texFailed" in glow
print("brake glow wiring ok" if ok else "FAIL texture create+lock failure must not leak one texture per frame")
sys.exit(0 if ok else 1)
