// The effects of a race frame, drawn by the real renderer the argument names: "sdl_gpu" (the default one:
// Metal, Vulkan, Direct3D 12) or "opengl". A frame goes through the same calls as in the game (gfx_core.cpp
// records it, the backend draws it) into a hidden window, and its pixels are read back. Synthetic scene.
//
// The rule checked: fog, depth blur, tunnel vision and the speed streak belong to the 3D world of a race. The
// same frame marked as a menu (Gfx_SetRaceWorld FALSE) and everything drawn after the world stay as they were.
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

static void Quad(float x0, float x1, float z, DWORD colour)   // full height at view depth z; x -1..1 is the width of the picture
{
    GfxVertex v[4] = {};
    const float xs[4] = {x0, x1, x1, x0}, ys[4] = {1.2f, 1.2f, -1.2f, -1.2f};
    for (int i = 0; i < 4; i++) { v[i].x = xs[i] * z; v[i].y = ys[i] * z; v[i].z = z; v[i].diffuse = colour; }
    const WORD index[6] = {0, 1, 2, 0, 2, 3};
    Gfx_DrawIndexedPrimitive(GFX_TRIANGLELIST, v, 4, index, 6);
}

static void Hud()   // a yellow box in the middle, drawn after the world like the HUD and the menu text
{
    GfxTLVertex v[4] = {};
    const float xs[4] = {150, 170, 170, 150}, ys[4] = {90, 90, 110, 110};
    for (int i = 0; i < 4; i++) { v[i].sx = xs[i]; v[i].sy = ys[i]; v[i].rhw = 1; v[i].color = 0xffffff00; }
    const WORD index[6] = {0, 1, 2, 0, 2, 3};
    Gfx_SetDepthTest(FALSE);
    Gfx_DrawIndexedPrimitiveTL(GFX_TRIANGLELIST, v, 4, index, 6);
    Gfx_SetDepthTest(TRUE);
}

static void Frame(bool race, bool stripes)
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
    Gfx_Clear(GFX_CLEAR_TARGET | GFX_CLEAR_ZBUFFER, 0xff000000, 1.0f);
    if (stripes)
        for (int i = 0; i < 20; i++) Quad(-1 + i * .1f, -1 + (i + 1) * .1f, 800, i & 1 ? 0xffd02020 : 0xff2040a0);
    else
        Quad(-1.2f, 1.2f, 800, 0xff3c5064);
    Gfx_EndWorldEffects();
    Hud();
}

// The picture the frame settles on. The strengths that depend on speed follow their target over about a second
// (`easing`), and the readback comes some frames late: draw often enough for the last one to be delivered.
static bool easing;
static Picture Draw(bool race, bool stripes)
{
    Picture out((size_t)W * H);
    BOOL ready = FALSE;
    const int settle = easing ? 10 : 0;
    for (int i = 0; i < settle + 8; i++) {
        Frame(race, stripes);
        ready = Gfx_ReadBackBuffer(0, 0, W, H, &out[0]);
        Gfx_Present(FALSE);
        SDL_Delay(i < settle ? 120 : 5);
    }
    for (int i = 0; i < 200 && !ready; i++) { SDL_Delay(5); ready = Gfx_ReadBackBuffer(0, 0, W, H, &out[0]); }
    Check(ready, "picture read back");
    return out;
}

static bool IsHud(int x, int y) { return x >= 150 && x < 170 && y >= 90 && y < 110; }

static int Changed(const Picture &a, const Picture &b, bool hud)   // pixels whose colour moved more than rounding
{
    int n = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            if (IsHud(x, y) != hud) continue;
            for (int s = 0; s < 24; s += 8)
                if (std::abs((int)(a[(size_t)y * W + x] >> s & 255) - (int)(b[(size_t)y * W + x] >> s & 255)) > 2) { n++; break; }
        }
    return n;
}

static void RaceOnly(const char *effect, const Picture &plain, bool stripes, int atLeast)
{
    const Picture race = Draw(true, stripes), menu = Draw(false, stripes);
    const int moved = Changed(race, plain, false);
    printf("%s, %s: race frame changes %d pixels, menu frame %d\n", renderer, effect, moved, Changed(menu, plain, false));
    Check(moved >= atLeast, (std::string(effect) + " shows in a race frame").c_str());
    Check(Changed(race, plain, true) == 0, (std::string(effect) + " leaves what is drawn over the world alone").c_str());
    Check(Changed(menu, plain, false) == 0 && Changed(menu, plain, true) == 0, (std::string(effect) + " never touches a menu frame").c_str());
}

int main(int argc, char **argv)
{
    if (argc > 1) renderer = argv[1];
    if (!SDL_Init(SDL_INIT_VIDEO)) { fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 1; }
    const SDL_WindowFlags flags = SDL_WINDOW_HIDDEN | (SDL_WindowFlags)Gfx_PrepareWindow();
    window = SDL_CreateWindow("race frame effects", W, H, flags);
    if (!window) { fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError()); return 1; }
    if (!Gfx_SetVideoMode(W, H, FALSE)) {
        fprintf(stderr, "no %s device\n", renderer);
        return getenv("OPENCMR2_REQUIRE_GPU_TESTS") || strcmp(renderer, "sdl_gpu") ? 1 : 77;
    }

    const Picture stripes = Draw(false, true), flat = Draw(false, false);
    Check(Changed(Draw(true, true), stripes, false) == 0, "with every effect off a race frame is the plain picture");
    Check((stripes[100 * W + 8] & 0xffffff) == 0x2040a0 && (stripes[100 * W + 24] & 0xffffff) == 0xd02020 &&
              (stripes[100 * W + 160] & 0xffffff) == 0xffff00, "the plain picture has the colours that were drawn");

    Gfx_SetPostFog(TRUE, 100, 0);
    RaceOnly("fog", stripes, true, W * H / 2);
    Gfx_SetPostFog(FALSE, 0, 0);

    Gfx_SetDepthOfField(TRUE, 20, 10, 100);
    RaceOnly("depth blur", stripes, true, W * H / 20);
    Gfx_SetDepthOfField(FALSE, 20, 10, 0);

    // The streak pulls the picture towards the centre: nothing to see on one flat colour, unless radial lines
    // are drawn, and those have their own switch.
    easing = true;
    Gfx_SetSpeedStreak(1);
    options["video.speed_lines"] = 0;
    RaceOnly("speed streak", stripes, true, W * H / 40);
    Check(Changed(Draw(true, false), flat, false) == 0, "speed_lines 0 draws no radial lines");
    options["video.speed_lines"] = 1;
    Check(Changed(Draw(true, false), flat, false) > 100, "speed_lines 1 draws radial lines");
    Gfx_ClearSpeedEffects();

    Gfx_SetSpeedFocus(1.2f);
    RaceOnly("tunnel vision", stripes, true, W * H / 40);
    // Changing to the drone's view takes both off at once, not over a second, and keeps them off.
    Gfx_SetSpeedStreak(1);
    Draw(true, true);
    easing = false;
    Gfx_SetSpeedEffectsSuppressed(TRUE);
    Gfx_SetSpeedStreak(1);
    Gfx_SetSpeedFocus(1.2f);
    Check(Changed(Draw(true, true), stripes, false) == 0, "suppressed speed effects are gone at once");
    Gfx_SetSpeedEffectsSuppressed(FALSE);
    easing = true;
    Gfx_SetSpeedStreak(1);
    Check(Changed(Draw(true, true), stripes, false) > W * H / 40, "and come back afterwards");
    Gfx_ClearSpeedEffects();
    easing = false;

    Check(Changed(Draw(true, true), stripes, false) == 0, "every effect switched off again: the plain picture");
    Gfx_Shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
    if (!failures) printf("race frame effects (%s) ok\n", renderer);
    return failures ? 1 : 0;
}
