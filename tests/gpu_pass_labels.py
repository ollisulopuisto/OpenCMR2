#!/usr/bin/env python3
"""Every SDL_GPU render pass the executor begins is named (NotePass): Metal System Trace shows
encoders only as "Command Buffer N:Render Command M", and video.gpu_pass_log maps those ordinals
to passes. A new pass without a NotePass call would shift every later name in that log."""
import pathlib, re, sys
src = (pathlib.Path(__file__).resolve().parents[1] / "src/render/gfx_gpu.cpp").read_text().split("\n")
bad = []
for i, line in enumerate(src):
    if re.search(r"SDL_BeginGPURenderPass\(|Gfx_Begin(PostProcessPass2?|ColourOnlyPass)\(", line):
        window = "\n".join(src[i:i + 6])
        if "NotePass(" not in window:
            bad.append(f"gfx_gpu.cpp:{i + 1}: {line.strip()}")
for b in bad:
    print("FAIL unnamed render pass", b)
print("ok gpu pass labels" if not bad else "FAILED")
sys.exit(1 if bad else 0)
