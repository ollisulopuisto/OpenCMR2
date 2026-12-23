#!/usr/bin/env python3
"""Every Metal command encoder and command buffer the SDL_GPU executor creates is named.

Metal System Trace shows ~22 encoders per race frame as "Command Buffer N:Render Command M";
video.gpu_pass_log and encoder.label name them. A raw SDL_BeginGPU*Pass / SDL_BlitGPUTexture /
SDL_AcquireGPUCommandBuffer / metalFXBlit call outside the labelled helpers would leave an
encoder anonymous and shift every later ordinal in the log, so they may appear only inside the
helper block. The SDL backend patch must label all three Metal encoder kinds and the command
buffer, under the property name the executor looks up."""
import pathlib, re, sys

root = pathlib.Path(__file__).resolve().parents[1]
bad = []
gpu = (root / "src/render/gfx_gpu.cpp").read_text()
begin, end = "// gpu-encoder-helpers: begin", "// gpu-encoder-helpers: end"
if gpu.count(begin) != 1 or gpu.count(end) != 1 or gpu.index(begin) > gpu.index(end):
    bad.append("gfx_gpu.cpp: missing one labelled helper block (%r .. %r)" % (begin, end))
    outside = gpu
else:
    outside = gpu[:gpu.index(begin)] + gpu[gpu.index(end):]
raw = re.compile(r"\b(SDL_BeginGPURenderPass|SDL_BeginGPUCopyPass|SDL_BeginGPUComputePass|SDL_BlitGPUTexture|"
                 r"SDL_AcquireGPUCommandBuffer|SDL_GenerateMipmapsForGPUTexture|metalFXBlit)\s*\(")
for n, line in enumerate(outside.split("\n"), 1):
    if raw.search(line) and not line.lstrip().startswith("//"):
        bad.append("gfx_gpu.cpp (outside helpers): " + line.strip())
for helper in ("AcquireCommandBuffer(", "BeginRenderPass(", "BeginCopyPass(", "Blit(", "MetalFXPresent("):
    if helper not in outside:
        bad.append("gfx_gpu.cpp: helper %s is never used" % helper)

# No other game/renderer file creates encoders behind the executor's back.
for path in list((root / "src").rglob("*.cpp")) + list((root / "src").rglob("*.h")) + list((root / "game").rglob("*.cpp")):
    if path.name in ("gfx_gpu.cpp", "postprocess_pass.h"):
        continue
    text = path.read_text(errors="replace")
    if raw.search(text):
        bad.append("%s creates an SDL_GPU encoder outside gfx_gpu.cpp" % path.relative_to(root))

patch = (root / "cmake/metalfx/patch_sdl.py").read_text()
for anchor in ("renderCommandEncoderWithDescriptor:passDescriptor]", "[metalCommandBuffer->handle blitCommandEncoder]",
               "[metalCommandBuffer->handle computeCommandEncoder]", "[renderer->queue commandBuffer]"):
    if anchor not in patch:
        bad.append("patch_sdl.py: no label hook at " + anchor)
if '"OpenCMR2.MetalLabel"' not in patch or '"OpenCMR2.MetalLabel"' not in gpu:
    bad.append('OpenCMR2.MetalLabel property missing from patch_sdl.py or gfx_gpu.cpp')

# Disabled trail recording must not allocate a temporary string for each copy or blit.
if not re.search(r"void Trail\([^\n]*const char \*name", gpu):
    bad.append("Trail must accept a borrowed label and build owned strings only when recording")
if not re.search(r"void NotePass\([^\n]*const char \*name", gpu):
    bad.append("NotePass must not implicitly allocate a string for copy-pass labels")
if re.search(r"\bTrail\([^;\n]*std::string\(", gpu):
    bad.append("Trail callers must not build strings before checking whether recording is on")

for b in bad:
    print("FAIL", b)
print("ok gpu encoder labels" if not bad else "FAILED")
sys.exit(1 if bad else 0)
