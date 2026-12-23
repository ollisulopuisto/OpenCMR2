#pragma once
// A hidden window with a real renderer in it, for tests that draw a race frame and read its pixels back. The program's
// argument names the renderer: "sdl_gpu" (the default one: Metal, Vulkan, Direct3D 12) or "opengl". The program supplies
// this file's stand-ins for the platform (options, settings, window, log) and compiles the renderer's own sources; see
// RACE_FRAME_SOURCES in CMakeLists.txt. One source file per program includes it.
#include "render/gfx_internal.h"
#include "platform/platform.h"
#include <SDL3/SDL.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

static SDL_Window *window;
static const char *renderer = "sdl_gpu";
static std::map<std::string, int> options;

extern "C" int Sys_GetOption(const char *name, int fallback)
{
    auto it = options.find(name);
    return it == options.end() ? fallback : it->second;
}
int Platform_GetSettingInt(const char *name, int fallback) { return Sys_GetOption(name, fallback); }
const char *Platform_GetSetting(const char *name, const char *fallback) { return strcmp(name, "video.graphics_api") ? fallback : renderer; }
SDL_Window *Platform_GetWindow(void) { return window; }
extern "C" void Sys_Log(const char *format, ...)
{
    va_list a;
    va_start(a, format);
    vfprintf(stderr, format, a);
    va_end(a);
    fputc('\n', stderr);
}
extern "C" void Sys_GetDesktopSize(int *w, int *h) { *w = 640; *h = 480; }
extern "C" unsigned int Sys_GetTicks() { return (unsigned int)SDL_GetTicks(); }
extern "C" double Sys_GetTicksPrecise(void) { return SDL_GetTicksNS() * 1e-6; }

static const int W = 320, H = 200;
static const float kNear = 1.0f, kFar = 1000.0f;
typedef std::vector<DWORD> Picture;   // 0xAARRGGBB, top row first
static int failures;
static void Check(bool ok, const char *what)
{
    if (!ok) { fprintf(stderr, "FAIL (%s): %s\n", renderer, what); failures++; }
}


struct Rgb { int r, g, b; };
static Rgb At(const Picture &p, int x, int y)
{
    const DWORD c = p[(size_t)y * W + x];
    return { (int)(c >> 16 & 255), (int)(c >> 8 & 255), (int)(c & 255) };
}

// The matrices and render states of a race's 3D world: 90 degree view, eye at the origin, looking along +z, y up.
static void BeginWorld(bool race, DWORD sky)
{
    GfxMatrix identity = {}, projection = {};
    identity._11 = identity._22 = identity._33 = identity._44 = 1;
    projection._11 = projection._22 = 1;
    projection._33 = kFar / (kFar - kNear);
    projection._34 = 1;
    projection._43 = -kNear * kFar / (kFar - kNear);
    Gfx_SetRaceWorld(race);
    Gfx_SetTransform(GFX_TRANSFORM_WORLD, &identity);
    Gfx_SetTransform(GFX_TRANSFORM_VIEW, &identity);
    Gfx_SetTransform(GFX_TRANSFORM_PROJECTION, &projection);
    Gfx_SetLighting(FALSE);
    Gfx_SetCullMode(GFX_CULL_NONE);
    Gfx_SetDepthTest(TRUE);
    Gfx_SetDepthWrite(TRUE);
    Gfx_SetStageColorOp(0, GFX_TOP_SELECTARG2);
    Gfx_SetStageColorArg2(0, GFX_TA_DIFFUSE);
    Gfx_SetStageAlphaOp(0, GFX_TOP_SELECTARG2);
    Gfx_SetStageAlphaArg2(0, GFX_TA_DIFFUSE);
    Gfx_SetStageColorOp(1, GFX_TOP_DISABLE);
    Gfx_Clear(GFX_CLEAR_TARGET | GFX_CLEAR_ZBUFFER, sky, 1.0f);
}

// Draws `frame` `settle` times, `pause` ms apart (strengths that follow their target over time), then until its picture
// has been delivered: the readback comes some frames late.
template <class F> static Picture ReadFrames(F frame, int settle = 0, int pause = 0, int again = 8)
{
    Picture out((size_t)W * H);
    BOOL ready = FALSE;
    for (int i = 0; i < settle + again; i++) {
        frame();
        ready = Gfx_ReadBackBuffer(0, 0, W, H, &out[0]);
        Gfx_Present(FALSE);
        SDL_Delay(i < settle ? pause : 5);
    }
    for (int i = 0; i < 200 && !ready; i++) { SDL_Delay(5); ready = Gfx_ReadBackBuffer(0, 0, W, H, &out[0]); }
    Check(ready, "picture read back");
    return out;
}

static int OpenRenderer(int argc, char **argv, const char *title)   // 0, or the exit code of a system without a device (77: skipped)
{
    if (argc > 1) renderer = argv[1];
    if (!SDL_Init(SDL_INIT_VIDEO)) { fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 1; }
    const SDL_WindowFlags flags = SDL_WINDOW_HIDDEN | (SDL_WindowFlags)Gfx_PrepareWindow();
    window = SDL_CreateWindow(title, W, H, flags);
    if (!window) { fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError()); return 1; }
    if (!Gfx_SetVideoMode(W, H, FALSE)) {
        fprintf(stderr, "no %s device\n", renderer);
        return getenv("OPENCMR2_REQUIRE_GPU_TESTS") || strcmp(renderer, "sdl_gpu") ? 1 : 77;
    }
    return 0;
}

static int CloseRenderer(const char *title)
{
    Gfx_Shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
    if (!failures) printf("%s (%s) ok\n", title, renderer);
    return failures ? 1 : 0;
}
