// Cockpit cabin hull rendered-pixel regression (video.cockpit_cabin_hull).
// The REAL production hull code (game/CabinHull.h: AppendMesh -> SortFarToNear
// -> Flatten -> SetPassState, the same calls WindshieldGlass_DrawCabinHull
// makes) draws a synthetic exterior body through gfx_core -> the real GL
// executor, around a synthetic interior, in the production order of
// Game_DrawSortedNodes (hull colour, interior, hull depth). Columns, left to
// right (orthographic, eye at -z, all quads full height):
//   A  interior present but BEHIND the hull (roof nearer than the headliner on some cars)
//   B  interior present in front of the hull
//   C  no interior: the reported hole, exterior body behind it
//   D  no interior, exterior glass: the window must stay open
// A bright "particle" sheet is drawn after everything (depth tested, no
// depth write) between the hull and the world, like later world effects.
// Renders: option off (today), the production two-pass order, and a naive
// single pass after the interior (shows why the order matters).
// Linux/macOS GL is NOT native Metal acceptance.
#include "../src/render/gfx_core.cpp"
#include "../src/render/gfx_gl.cpp"
#include "../src/diagnostics/observer.cpp"
#include "../game/Graphics.h"
#include "../game/CabinHull.h"
#include <cstdio>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static SDL_Window *testWindow;
extern "C" int Sys_GetOption(const char *, int fallback) { return fallback; }
int Sys_GetOption(const char *, int fallback);
SDL_Window *Platform_GetWindow() { return testWindow; }
int Platform_GetSettingInt(const char *, int fallback) { return fallback; }
const char *Platform_GetSetting(const char *key, const char *fallback) {
    return !strcmp(key, "video.graphics_api") ? "opengl" : fallback;
}
extern "C" void Sys_Log(const char *format, ...) { va_list a; va_start(a,format); vfprintf(stderr,format,a); fputc('\n',stderr); va_end(a); }
GfxExecutor *Gfx_CreateGpuExecutor() { return nullptr; }
bool Gfx_GpuIsAvailable(void) { return false; }
extern "C" unsigned int Sys_GetTicks() { return 0; }
extern "C" double Sys_GetTicksPrecise(void) { return 0; }
extern "C" void Sys_GetDesktopSize(int *w, int *h) { *w = 96; *h = 64; }
#include "touch_input_stub.cpp"   // shared: a new input function is added in one place
void TouchOverlay_RecordFrame(int, int, bool) {}

Graphics *g_pGraphics;
double CGraphics::m_oneOver65536 = 1.0 / 65536.0;
double CGraphics::m_65536 = 65536.0;
static D3DTextureManager g_texManager;
D3DTextureManager *CGraphics::m_pTextureManager = &g_texManager;
const float g_floatHalf = 0.5f;

static void require(bool ok, const char *what) { if (!ok) { fprintf(stderr, "FAIL: %s\n", what); exit(1); } }

static const int W = 96, H = 64;
static const DWORD kWorld = 0xff1a241c, kInterior = 0xff3050c8, kParticle = 0xffff2020;
static const float kEye[3] = { 0.f, 0.f, -100.f };

// One full-height quad x0..x1 at depth z (ortho: z 0.5..2.0 -> raw depth 0..1).
static void quad(std::vector<GfxVertex> &out, float x0, float x1, float z, DWORD diffuse)
{
    const float px[6] = { x0, x1, x0, x1, x1, x0 }, py[6] = { -1, -1, 1, -1, 1, 1 };
    for (int i = 0; i < 6; i++) {
        GfxVertex v = {};
        v.x = px[i]; v.y = py[i]; v.z = z; v.nz = -1; v.diffuse = diffuse;
        out.push_back(v);
    }
}

static void flat(bool depthWrite, bool blend)
{
    Gfx_SetTexture(0, NULL);
    Gfx_SetStageColorOp(0, GFX_TOP_SELECTARG1);
    Gfx_SetStageColorArg1(0, GFX_TA_DIFFUSE);
    Gfx_SetStageAlphaOp(0, GFX_TOP_SELECTARG1);
    Gfx_SetStageAlphaArg1(0, GFX_TA_DIFFUSE);
    Gfx_SetStageColorOp(1, GFX_TOP_DISABLE);
    Gfx_SetDepthTest(TRUE);
    Gfx_SetDepthWrite(depthWrite ? TRUE : FALSE);
    Gfx_SetAlphaBlend(blend ? TRUE : FALSE);
    Gfx_SetSrcBlend(GFX_BLEND_SRCALPHA);
    Gfx_SetDestBlend(GFX_BLEND_INVSRCALPHA);
}

// Synthetic exterior body (node type 8): an opaque panel over x -1..0.4 and a
// glass panel (damage swap textures) over 0.4..1, both at z 1.0 with their
// outward normal (+z) away from the eye, so the eye sees their backs.
static MeshVertexF g_bodyVerts[8];
static MeshTriangle g_bodyTris[4];
static Mesh g_body;
static void buildBody()
{
    const float xs[4] = { -1.f, 0.4f, 0.4f, 1.f };
    for (int panel = 0; panel < 2; panel++) {
        const float x0 = xs[panel * 2], x1 = xs[panel * 2 + 1];
        MeshVertexF *v = &g_bodyVerts[panel * 4];
        const float px[4] = { x0, x1, x0, x1 }, py[4] = { -1, -1, 1, 1 };
        for (int i = 0; i < 4; i++) { memset(&v[i], 0, sizeof v[i]); v[i].x = px[i]; v[i].y = py[i]; v[i].z = 1.0f; }
        const unsigned short base = (unsigned short)(panel * 4);
        const unsigned short ids[2][3] = { { base, (unsigned short)(base + 1), (unsigned short)(base + 2) },
                                           { (unsigned short)(base + 1), (unsigned short)(base + 3), (unsigned short)(base + 2) } };
        for (int t = 0; t < 2; t++) {
            MeshTriangle &tri = g_bodyTris[panel * 2 + t];
            memset(&tri, 0, sizeof tri);
            for (int k = 0; k < 10; k++) tri.textures[k] = -1;
            tri.textures[0] = 2;
            if (panel == 1) { tri.textures[3] = 14; tri.textures[5] = 15; }   // window: damaged/broken swap
            tri.flags = 0x8100;
            for (int k = 0; k < 3; k++) tri.vertexIndex[k] = ids[t][k];
        }
    }
    memset(&g_body, 0, sizeof g_body);
    g_body.pVertexData = (DWORD *)g_bodyVerts;
    g_body.field_0x10 = 8;
    g_body.pTriangles = g_bodyTris;
    g_body.triangleCount = 4;
}

enum Mode { OFF, PRODUCTION, NAIVE };

static void drawHull(const std::vector<GfxVertex> &hull, int pass)
{
    Gfx_PushState();
    CabinHull::SetPassState(pass);
    Gfx_DrawPrimitive(GFX_TRIANGLELIST, hull.data(), (DWORD)hull.size());
    Gfx_PopState();
}

static void render(Mode mode, DWORD *pixels)
{
    std::vector<CabinHull::Tri> tris;
    const float identity[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
    CabinHull::AppendMesh(tris, &g_body, 8, identity, kEye, 0xff808080);
    CabinHull::SortFarToNear(tris);
    std::vector<GfxVertex> hull;
    CabinHull::Flatten(tris, hull);
    require(tris.size() == 2, "production selection: the 2 body triangles, glass skipped");

    std::vector<GfxVertex> world, interior, particle;
    quad(world, -1, 1, 1.99f, kWorld);
    quad(interior, -1, -0.5f, 1.2f, kInterior);    // A: behind the hull (z 1.0)
    quad(interior, -0.5f, 0.0f, 0.6f, kInterior);  // B: in front of the hull
    quad(particle, -1, 1, 1.5f, kParticle);        // between hull and world

    Gfx_SetRaceWorld(TRUE);
    Gfx_Clear(GFX_CLEAR_TARGET | GFX_CLEAR_ZBUFFER, 0xff000000, 1.0f);
    flat(true, false);
    Gfx_DrawPrimitive(GFX_TRIANGLELIST, world.data(), (DWORD)world.size());
    if (mode == PRODUCTION) drawHull(hull, 0);
    flat(true, false);
    Gfx_DrawPrimitive(GFX_TRIANGLELIST, interior.data(), (DWORD)interior.size());
    if (mode == PRODUCTION) drawHull(hull, 1);
    if (mode == NAIVE) {   // one ordinary opaque pass after the interior
        Gfx_PushState();
        CabinHull::SetPassState(0);
        Gfx_SetDepthWrite(TRUE);
        Gfx_DrawPrimitive(GFX_TRIANGLELIST, hull.data(), (DWORD)hull.size());
        Gfx_PopState();
    }
    flat(false, true);
    Gfx_DrawPrimitive(GFX_TRIANGLELIST, particle.data(), (DWORD)particle.size());
    Gfx_EndWorldEffects();
    static DWORD dummy[W * H];
    (void)Gfx_ReadBackBuffer(0, 0, W, H, dummy);
    Gfx_Present(0);
    require(Gfx_ReadBackBuffer(0, 0, W, H, pixels), "readback");
}

static DWORD px(const DWORD *f, int x) { return f[32 * W + x] & 0xffffff; }
static bool near(DWORD a, DWORD b)
{
    for (int s = 0; s < 24; s += 8)
        if (abs((int)((a >> s) & 0xff) - (int)((b >> s) & 0xff)) > 3) return false;
    return true;
}

int main()
{
    require(SDL_Init(SDL_INIT_VIDEO), SDL_GetError());
    Gfx_PrepareGlWindow();
    testWindow = SDL_CreateWindow("cabin hull rendered pixels", W, H, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    require(testWindow != NULL, SDL_GetError());
    require(Gfx_SetVideoMode(W, H, FALSE), "video mode");
    Gfx_SetReadBackWait(TRUE);   // this frame's picture, however far behind the graphics chip is
    static Graphics gfx;
    memset(&gfx, 0, sizeof gfx);
    gfx.resX = W; gfx.resY = H;
    g_pGraphics = &gfx;
    memset(&g_texManager, 0, sizeof g_texManager);
    GfxViewport vp = { 0, 0, W, H, 0.f, 1.f };
    Gfx_SetViewport(&vp);
    GfxMatrix identity = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
    Gfx_SetTransform(GFX_TRANSFORM_WORLD, &identity);
    Gfx_SetTransform(GFX_TRANSFORM_VIEW, &identity);
    GfxMatrix proj = { 1,0,0,0, 0,1,0,0, 0,0,1.f/1.5f,0, 0,0,-0.5f/1.5f,1 };
    Gfx_SetTransform(GFX_TRANSFORM_PROJECTION, &proj);
    Gfx_SetLighting(FALSE);
    Gfx_SetFog(FALSE);
    Gfx_SetCullMode(GFX_CULL_NONE);
    buildBody();

    static DWORD off[W * H], fixed[W * H], naive[W * H];
    render(OFF, off);
    render(PRODUCTION, fixed);
    render(NAIVE, naive);

    const int A = 12, B = 36, C = 57, D = 81;
    const DWORD hullColour = CabinHull::FaceColour(1.0f, 0xff808080) & 0xffffff;
    printf("            A        B        C        D\n");
    printf("off      %06x   %06x   %06x   %06x\n", px(off,A), px(off,B), px(off,C), px(off,D));
    printf("fixed    %06x   %06x   %06x   %06x\n", px(fixed,A), px(fixed,B), px(fixed,C), px(fixed,D));
    printf("naive    %06x   %06x   %06x   %06x   (hull %06x)\n", px(naive,A), px(naive,B), px(naive,C), px(naive,D), hullColour);

    // Option off = today: the hole (C) shows the world through it, with the
    // later particle sheet on top; the interior shows where it exists.
    require(near(px(off,C), kParticle & 0xffffff), "off: hole C shows the world/particles (bug reproduced)");
    require(near(px(off,A), kInterior & 0xffffff) && near(px(off,B), kInterior & 0xffffff), "off: interior A/B");

    // Production order: the hole is filled by the hull and stays opaque to
    // the later particle sheet; the window stays open; the interior wins in
    // A even though the hull is nearer there, and in B.
    require(near(px(fixed,C), hullColour), "fixed: hole C filled by the hull");
    require(near(px(fixed,D), kParticle & 0xffffff), "fixed: window D stays see-through");
    require(near(px(fixed,A), kInterior & 0xffffff), "fixed: interior wins in A although the hull is nearer");
    require(near(px(fixed,B), kInterior & 0xffffff), "fixed: interior wins in B");

    // A naive single depth-tested pass after the interior covers the
    // interior in A: the reason for the colour-before / depth-after order.
    require(near(px(naive,A), hullColour), "naive: hull hides the interior in A (why the order matters)");

    // The hull never changes pixels the interior owns, nor the window.
    require(px(fixed,D) == px(off,D) && px(fixed,A) == px(off,A) && px(fixed,B) == px(off,B),
            "fixed equals off outside the hole");
    printf("cockpit_cabin_hull_render ok\n");
    return 0;
}
