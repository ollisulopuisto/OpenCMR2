// Swaying trees, drawn by the real renderer the argument names ("sdl_gpu" or "opengl") and read back: a tree in a vertex
// buffer that the vertex shader moves (Gfx_SetWind) must give the picture, shadow included, of the same tree moved
// here with SceneryMotion::ApplyWind and drawn without wind.
#include "race_frame_harness.h"
#include "../game/SceneryMotion.h"

static const float kBottom = -1, kHeight = 11;
static GfxTexture *leaves;
static GfxVertexBuffer *buffer;
static std::vector<GfxVertex> tree;

static float Rand() { static unsigned seed = 5; seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0f; }

static void MakeTree()
{
    leaves = Gfx_CreateTexture(64, 64, GFX_FORMAT_BGRA8, 1, 0);
    GfxLockedRect r = {};
    Check(leaves && Gfx_LockTexture(leaves, 0, 0, &r), "test texture");
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {   // round holes, and colours that show a shift of the texture
            const bool hole = std::hypot(x % 16 - 7.5f, y % 16 - 7.5f) < 4;
            const DWORD c = (hole ? 0u : 0xff000000u) | (DWORD)(x * 4) << 16 | (DWORD)(y * 4) << 8 | (DWORD)((x ^ y) & 63) * 4;
            memcpy((BYTE *)r.pixels + y * r.pitch + x * 4, &c, 4);
        }
    Gfx_UnlockTexture(leaves, 0, 0);
    for (int i = 0; i < 40; i++) {   // leaning cards from the foot to above the top
        const float x = Rand() * 6 - 3, z = Rand() * 4 - 2, y = kBottom + kHeight * i / 40, w = 1.5f, h = 1.5f;
        GfxVertex v[4] = {};
        for (int k = 0; k < 4; k++) {
            const float a = k == 1 || k == 2, b = k >= 2;
            v[k].x = x + (a - .5f) * 2 * w; v[k].y = y + b * h; v[k].z = z + a; v[k].nz = -1;
            v[k].u0 = .1f + .5f * Rand(); v[k].v0 = .1f + .5f * Rand();
            v[k].u0 += a * .3f; v[k].v0 += b * .3f;
            v[k].diffuse = 0xffffffff;
        }
        for (int k : {0, 1, 2, 0, 2, 3}) tree.push_back(v[k]);
    }
    buffer = Gfx_CreateVertexBuffer((DWORD)tree.size());
    GfxVertex *v = buffer ? Gfx_LockVertexBuffer(buffer) : NULL;
    Check(v != NULL, "vertex buffer");
    memcpy(v, tree.data(), tree.size() * sizeof *v);
    Gfx_UnlockVertexBuffer(buffer);
}

enum How { STILL, IN_THE_SHADER, MOVED_HERE };

// A floor, the tree, and right after it, in the same place and state, a post that never sways.
static void Frame(How how, const SceneryMotion::WindFrame &wind, float x, float z)
{
    static const WORD quad[6] = {0, 1, 2, 0, 2, 3};
    BeginWorld(true, 0xff6080a0);
    GfxVertex floor[4] = {};
    for (int i = 0; i < 4; i++) { floor[i].x = i == 1 || i == 2 ? 70.f : -70.f; floor[i].y = -6; floor[i].z = i >= 2 ? 70.f : 6.f; floor[i].diffuse = 0xffa0a0a0; }
    Gfx_DrawIndexedPrimitive(GFX_TRIANGLELIST, floor, 4, quad, 6);
    GfxMatrix place = {};
    place._11 = place._33 = .8f; place._13 = .6f; place._31 = -.6f; place._22 = place._44 = 1;
    place._41 = x; place._42 = -5; place._43 = z;
    Gfx_SetTransform(GFX_TRANSFORM_WORLD, &place);
    Gfx_SetTexture(0, leaves);
    Gfx_SetStageColorOp(0, GFX_TOP_SELECTARG1);
    Gfx_SetStageAlphaOp(0, GFX_TOP_SELECTARG1);
    Gfx_SetAlphaTest(TRUE);
    Gfx_SetAlphaFunc(GFX_CMP_GREATEREQUAL);
    Gfx_SetAlphaRef(128);
    if (how == MOVED_HERE) {
        std::vector<GfxVertex> moved = tree;
        for (GfxVertex &v : moved) SceneryMotion::ApplyWind(wind, kBottom, kHeight, &v.x, v.y, &v.u0, &v.v0);
        Gfx_DrawPrimitive(GFX_TRIANGLELIST, moved.data(), (DWORD)moved.size());
    } else {
        const GfxWind sway = {wind.offset, wind.rustle, kBottom, kHeight, {wind.phase[0], wind.phase[1], wind.phase[2], wind.phase[3]}};
        if (how == IN_THE_SHADER) Gfx_SetWind(&sway);
        Gfx_DrawPrimitiveVB(GFX_TRIANGLELIST, buffer, 0, (DWORD)tree.size());
        Gfx_SetWind(NULL);
    }
    GfxVertex post[3] = {};
    for (int i = 0; i < 3; i++) { post[i].x = 5 + i * .7f; post[i].y = i == 1 ? 9.f : -1.f; post[i].u0 = .02f; post[i].v0 = i * .3f; }
    Gfx_DrawPrimitive(GFX_TRIANGLELIST, post, 3);
    Gfx_SetAlphaTest(FALSE);
    Gfx_SetTexture(0, NULL);
    Gfx_EndWorldEffects();
}

static int Moved(const Picture &a, const Picture &b, int y0, int y1)   // pixels of these rows that differ by more than a rounding
{
    int n = 0;
    for (int y = y0; y < y1; y++)
        for (int x = 0; x < W; x++) {
            const Rgb p = At(a, x, y), q = At(b, x, y);
            n += std::abs(p.r - q.r) > 12 || std::abs(p.g - q.g) > 12 || std::abs(p.b - q.b) > 12;
        }
    return n;
}

int main(int argc, char **argv)
{
    if (int code = OpenRenderer(argc, argv, "tree wind")) return code;
    MakeTree();
    Gfx_SetShadows(1, 5);
    const float x = -2, z = 17;
    const Picture still = ReadFrames([&] { Frame(STILL, {}, x, z); });
    for (unsigned second : {3u, 40u, 3111u}) {
        // Five times the strength of the game's wind, or most of it would be less than a pixel here.
        const auto wind = SceneryMotion::MakeWindFrame(kHeight, second * 25 * 65536ull, 777, 1, 5);
        const Picture shader = ReadFrames([&] { Frame(IN_THE_SHADER, wind, x, z); }), here = ReadFrames([&] { Frame(MOVED_HERE, wind, x, z); });
        const int tree = Moved(still, here, 0, H / 2), floor = Moved(still, here, H * 3 / 4, H), wrong = Moved(shader, here, 0, H);
        printf("%s, second %u: lean %.2f, %d pixels of the tree and %d of the floor moved, %d differ from the tree moved here\n",
               renderer, second, wind.offset, tree, floor, wrong);
        Check(tree > 1000, "the tree sways");
        Check(floor > 60, "and its shadow");
        Check(wrong <= 25, "the shader moves it as ApplyWind does");
    }
    // Only the leaves' texture: no lean.
    auto rustle = SceneryMotion::MakeWindFrame(kHeight, 40 * 25 * 65536ull, 777, 1, 5);
    rustle.offset = 0;
    const Picture shader = ReadFrames([&] { Frame(IN_THE_SHADER, rustle, x, z); }), here = ReadFrames([&] { Frame(MOVED_HERE, rustle, x, z); });
    printf("%s, rustle alone: %d pixels moved, %d differ\n", renderer, Moved(still, here, 0, H), Moved(shader, here, 0, H));
    Check(Moved(still, here, 0, H) > 400 && Moved(shader, here, 0, H) <= 25, "the leaves rustle as ApplyWind says");

    // A tree beside the view that leans into it is not culled as off screen.
    SceneryMotion::WindFrame lean = {};
    lean.offset = 14;   // up to 11 units to the right and 8 away
    const float beside = -28;
    const Picture nothing = ReadFrames([&] { Frame(STILL, {}, beside, z); });
    Gfx_SetOffscreenCull(TRUE);
    const Picture culled = ReadFrames([&] { Frame(IN_THE_SHADER, lean, beside, z); });
    Gfx_SetOffscreenCull(FALSE);
    const Picture all = ReadFrames([&] { Frame(IN_THE_SHADER, lean, beside, z); });
    printf("%s, beside the view: %d pixels lean in, %d lost to the culling\n", renderer, Moved(nothing, all, 0, H / 2), Moved(all, culled, 0, H));
    Check(Moved(nothing, all, 0, H / 2) > 100, "the tree leans into the view");
    Check(!Moved(all, culled, 0, H), "a leaning tree is not culled");
    return CloseRenderer("tree wind");
}
