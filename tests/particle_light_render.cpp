// Particle light response rendered-pixel harness (video.particle_light):
// a row of alpha-blended, per-vertex tinted particle quads - rain grey, dust
// brown, spray white, gravel chip - drawn through the REAL shared 3D path
// (gfx_core recording -> real GL executor -> fixed3d pipeline). Each quad's
// colour goes through the production draw-time hook ParticleLight_ShadeRGB
// with the production light field (LightField_Add), exactly as
// Particle_DrawAll and the rain draw call it. Pins: particles inside a
// headlight beam read brighter on screen, particles outside every beam are
// byte-identical to the flag-off frame, a red rear lamp lifts red only, and
// the flag-off frame is byte-identical to a frame with no lights at all.
// The white texture substitutes for the particle art; this proves the colour
// mechanism through real GL blending, not the shipped sprites. Software or
// desktop GL execution here is NOT native Metal acceptance.
#include "../src/render/gfx_core.cpp"
#include "../src/render/gfx_gl.cpp"
#include "../src/diagnostics/observer.cpp"
#include "ParticleLight.h"
#include <cstdio>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <cmath>

FogLightSource g_fogLightSources[LIGHT_FIELD_MAX];
int g_fogLightSourceCount = 0;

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
extern "C" void Sys_GetDesktopSize(int *w, int *h) { *w = 96; *h = 64; }

static void require(bool ok, const char *what) { if (!ok) { fprintf(stderr,"FAIL: %s\n",what); exit(1); } }

static const int W = 96, H = 64;
static GfxVertexBuffer *vb;
static GfxTexture *whiteTex;

// Eight particles: columns 0-3 sit on the headlight axis (lit when a beam is
// on), columns 4-7 sit well off it. Materials cycle rain, dust, spray, chip.
struct TestParticle { float wx, wy, wz; int material; unsigned char r, g, b, a; };
static const TestParticle kParticles[8] = {
    { 0.0f, 1.0f,  6.f, PARTICLE_LIGHT_RAIN,   0x96, 0x96, 0x96, 120 },
    { 0.2f, 1.1f,  9.f, PARTICLE_LIGHT_DUST,   0x70, 0x5a, 0x40, 120 },
    {-0.2f, 0.9f, 12.f, PARTICLE_LIGHT_SPRAY,  0xa0, 0xa8, 0xb0, 120 },
    { 0.1f, 1.0f, 15.f, PARTICLE_LIGHT_DEBRIS, 0x60, 0x58, 0x50, 200 },
    { 9.0f, 1.0f,  6.f, PARTICLE_LIGHT_RAIN,   0x96, 0x96, 0x96, 120 },
    {-9.0f, 1.1f,  9.f, PARTICLE_LIGHT_DUST,   0x70, 0x5a, 0x40, 120 },
    { 0.0f, 8.0f, 12.f, PARTICLE_LIGHT_SPRAY,  0xa0, 0xa8, 0xb0, 120 },
    { 0.1f, 1.0f, -6.f, PARTICLE_LIGHT_DEBRIS, 0x60, 0x58, 0x50, 200 },   // behind the lamp
};
static const float kEye[3] = { 0.f, 2.f, -6.f };   // chase camera behind the lamp

static DWORD argb(int r, int g, int b, int a) { return ((DWORD)a << 24) | ((DWORD)r << 16) | ((DWORD)g << 8) | (DWORD)b; }

static void drawParticles(bool lightOn, DWORD *pixels)
{
    Gfx_Clear(GFX_CLEAR_TARGET | GFX_CLEAR_ZBUFFER, 0xff101010, 1.0f);
    Gfx_SetTexture(0, whiteTex);
    for (int q = 0; q < 8; q++) {
        const TestParticle &p = kParticles[q];
        unsigned char r = p.r, g = p.g, b = p.b;
        FixVector pos = { (int)std::lround(p.wx * 65536.f), (int)std::lround(p.wy * 65536.f), (int)std::lround(p.wz * 65536.f) };
        ParticleLight_ShadeRGB(lightOn, p.material, &pos, kEye[0], kEye[1], kEye[2], &r, &g, &b);
        const float x0 = -1.f + q * 0.25f + 0.02f, x1 = x0 + 0.21f, y0 = -0.4f, y1 = 0.4f;
        GfxVertex *v = Gfx_LockVertexBuffer(vb);
        require(v != NULL, "lock");
        const float px[4] = { x0, x1, x0, x1 }, py[4] = { y0, y0, y1, y1 };
        for (int i = 0; i < 4; i++) {
            memset(&v[i], 0, sizeof v[i]);
            v[i].x = px[i]; v[i].y = py[i]; v[i].z = 1.f; v[i].nz = -1.f;
            v[i].diffuse = argb(r, g, b, p.a);
            v[i].specular = 0xff000000;
        }
        Gfx_UnlockVertexBuffer(vb);
        Gfx_DrawPrimitiveVB(GFX_TRIANGLESTRIP, vb, 0, 4);
    }
    DWORD dummy[4];
    (void)Gfx_ReadBackBuffer(0, 0, W, H, dummy);
    Gfx_Present(0);
    require(Gfx_ReadBackBuffer(0, 0, W, H, pixels), "readback");
}

static int chan(DWORD px, int c) { return (int)((px >> (c * 8)) & 0xff); }   // 0 blue, 1 green, 2 red
static double columnSum(const DWORD *pixels, int q, int c)   // mean channel over the quad's centre
{
    int cx = (int)((q * 0.25f + 0.02f + 0.105f) * 0.5f * W), cy = H / 2;
    double s = 0; int n = 0;
    for (int y = cy - 4; y <= cy + 4; y++) for (int x = cx - 3; x <= cx + 3; x++) { s += chan(pixels[y * W + x], c); n++; }
    return s / n;
}
static double lum(const DWORD *pixels, int q) { return columnSum(pixels, q, 0) + columnSum(pixels, q, 1) + columnSum(pixels, q, 2); }
static bool sameColumn(const DWORD *a, const DWORD *b, int q)
{
    int x0 = (int)((q * 0.25f + 0.02f) * 0.5f * W) + 1, x1 = (int)((q * 0.25f + 0.23f) * 0.5f * W) - 1;
    for (int y = 0; y < H; y++) for (int x = x0; x <= x1; x++) if (a[y * W + x] != b[y * W + x]) return false;
    return true;
}
static void dumpPpm(const char *prefix, const char *tag, const DWORD *pixels)
{
    if (!prefix) return;
    FILE *f = fopen((std::string(prefix) + "-" + tag + ".ppm").c_str(), "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    for (int i = 0; i < W * H; i++) { fputc(chan(pixels[i],2),f); fputc(chan(pixels[i],1),f); fputc(chan(pixels[i],0),f); }
    fclose(f);
}
static void addLamp(float x, float y, float z, float dx, float dy, float dz, float intensity, float r, float g, float b)
{
    FixVector pos = { (int)(x * 65536), (int)(y * 65536), (int)(z * 65536) };
    FixVector dir = { (int)(dx * 65536), (int)(dy * 65536), (int)(dz * 65536) };
    require(LightField_Add(&pos, &dir, (int)(intensity * 65536), (int)(r * 65536), (int)(g * 65536), (int)(b * 65536)) > 0, "light add");
}

int main(int argc, char **argv)
{
    require(SDL_Init(SDL_INIT_VIDEO), SDL_GetError());
    Gfx_PrepareGlWindow();
    testWindow = SDL_CreateWindow("particle light rendered pixels", W, H, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    require(testWindow != NULL, SDL_GetError());
    require(Gfx_SetVideoMode(W, H, FALSE), "video mode");
    Gfx_SetReadBackWait(TRUE);   // this frame's picture, however far behind the graphics chip is

    GfxViewport vp = { 0, 0, W, H, 0.f, 1.f };
    Gfx_SetViewport(&vp);
    GfxMatrix identity = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
    Gfx_SetTransform(GFX_TRANSFORM_WORLD, &identity);
    Gfx_SetTransform(GFX_TRANSFORM_VIEW, &identity);
    GfxMatrix proj = { 1,0,0,0, 0,1,0,0, 0,0,1.f/1.5f,0, 0,0,-0.5f/1.5f,1 };
    Gfx_SetTransform(GFX_TRANSFORM_PROJECTION, &proj);
    Gfx_SetLighting(FALSE);
    Gfx_SetCullMode(GFX_CULL_NONE);
    Gfx_SetDepthTest(FALSE);
    Gfx_SetDepthWrite(FALSE);
    Gfx_SetAlphaBlend(TRUE);
    Gfx_SetSrcBlend(GFX_BLEND_SRCALPHA);
    Gfx_SetDestBlend(GFX_BLEND_INVSRCALPHA);
    Gfx_SetStageAlphaOp(0, GFX_TOP_MODULATE);
    Gfx_SetAlphaTest(TRUE);
    Gfx_SetAlphaFunc(GFX_CMP_GREATEREQUAL);
    Gfx_SetAlphaRef(1);

    vb = Gfx_CreateVertexBuffer(4);
    require(vb != NULL, "vertex buffer");
    whiteTex = Gfx_CreateTexture(1, 1, GFX_FORMAT_BGRA8, 1, 0);
    require(whiteTex != NULL, "white texture");
    {   GfxLockedRect lr;
        require(Gfx_LockTexture(whiteTex, 0, 0, &lr), "lock white");
        memset(lr.pixels, 0xff, 4);
        Gfx_UnlockTexture(whiteTex, 0, 0);
    }
    const char *prefix = argc > 1 ? argv[1] : nullptr;
    static DWORD noLights[W * H], off[W * H], on[W * H], rear[W * H];

    // Baseline: no lights recorded, flag on - the hook must not touch anything.
    LightField_Clear();
    drawParticles(true, noLights);
    dumpPpm(prefix, "no-lights", noLights);

    // Warm-white headlight at the origin, pointing down the row (+z).
    LightField_Clear();
    addLamp(0.f, 1.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 0.92f, 0.8f);
    drawParticles(false, off);
    dumpPpm(prefix, "beam-flag-off", off);
    require(memcmp(off, noLights, sizeof off) == 0, "flag off with a beam is byte-identical to no lights");
    drawParticles(true, on);
    dumpPpm(prefix, "beam-flag-on", on);
    const char *names[4] = { "rain", "dust", "spray", "chip" };
    for (int q = 0; q < 4; q++) {
        double a = lum(off, q), b = lum(on, q);
        printf("%s in beam: off %.1f on %.1f\n", names[q], a, b);
        char msg[96]; snprintf(msg, sizeof msg, "beam lifts the %s particle on screen", names[q]);
        require(b > a + 15.0, msg);
    }
    for (int q = 4; q < 8; q++) {
        char msg[96]; snprintf(msg, sizeof msg, "%s outside every beam is byte-identical", names[q - 4]);
        require(sameColumn(off, on, q), msg);
    }
    require(lum(on, 0) > lum(on, 4) + 15.0, "same rain drop: lit inside the beam, plain outside");

    // Red rear lamp pointing back at the near particles from in front of them:
    // red rises, green and blue stay.
    LightField_Clear();
    addLamp(0.f, 1.f, 20.f, 0.f, 0.f, -1.f, 0.7f, 1.f, 0.f, 0.f);
    drawParticles(true, rear);
    dumpPpm(prefix, "rear-lamp", rear);
    require(columnSum(rear, 2, 2) > columnSum(off, 2, 2) + 8.0, "rear lamp lifts red on the spray particle");
    require(std::fabs(columnSum(rear, 2, 1) - columnSum(off, 2, 1)) < 1.0 &&
            std::fabs(columnSum(rear, 2, 0) - columnSum(off, 2, 0)) < 1.0, "rear lamp leaves green and blue alone");

    printf("particle_light_render: ok\n");
    return 0;
}
