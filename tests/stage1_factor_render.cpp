// Stage-1 texture factor fast path rendered-pixel harness (fixed.frag, video.tree_match_lighting):
// ~600 seeded, overlapping, alpha-tested and blended textured triangles, each with its own texture
// factor (the trees' card colour), drawn through the REAL shared 3D path (gfx_core recording -> real
// GL executor -> fixed3d pipeline) twice: stage 1 = MODULATE(CURRENT, TFACTOR), which takes the fast
// path, and MODULATE(TFACTOR, CURRENT), the same product through the general path. Pins: the two
// frames are byte-identical, and differ from a white factor (the stage does something). Run by
// stage1_factor_render.py; GL execution here is not native Metal acceptance.
#include "../src/render/gfx_core.cpp"
#include "../src/render/gfx_gl.cpp"
#include "../src/diagnostics/observer.cpp"
#include <cstdio>
#include <cstdarg>
#include <cstdlib>
#include <cstring>

static SDL_Window *testWindow;
extern "C" int Sys_GetOption(const char *, int fallback) { return fallback; }
SDL_Window *Platform_GetWindow() { return testWindow; }
int Platform_GetSettingInt(const char *, int fallback) { return fallback; }
#include "touch_input_stub.cpp"   // shared: a new input function is added in one place
void TouchOverlay_RecordFrame(int, int, bool) {}
const char *Platform_GetSetting(const char *key, const char *fallback) {
    return !strcmp(key, "video.graphics_api") ? "opengl" : fallback;
}
extern "C" void Sys_Log(const char *format, ...) { va_list a; va_start(a,format); vfprintf(stderr,format,a); fputc('\n',stderr); va_end(a); }
GfxExecutor *Gfx_CreateGpuExecutor() { return nullptr; }
bool Gfx_GpuIsAvailable(void) { return false; }
extern "C" unsigned int Sys_GetTicks() { return 0; }
extern "C" double Sys_GetTicksPrecise(void) { return 0.0; }
extern "C" void Sys_GetDesktopSize(int *w, int *h) { *w = 128; *h = 96; }

static void require(bool ok, const char *what) { if (!ok) { fprintf(stderr,"FAIL: %s\n",what); exit(1); } }

static const int W = 128, H = 96;
static unsigned seed;
static unsigned Next() { seed = seed * 1664525u + 1013904223u; return seed >> 8; }
static float Rand() { return (Next() & 0xffffff) / 16777216.0f; }
static GfxTexture *texture;

// mode 0: MODULATE(CURRENT, TFACTOR) (fast path); 1: MODULATE(TFACTOR, CURRENT) (general); 2: white factor.
static void Draw(int mode, DWORD *pixels)
{
    seed = 777;
    Gfx_Clear(GFX_CLEAR_TARGET | GFX_CLEAR_ZBUFFER, 0xff203040, 1.0f);
    Gfx_SetTexture(0, texture);
    Gfx_SetTexture(1, nullptr);
    Gfx_SetStageColorOp(0, GFX_TOP_MODULATE); Gfx_SetStageColorArg1(0, GFX_TA_TEXTURE); Gfx_SetStageColorArg2(0, GFX_TA_DIFFUSE);
    Gfx_SetStageAlphaOp(0, GFX_TOP_MODULATE); Gfx_SetStageAlphaArg1(0, GFX_TA_TEXTURE); Gfx_SetStageAlphaArg2(0, GFX_TA_DIFFUSE);
    Gfx_SetStageMinFilter(0, GFX_FILTER_LINEAR); Gfx_SetStageMagFilter(0, GFX_FILTER_LINEAR);
    Gfx_SetStageColorOp(1, GFX_TOP_MODULATE);
    Gfx_SetStageColorArg1(1, mode == 1 ? GFX_TA_TFACTOR : GFX_TA_CURRENT);
    Gfx_SetStageColorArg2(1, mode == 1 ? GFX_TA_CURRENT : GFX_TA_TFACTOR);
    Gfx_SetStageAlphaOp(1, GFX_TOP_SELECTARG1); Gfx_SetStageAlphaArg1(1, GFX_TA_CURRENT);
    Gfx_SetAlphaBlend(TRUE); Gfx_SetSrcBlend(GFX_BLEND_SRCALPHA); Gfx_SetDestBlend(GFX_BLEND_INVSRCALPHA);
    Gfx_SetAlphaTest(TRUE); Gfx_SetAlphaFunc(GFX_CMP_GREATER); Gfx_SetAlphaRef(127);
    Gfx_SetDepthTest(TRUE); Gfx_SetDepthWrite(TRUE);
    for (int i = 0; i < 600; i++) {
        DWORD factor = 0xff000000u | (Next() & 0xffffff);
        Gfx_SetTextureFactor(mode == 2 ? 0xffffffffu : factor);
        GfxVertex v[3] = {};
        float cx = Rand() * 2 - 1, cy = Rand() * 2 - 1, s = 0.05f + Rand() * 0.4f, z = 1.0f + Rand() * 20.0f;
        float px[3] = { cx - s, cx + s, cx }, py[3] = { cy - s, cy - s * 0.3f, cy + s };
        for (int k = 0; k < 3; k++) {
            v[k].x = px[k] * z; v[k].y = py[k] * z; v[k].z = z; v[k].nz = -1;
            v[k].diffuse = 0xff000000u | (Next() & 0xffffff);
            v[k].specular = 0xff000000;
            v[k].u0 = Rand() * 2; v[k].v0 = Rand() * 2;
        }
        Gfx_DrawPrimitive(GFX_TRIANGLELIST, v, 3);
    }
    DWORD dummy[4];
    (void)Gfx_ReadBackBuffer(0, 0, W, H, dummy);
    Gfx_Present(0);
    require(Gfx_ReadBackBuffer(0, 0, W, H, pixels), "readback");
}

int main(int, char **)
{
    require(SDL_Init(SDL_INIT_VIDEO), SDL_GetError());
    Gfx_PrepareGlWindow();
    testWindow = SDL_CreateWindow("stage-1 factor rendered pixels", W, H, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    require(testWindow != NULL, SDL_GetError());
    require(Gfx_SetVideoMode(W, H, FALSE), "video mode");
    Gfx_SetReadBackWait(TRUE);   // this frame's picture, however far behind the graphics chip is
    GfxViewport vp = { 0, 0, W, H, 0.f, 1.f };
    Gfx_SetViewport(&vp);
    GfxMatrix identity = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
    GfxMatrix proj = { 1,0,0,0, 0,1.333f,0,0, 0,0,100.f/99.9f,1, 0,0,-0.1f*100.f/99.9f,0 };
    Gfx_SetTransform(GFX_TRANSFORM_WORLD, &identity);
    Gfx_SetTransform(GFX_TRANSFORM_VIEW, &identity);
    Gfx_SetTransform(GFX_TRANSFORM_PROJECTION, &proj);
    Gfx_SetLighting(FALSE);
    Gfx_SetCullMode(GFX_CULL_NONE);
    // An 8x8 texture with every alpha from opaque to clear, and varied colour.
    texture = Gfx_CreateTexture(8, 8, GFX_FORMAT_BGRA8, 1, 0);
    require(texture != NULL, "texture");
    {
        GfxLockedRect lr;
        require(Gfx_LockTexture(texture, 0, 0, &lr), "lock texture");
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++)
                ((DWORD *)((BYTE *)lr.pixels + y * lr.pitch))[x] = ((DWORD)((x * 8 + y) * 4) << 24) | ((DWORD)(x * 31) << 16) | ((DWORD)(y * 29) << 8) | (DWORD)((x ^ y) * 17);
        Gfx_UnlockTexture(texture, 0, 0);
    }
    static DWORD fast[W * H], general[W * H], white[W * H];
    Draw(0, fast);
    Draw(1, general);
    Draw(2, white);
    int differ = 0, tinted = 0;
    for (int i = 0; i < W * H; i++) {
        differ += fast[i] != general[i];
        tinted += fast[i] != white[i];
    }
    printf("fast vs general path: %d of %d pixels differ; %d pixels tinted by the factor\n", differ, W * H, tinted);
    require(differ == 0, "the fast path is byte-identical to the general path");
    require(tinted > W * H / 4, "the factor tints the picture");
    printf("stage1_factor_render: ok\n");
    return 0;
}
