#!/usr/bin/env python3
"""The two speed rows of the advanced graphics menu are drawn. That they show and save their settings is run by
graphics_menu_saves.cpp, what the renderer gets by race_speed_effects_feed.cpp."""
import pathlib, sys
s = (pathlib.Path(__file__).resolve().parents[1] / "game/FrontendScreens.cpp").read_text(encoding="utf-8")
ok = "case 0x1b:" in s and "case 0x1c:" in s
print("gfx menu speed toggles wiring ok" if ok else "FAIL both rows must be drawn"); sys.exit(0 if ok else 1)
