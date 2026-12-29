#!/usr/bin/env python3
"""Apply the isolated, idempotent backend extension to pinned SDL sources."""
import pathlib
import sys

root = pathlib.Path(sys.argv[1])
path = root / 'src/gpu/metal/SDL_gpu_metal.m'
s = path.read_text()
marker = '/* OPENCMR2_METALFX_EXTENSION */'
# Second, independent stage (its own marker, so trees already carrying the MetalFX stage get it too).
label_marker = '/* OPENCMR2_METAL_LABELS */'
if marker in s and label_marker in s:
    sys.exit(0)
if 'VERSION "3.4.18"' not in (root / 'CMakeLists.txt').read_text():
    raise SystemExit('MetalFX extension requires pinned SDL3.4.18')

active = marker not in s  # the stage being applied; replace() skips a stage already present

def replace(old, new):
    global s
    if not active:
        return
    if s.count(old) != 1:
        raise SystemExit('SDL backend anchor changed: ' + old[:60])
    s = s.replace(old, new, 1)

replace('#include <Metal/Metal.h>', '#include <Metal/Metal.h>\n#if (defined(SDL_PLATFORM_MACOS) || defined(SDL_PLATFORM_IOS)) && __has_include(<MetalFX/MetalFX.h>)\n#import <MetalFX/MetalFX.h>\n#define OPENCMR2_METALFX 1\n#endif\n' + marker)
replace('    id<MTLCommandQueue> queue;', '''    id<MTLCommandQueue> queue;
#ifdef OPENCMR2_METALFX
    id opencmr2Scaler; // MTLFXSpatialScaler (macOS 13 / iOS 16); untyped so the struct needs no availability
    SDL_GPUTexture *opencmr2Output;
    Uint32 opencmr2InputW, opencmr2InputH, opencmr2OutputW, opencmr2OutputH;
#endif''')
replace('    // Flush any remaining GPU work...', '''#ifdef OPENCMR2_METALFX
    if (renderer->opencmr2Output) {
        METAL_ReleaseTexture(device->driverData, renderer->opencmr2Output);
        renderer->opencmr2Output = NULL;
    }
    renderer->opencmr2Scaler = nil;
#endif
    // Flush any remaining GPU work...''')
# DestroyDevice precedes ReleaseTexture definition.
replace('static bool METAL_Wait(SDL_GPURenderer *driverData);', 'static bool METAL_Wait(SDL_GPURenderer *driverData);\nstatic void METAL_ReleaseTexture(SDL_GPURenderer *driverData, SDL_GPUTexture *texture);')
code = pathlib.Path(__file__).with_name('SDL_metalfx.m.inc').read_text()
replace('// Compute State\n', '#ifdef OPENCMR2_METALFX\n' + code + '\n#endif\n\n// Compute State\n')
replace('        renderer->sdlGPUDevice = result;', '''        renderer->sdlGPUDevice = result;
#ifdef OPENCMR2_METALFX
        SDL_SetPointerProperty(renderer->props, "OpenCMR2.MetalFXSpatialBlit", (void *)OPENCMR2_MetalFXBlit);
#endif''')

# Stage 2: encoder and command buffer labels (diagnostics only; no command is added or reordered).
# OpenCMR2.MetalLabel(cmd, what, label): what 0 labels the MTLCommandBuffer; what 1 labels the
# encoder open on cmd now, or, with none open, the next one cmd creates (SDL_BlitGPUTexture opens
# its own render encoder, so its name has to be given before the call).
active = label_marker not in s
replace('#include <Metal/Metal.h>\n', '#include <Metal/Metal.h>\n' + label_marker + '\n')
replace('} MetalCommandBuffer;', '''    char opencmr2NextLabel[96];
} MetalCommandBuffer;

static void OPENCMR2_TakeLabel(MetalCommandBuffer *cmd, id<MTLCommandEncoder> encoder)
{
    if (encoder != nil && cmd->opencmr2NextLabel[0] != 0) {
        encoder.label = @(cmd->opencmr2NextLabel);
    }
    cmd->opencmr2NextLabel[0] = 0;
}

static void OPENCMR2_MetalLabel(SDL_GPUCommandBuffer *commandBuffer, int what, const char *label)
{
    @autoreleasepool {
        MetalCommandBuffer *cmd = (MetalCommandBuffer *)commandBuffer;
        if (cmd == NULL || label == NULL || cmd->handle == nil) {
            return;
        }
        if (what == 0) {
            cmd->handle.label = @(label);
            return;
        }
        id<MTLCommandEncoder> open = cmd->renderEncoder != nil ? (id<MTLCommandEncoder>)cmd->renderEncoder
                                     : cmd->blitEncoder != nil ? (id<MTLCommandEncoder>)cmd->blitEncoder
                                                               : (id<MTLCommandEncoder>)cmd->computeEncoder;
        if (open != nil) {
            open.label = @(label);
        } else {
            SDL_strlcpy(cmd->opencmr2NextLabel, label, sizeof(cmd->opencmr2NextLabel));
        }
    }
}''')
replace('        commandBuffer->handle = [renderer->queue commandBuffer];\n',
        '        commandBuffer->handle = [renderer->queue commandBuffer];\n        commandBuffer->opencmr2NextLabel[0] = 0;\n')
replace('        metalCommandBuffer->blitEncoder = [metalCommandBuffer->handle blitCommandEncoder];\n',
        '        metalCommandBuffer->blitEncoder = [metalCommandBuffer->handle blitCommandEncoder];\n'
        '        OPENCMR2_TakeLabel(metalCommandBuffer, metalCommandBuffer->blitEncoder);\n')
replace('        metalCommandBuffer->renderEncoder = [metalCommandBuffer->handle renderCommandEncoderWithDescriptor:passDescriptor];\n',
        '        metalCommandBuffer->renderEncoder = [metalCommandBuffer->handle renderCommandEncoderWithDescriptor:passDescriptor];\n'
        '        OPENCMR2_TakeLabel(metalCommandBuffer, metalCommandBuffer->renderEncoder);\n')
replace('        metalCommandBuffer->computeEncoder = [metalCommandBuffer->handle computeCommandEncoder];\n',
        '        metalCommandBuffer->computeEncoder = [metalCommandBuffer->handle computeCommandEncoder];\n'
        '        OPENCMR2_TakeLabel(metalCommandBuffer, metalCommandBuffer->computeEncoder);\n')
replace('        renderer->sdlGPUDevice = result;\n', '''        renderer->sdlGPUDevice = result;
        SDL_SetPointerProperty(renderer->props, "OpenCMR2.MetalLabel", (void *)OPENCMR2_MetalLabel);
''')
path.write_text(s)
