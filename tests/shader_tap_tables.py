#!/usr/bin/env python3
"""The tap tables in dof.frag and fixed.frag are the golden-angle disks they replaced, and god rays run at half size
with the full-size pass kept as fallback and as the OpenGL path."""
import math, pathlib, re, sys
root = pathlib.Path(__file__).resolve().parents[1]
shader = lambda n: (root / "src/render/shaders" / n).read_text()
bad = []

def table(source, name, count, scale):
    m = re.search(r"const vec2 %s\[%d\] = vec2\[\]\((.*?)\);\n" % (name, count), source, re.S)
    if not m:
        bad.append(f"{name}[{count}] missing"); return
    got = [tuple(map(float, p)) for p in re.findall(r"vec2\(([-0-9.e]+), ([-0-9.e]+)\)", m[1])]
    want = [(math.cos(i * 2.39996323) * math.sqrt((i + .5) * scale), math.sin(i * 2.39996323) * math.sqrt((i + .5) * scale)) for i in range(count)]
    if len(got) != count or any(abs(a - b) > 2e-6 for g, w in zip(got, want) for a, b in zip(g, w)):
        bad.append(f"{name} differs from sqrt((i + 0.5) * {scale:.3f}) * (cos, sin)(i * golden angle)")

table(shader("dof.frag"), "TAPS", 32, 1.0)
table(shader("fixed.frag"), "SHADOW_TAPS", 12, 1.0 / 12.0)
if "TAPS[i] * tapScale" not in shader("dof.frag") or "radius / sqrt(float(taps))" not in shader("dof.frag"):
    bad.append("dof.frag does not scale the table by radius / sqrt(taps)")
gpu = (root / "src/render/gfx_gpu.cpp").read_text()
if "uniforms[3] = (float)kGodRaysDivisor" not in gpu or "raysDone || PostProcessPass(cmd, GodRaysPipeline(), godRaysBuf1" not in gpu:
    bad.append("god rays: half-size light with a full-size fallback not wired")
for b in bad: print("FAIL", b)
print("FAILED" if bad else "ok shader tap tables")
sys.exit(1 if bad else 0)
