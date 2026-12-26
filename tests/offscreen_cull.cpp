// OpenCMR2: Gfx_SetOffscreenCull (the car reflection faces, Graphics_RenderNodeCubeMapFaces). While it
// is on, a 3D triangle draw whose vertices all lie outside one plane of the clip volume (with a margin
// for the half-pixel offset and rounding) is not recorded: the GPU would clip all of it, so nothing it
// would have drawn is lost. Draws that reach into the view, straddle it, are pre-transformed, are not
// triangles or index past their vertices are recorded as before. Links gfx_core.cpp with a capturing
// executor, like tests/scenery_pack_runtime.cpp.
#include "render/gfx_internal.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <vector>

extern "C" int Sys_GetOption(const char *, int fallback) { return fallback; }
int Platform_GetSettingInt(const char *, int value) { return value; }
const char *Platform_GetSetting(const char *, const char *value) { return value; }
extern "C" void Sys_Log(const char *, ...) {}
extern "C" void Sys_GetDesktopSize(int *w, int *h) { *w = 640; *h = 480; }
extern "C" unsigned int Sys_GetTicks() { return 0; }
extern "C" double Sys_GetTicksPrecise(void) { return 0; }

static unsigned recorded;
struct Capture : GfxExecutor {
    bool SetVideoMode(int, int, bool) override { return true; }
    void SetFullscreen(bool) override {}
    void Execute(GfxFrame &frame, std::vector<GfxTexture *> &, GfxReadback &, bool, bool, bool) override
    {
        for (auto &c : frame.commands)
            if (c.type == GFX_CMD_DRAW)
                recorded++;
    }
    void DestroyTexture(GfxTexture *) override {}
    void ReadTexture(GfxTexture *) override {}
};
GfxExecutor *Gfx_CreateGpuExecutor() { return new Capture; }

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); failures++; } } while (0)

// Draws recorded by one call, after a present.
template <class Draw> static unsigned Recorded(Draw draw)
{
    recorded = 0;
    draw();
    Gfx_Present(FALSE);
    return recorded;
}

static GfxVertex V(float x, float y, float z)
{
    GfxVertex v = {};
    v.x = x;
    v.y = y;
    v.z = z;
    return v;
}

int main(int argc, char **argv)
{
    if (!Gfx_SetVideoMode(640, 480, FALSE)) {
        puts("FAIL: video mode");
        return 1;
    }
    // A 64x64 face: 90 degree perspective, near 0.1, far 80, as the cube faces are drawn.
    GfxViewport viewport = { 0, 0, 64, 64, 0.0f, 1.0f };
    GfxMatrix identity = {}, projection = {};
    identity._11 = identity._22 = identity._33 = identity._44 = 1.0f;
    const float n = 0.1f, f = 80.0f;
    projection._11 = projection._22 = 1.0f;
    projection._33 = f / (f - n);
    projection._34 = 1.0f;
    projection._43 = -n * f / (f - n);
    auto setUp = [&]() {
        Gfx_SetViewport(&viewport);
        Gfx_SetTransform(GFX_TRANSFORM_WORLD, &identity);
        Gfx_SetTransform(GFX_TRANSFORM_VIEW, &identity);
        Gfx_SetTransform(GFX_TRANSFORM_PROJECTION, &projection);
    };
    auto tri = [&](GfxVertex a, GfxVertex b, GfxVertex c, int primitive = GFX_TRIANGLELIST) {
        return Recorded([&]() {
            setUp();
            GfxVertex v[3] = { a, b, c };
            Gfx_DrawPrimitive(primitive, v, 3);
        });
    };

    Gfx_SetOffscreenCull(TRUE);
    DWORD culledBefore = Gfx_GetCulledDraws();
    CHECK(tri(V(-1, 0, 10), V(1, 0, 10), V(0, 1, 10)) == 1);          // in view
    CHECK(tri(V(20, 0, 10), V(30, 0, 10), V(25, 1, 10)) == 0);        // right of it
    CHECK(tri(V(-30, 0, 10), V(-20, 0, 10), V(-25, 1, 10)) == 0);     // left
    CHECK(tri(V(0, 20, 10), V(1, 30, 10), V(0, 25, 10)) == 0);        // above
    CHECK(tri(V(0, -20, 10), V(1, -30, 10), V(0, -25, 10)) == 0);     // below
    CHECK(tri(V(-1, 0, 150), V(1, 0, 150), V(0, 1, 150)) == 0);       // past the far plane
    CHECK(tri(V(-1, 0, -10), V(1, 0, -10), V(0, 1, -10)) == 0);       // behind the eye
    CHECK(Gfx_GetCulledDraws() - culledBefore == 6);
    CHECK(tri(V(5, 0, 10), V(30, 0, 10), V(25, 1, 10)) == 1);         // reaches in from the right
    CHECK(tri(V(-30, 0, 10), V(30, 0, 10), V(0, -30, 10)) == 1);      // corners outside, on different sides
    CHECK(tri(V(10.5f, 0, 10), V(10.5f, 1, 10), V(10.6f, 0, 10)) == 1); // within the margin of the edge
    CHECK(tri(V(-1, 0, 79.9f), V(1, 0, 79.9f), V(0, 1, 79.9f)) == 1);  // just short of the far plane
    CHECK(tri(V(20, 0, 10), V(30, 0, 10), V(25, 1, 10), GFX_TRIANGLESTRIP) == 0);
    CHECK(tri(V(20, 0, 10), V(30, 0, 10), V(25, 1, 10), GFX_TRIANGLEFAN) == 0);
    CHECK(tri(V(20, 0, 10), V(30, 0, 10), V(25, 1, 10), GFX_LINESTRIP) == 1);   // not triangles: kept
    CHECK(tri(V(20, 0, 10), V(30, 0, 10), V(25, 1, 10), GFX_POINTLIST) == 1);

    // Pre-transformed vertices are already in pixels: never culled.
    CHECK(Recorded([&]() {
        setUp();
        GfxTLVertex tl[3] = {};
        tl[0].sx = 1000; tl[1].sx = 1100; tl[2].sx = 1050; tl[2].sy = 10;
        Gfx_DrawPrimitiveTL(GFX_TRIANGLELIST, tl, 3);
    }) == 1);

    // Indexed: the vertices the draw covers decide; an index past them keeps the draw.
    {
        GfxVertex v[4] = { V(20, 0, 10), V(30, 0, 10), V(25, 1, 10), V(0, 0, 10) };
        WORD inside[3] = { 0, 1, 2 }, past[3] = { 0, 1, 3 };
        CHECK(Recorded([&]() { setUp(); Gfx_DrawIndexedPrimitive(GFX_TRIANGLELIST, v, 3, inside, 3); }) == 0);
        CHECK(Recorded([&]() { setUp(); Gfx_DrawIndexedPrimitive(GFX_TRIANGLELIST, v, 3, past, 3); }) == 1);
    }

    // Vertex buffers: drawn by reference once unlocked for a few frames; a lock (new contents) is seen.
    {
        GfxVertexBuffer *buffer = Gfx_CreateVertexBuffer(3);
        GfxVertex *w = Gfx_LockVertexBuffer(buffer);
        w[0] = V(20, 0, 10); w[1] = V(30, 0, 10); w[2] = V(25, 1, 10);
        Gfx_UnlockVertexBuffer(buffer);
        WORD idx[3] = { 0, 1, 2 };
        auto draw = [&]() { setUp(); Gfx_DrawIndexedPrimitiveVB(GFX_TRIANGLELIST, buffer, 0, 3, idx, 3); };
        CHECK(Recorded(draw) == 0);   // just locked: drawn from a copy
        for (int i = 0; i < 6; i++)
            CHECK(Recorded(draw) == 0);   // by reference
        w = Gfx_LockVertexBuffer(buffer);
        w[0] = V(-1, 0, 10); w[1] = V(1, 0, 10); w[2] = V(0, 1, 10);
        Gfx_UnlockVertexBuffer(buffer);
        for (int i = 0; i < 6; i++)
            CHECK(Recorded(draw) == 1);
        w = Gfx_LockVertexBuffer(buffer);
        w[0] = V(20, 0, 10); w[1] = V(30, 0, 10); w[2] = V(25, 1, 10);
        Gfx_UnlockVertexBuffer(buffer);
        for (int i = 0; i < 6; i++)
            CHECK(Recorded(draw) == 0);
        // A new buffer at a freed one's address starts again.
        Gfx_DestroyVertexBuffer(buffer);
        GfxVertexBuffer *again = Gfx_CreateVertexBuffer(3);
        w = Gfx_LockVertexBuffer(again);
        w[0] = V(-1, 0, 10); w[1] = V(1, 0, 10); w[2] = V(0, 1, 10);
        Gfx_UnlockVertexBuffer(again);
        for (int i = 0; i < 6; i++)
            CHECK(Recorded([&]() { setUp(); Gfx_DrawIndexedPrimitiveVB(GFX_TRIANGLELIST, again, 0, 3, idx, 3); }) == 1);
        Gfx_DestroyVertexBuffer(again);
    }

    // A caller that already knows the box of its vertices (the reflection faces' relief copies, drawn six
    // times) passes it, and the test reads it instead of the vertices.
    {
        GfxVertex in[3] = { V(-1, 0, 10), V(1, 0, 10), V(0, 1, 10) }, out[3] = { V(20, 0, 10), V(30, 0, 10), V(25, 1, 10) };
        const float outBox[6] = { 20, 0, 10, 30, 1, 10 }, inBox[6] = { -1, 0, 10, 1, 1, 10 };
        CHECK(Recorded([&]() { setUp(); Gfx_DrawPrimitiveInBox(GFX_TRIANGLELIST, out, 3, outBox); }) == 0);
        CHECK(Recorded([&]() { setUp(); Gfx_DrawPrimitiveInBox(GFX_TRIANGLELIST, in, 3, inBox); }) == 1);
        CHECK(Recorded([&]() { setUp(); Gfx_DrawPrimitiveInBox(GFX_TRIANGLELIST, out, 3, inBox); }) == 1);   // the box decides
        Gfx_SetOffscreenCull(FALSE);
        CHECK(Recorded([&]() { setUp(); Gfx_DrawPrimitiveInBox(GFX_TRIANGLELIST, out, 3, outBox); }) == 1);
        Gfx_SetOffscreenCull(TRUE);
    }

    // One reflection batch: the same transforms may be set repeatedly by the caller.
    // Changing any cull input, restoring a state, or resetting the video mode must take effect.
    {
        GfxVertex edge[3] = {V(11, 0, 10), V(11, 1, 10), V(11.1f, 0, 10)};
        const auto draw = [&] { Gfx_DrawPrimitive(GFX_TRIANGLELIST, edge, 3); };
        setUp();
        CHECK(Recorded(draw) == 1);
        CHECK(Recorded(draw) == 1);
        GfxViewport narrowMargin = viewport;
        narrowMargin.width = 128;
        Gfx_SetViewport(&narrowMargin);
        CHECK(Recorded(draw) == 0);
        Gfx_PushState();
        Gfx_SetViewport(&viewport);
        CHECK(Recorded(draw) == 1);
        Gfx_PopState();
        CHECK(Recorded(draw) == 0);
        GfxMatrix shifted = identity;
        shifted._41 = -3;
        for (int which : {GFX_TRANSFORM_WORLD, GFX_TRANSFORM_VIEW}) {
            Gfx_SetTransform(which, &shifted);
            CHECK(Recorded(draw) == 1);
            Gfx_SetTransform(which, &identity);
            CHECK(Recorded(draw) == 0);
        }
        GfxMatrix wider = projection;
        wider._11 = 0.8f;
        Gfx_SetTransform(GFX_TRANSFORM_PROJECTION, &wider);
        CHECK(Recorded(draw) == 1);
        Gfx_SetTransform(GFX_TRANSFORM_PROJECTION, &projection);
        CHECK(Recorded(draw) == 0);
        // A point near the camera is visible after ResetState switches to identity projection.
        GfxVertex near[3] = {V(0, 0, -0.5f), V(0.5f, 0, -0.5f), V(0, 0.5f, -0.5f)};
        const auto nearDraw = [&] { Gfx_DrawPrimitive(GFX_TRIANGLELIST, near, 3); };
        CHECK(Recorded(nearDraw) == 0);
        CHECK(Gfx_SetVideoMode(800, 600, FALSE));
        CHECK(Recorded(nearDraw) == 1);
    }

    // Optional local microbenchmark, in ns/draw. Set a positive local cutoff to
    // check repeated world transforms; normal CTest has no timing threshold.
    if (argc > 1) {
        using Clock = std::chrono::steady_clock;
        constexpr int count = 500000;
        GfxVertex out[3] = {V(20, 0, 10), V(30, 0, 10), V(25, 1, 10)};
        const float box[6] = {20, 0, 10, 30, 1, 10};
        std::array<GfxMatrix, 64> worlds;
        for (size_t i = 0; i < worlds.size(); ++i) {
            worlds[i] = identity;
            worlds[i]._41 = float(i) / float(worlds.size());
        }
        for (int drawsPerWorld : {0, 4, 1}) {
            setUp();
            std::array<double, 7> ns;
            const DWORD before = Gfx_GetCulledDraws();
            for (double &sample : ns) {
                const auto start = Clock::now();
                for (int i = 0; i < count; ++i) {
                    const size_t world = drawsPerWorld ? (i / drawsPerWorld) % worlds.size() : 0;
                    Gfx_SetTransform(GFX_TRANSFORM_WORLD, &worlds[world]);
                    Gfx_DrawPrimitiveInBox(GFX_TRIANGLELIST, out, 3, box);
                }
                sample = std::chrono::duration<double, std::nano>(Clock::now() - start).count() / count;
            }
            std::sort(ns.begin(), ns.end());
            CHECK(Gfx_GetCulledDraws() - before == count * ns.size());
            printf("%s: %.2f ns/draw\n", drawsPerWorld == 4 ? "Four draws per world" :
                   drawsPerWorld == 1 ? "New world each draw" : "Repeated world", ns[3]);
            if (!drawsPerWorld && atof(argv[1]) > 0)
                CHECK(ns[3] < atof(argv[1]));
        }
    }

    // Off (every other pass): everything is recorded.
    Gfx_SetOffscreenCull(FALSE);
    CHECK(tri(V(20, 0, 10), V(30, 0, 10), V(25, 1, 10)) == 1);
    CHECK(tri(V(-1, 0, 150), V(1, 0, 150), V(0, 1, 150)) == 1);

    Gfx_Shutdown();
    if (failures) {
        printf("FAIL: %d offscreen cull checks\n", failures);
        return 1;
    }
    puts("offscreen cull: off-view triangle draws dropped, reaching/straddling/edge/TL/points/out-of-range kept, buffer versions followed, off by default");
    return 0;
}
