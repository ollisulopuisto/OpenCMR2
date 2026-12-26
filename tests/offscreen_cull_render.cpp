// Gfx_SetOffscreenCull rendered-pixel harness (the car reflection faces): a 64x64 view with the cube
// faces' projection (90 degrees, near 0.1, far 80) draws ~4000 seeded triangles - most outside the
// view, many just outside or across its edges and the depth planes, some behind the eye, in triangle
// lists, strips and fans, immediate and from static vertex buffers (indexed), depth tested and alpha
// blended so order shows - through the REAL shared 3D path (gfx_core recording -> real GL executor ->
// fixed3d pipeline). Pins: the frame with culling on is byte-identical to the frame with it off, while
// most of the draws were dropped. Run by offscreen_cull_render.py; GL execution here is not native
// Metal acceptance (the native check is the reflection log, see HANDOFF.md).
#include "../src/render/gfx_core.cpp"
#include "../src/render/gfx_gl.cpp"
#include "../src/diagnostics/observer.cpp"
#include <cstdio>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <cmath>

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
extern "C" void Sys_GetDesktopSize(int *w, int *h) { *w = 64; *h = 64; }

static void require(bool ok, const char *what) { if (!ok) { fprintf(stderr,"FAIL: %s\n",what); exit(1); } }

static const int W = 64, H = 64;
static unsigned seed = 12345;
static float Rand() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0f; }   // [0,1)
static float Range(float lo, float hi) { return lo + (hi - lo) * Rand(); }

struct Tri { GfxVertex v[3]; int primitive; };
static std::vector<Tri> tris;
static GfxVertexBuffer *buffers[64];
static WORD indices[3] = { 0, 1, 2 };

// A point at view depth z and normalized device x, y (1 = the edge).
static GfxVertex At(float ndcX, float ndcY, float z, DWORD colour)
{
    GfxVertex v = {};
    v.x = ndcX * z; v.y = ndcY * z; v.z = z;
    v.nz = -1; v.diffuse = colour; v.specular = 0xff000000;
    return v;
}

static void Build()
{
    for (int i = 0; i < 4000; i++) {
        Tri t;
        DWORD colour = 0x80000000u | ((unsigned)(Rand() * 0xffffff) & 0xffffff);
        int kind = i % 8;
        float z = Range(0.05f, 120.f);
        if (kind == 7) z = -Range(0.5f, 50.f);   // behind the eye
        float cx, cy, size = Range(0.002f, 0.6f);
        switch (kind) {
        case 0: cx = Range(-0.9f, 0.9f); cy = Range(-0.9f, 0.9f); break;            // in view
        case 1: cx = 1.0f + Range(-0.05f, 0.05f) + size; cy = Range(-1, 1); break;  // just right of the edge
        case 2: cx = -1.0f - Range(-0.05f, 0.05f) - size; cy = Range(-1, 1); break;
        case 3: cx = Range(-1, 1); cy = 1.0f + Range(-0.05f, 0.05f) + size; break;
        case 4: cx = Range(-1, 1); cy = -1.0f - Range(-0.05f, 0.05f) - size; break;
        case 5: cx = Range(-8, 8); cy = Range(-8, 8); size = Range(0.01f, 3.f); break;   // anywhere, big
        default: cx = Range(-3, 3); cy = Range(-3, 3); break;
        }
        if (i % 13 == 0) z = Range(79.5f, 80.5f);   // across the far plane
        if (i % 17 == 0) z = Range(0.05f, 0.15f);   // across the near plane
        float dz = size * z * Range(-0.2f, 0.2f);
        t.v[0] = At(cx - size, cy - size, z, colour);
        t.v[1] = At(cx + size, cy - size * 0.5f, z + dz, colour);
        t.v[2] = At(cx, cy + size, z - dz, colour);
        t.primitive = i % 3 == 0 ? GFX_TRIANGLESTRIP : i % 3 == 1 ? GFX_TRIANGLEFAN : GFX_TRIANGLELIST;
        tris.push_back(t);
    }
    for (int b = 0; b < 64; b++) {
        buffers[b] = Gfx_CreateVertexBuffer(3);
        GfxVertex *w = Gfx_LockVertexBuffer(buffers[b]);
        memcpy(w, tris[b * 61].v, sizeof(tris[0].v));
        Gfx_UnlockVertexBuffer(buffers[b]);
    }
}

static void Draw(bool cull, DWORD *pixels)
{
    GfxViewport vp = { 0, 0, W, H, 0.f, 1.f };
    Gfx_SetViewport(&vp);
    GfxMatrix identity = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
    const float n = 0x1999 / 65536.f, f = 80.f;
    GfxMatrix proj = { 1,0,0,0, 0,1,0,0, 0,0,f/(f-n),1, 0,0,-n*f/(f-n),0 };
    Gfx_SetTransform(GFX_TRANSFORM_WORLD, &identity);
    Gfx_SetTransform(GFX_TRANSFORM_VIEW, &identity);
    Gfx_SetTransform(GFX_TRANSFORM_PROJECTION, &proj);
    Gfx_SetLighting(FALSE);
    Gfx_SetCullMode(GFX_CULL_NONE);
    Gfx_SetDepthTest(TRUE);
    Gfx_SetDepthWrite(TRUE);
    Gfx_SetAlphaBlend(TRUE);
    Gfx_SetSrcBlend(GFX_BLEND_SRCALPHA);
    Gfx_SetDestBlend(GFX_BLEND_INVSRCALPHA);
    Gfx_SetTexture(0, nullptr);
    Gfx_Clear(GFX_CLEAR_TARGET | GFX_CLEAR_ZBUFFER, 0xff101010, 1.0f);
    Gfx_SetOffscreenCull(cull ? TRUE : FALSE);
    for (size_t i = 0; i < tris.size(); i++) {
        if (i % 61 == 0 && i / 61 < 64)
            Gfx_DrawIndexedPrimitiveVB(GFX_TRIANGLELIST, buffers[i / 61], 0, 3, indices, 3);
        else
            Gfx_DrawPrimitive(tris[i].primitive, tris[i].v, 3);
    }
    Gfx_SetOffscreenCull(FALSE);
    DWORD dummy[4];
    (void)Gfx_ReadBackBuffer(0, 0, W, H, dummy);
    Gfx_Present(0);
    require(Gfx_ReadBackBuffer(0, 0, W, H, pixels), "readback");
}

int main(int, char **)
{
    require(SDL_Init(SDL_INIT_VIDEO), SDL_GetError());
    Gfx_PrepareGlWindow();
    testWindow = SDL_CreateWindow("offscreen cull rendered pixels", W, H, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    require(testWindow != NULL, SDL_GetError());
    require(Gfx_SetVideoMode(W, H, FALSE), "video mode");
    Gfx_SetReadBackWait(TRUE);   // this frame's picture, however far behind the graphics chip is
    Build();
    static DWORD off[W * H], on[W * H];
    for (int frame = 0; frame < 6; frame++) {   // the buffers are drawn by reference from the fifth frame
        Draw(false, off);
        DWORD before = Gfx_GetCulledDraws();
        Draw(true, on);
        DWORD culled = Gfx_GetCulledDraws() - before;
        int differing = 0;
        for (int i = 0; i < W * H; i++)
            differing += off[i] != on[i];
        int lit = 0;
        for (int i = 0; i < W * H; i++)
            lit += off[i] != 0xff101010u && (off[i] & 0xffffff) != 0x101010;
        printf("frame %d: %u of %zu draws culled, %d of %d pixels differ, %d pixels drawn\n", frame, (unsigned)culled, tris.size(), differing, W * H, lit);
        require(differing == 0, "culling on is byte-identical to culling off");
        require(culled > tris.size() / 3, "most off-view draws are culled");
        require(lit > W * H / 4, "the in-view triangles drew");
    }
    printf("offscreen_cull_render: ok\n");
    return 0;
}
