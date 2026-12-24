// What the cockpit view draws around the driver, through the game's own functions with a made-up car: the dirt and
// the cracks on the windscreen, the exterior window that must not hide the fog, and the closed cabin (interior,
// its completed half, the hull behind it) in the order that keeps the original interior on top.
// The nodes, meshes and the CIN glass section are synthetic; the draws are captured (capture_executor.h).
#include "port/types.h"
#include "CameraRecord.h"
#include "Car.h"
#include "CarInfo.h"
#include "CarInterior.h"
#include "CarParts.h"
#include "Game.h"
#include "Graphics.h"
#include "Mesh.h"
#include "MeshVertex.h"
#include "SceneNode.h"
#include "StageBlock.h"
#include "Texture.h"
#include "WindshieldDirt.h"
#include "port/sys.h"
#include "capture_executor.h"
#include "test_mesh.h"
#pragma push_macro("rand")   // port/msvcrt.h defines it, libstdc++'s <algorithm> declares it
#undef rand
#include <algorithm>
#pragma pop_macro("rand")
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

extern int WindshieldGlass_SetupCar(int car);
extern void WindshieldGlass_RetryPending();
extern void WindshieldGlass_ResetCache();
extern int WindshieldGlass_GetInfo(int car, int *window, int *slot, unsigned *group, int *damagedTexture, int *brokenTexture);
extern void Windshield_DrawCrackPane(int view);
extern void Windshield_ResetAll();
extern void Game_DrawViewMaskNode(SceneNode *node, int bit);
extern void Game_DrawSortedNodes(int bit);
extern WindshieldMap g_windshieldMaps[];
extern CarPartSet *g_carPartSets, *g_carPartSetLookup[8];
extern CarInfoDirectory *g_carInfoBuffers[8];
extern CameraRecord g_viewRecords[4];
extern Car *g_cars[40], *g_carBuffer;
extern int g_carCount;
extern SceneNode *g_unk0x0059be6c;

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "cockpit draw: line %d: %s\n", __LINE__, #x); return 1; } } while (0)

enum { DOOR = 1, PILLAR, ROOF, FLOOR, BODY, CRACKED, BROKEN, WHEEL, NEW_DOOR, TINTED, CUT_OUT, STICKER, TEXTURES };
static Texture textures[TEXTURES];

// Driver's door, pillar, roof and floor, x forward, half width 0.7: the passenger's side is open, as in the game.
static void Cabin(TestMesh &m, int door)
{
    m.Quad({.8f, -.5f, .7f}, {.8f, .1f, .7f}, {-.1f, .1f, .7f}, {-.1f, -.5f, .7f}, door);
    m.Quad({.8f, .1f, .7f}, {.75f, .1f, .7f}, {.1f, .55f, .6f}, {.15f, .55f, .6f}, PILLAR);
    m.Quad({.2f, .6f, .6f}, {.2f, .6f, -.6f}, {-.1f, .6f, -.6f}, {-.1f, .6f, .6f}, ROOF);
    m.Quad({.8f, -.5f, .7f}, {.8f, -.5f, -.7f}, {0, -.5f, -.7f}, {0, -.5f, .7f}, FLOOR);
    m.Finish();
}

static const GfxTexture *TextureOf(const CapturedDraw &d) { return d.state.stages[0].texture; }

// One letter for each step of the closed cabin, repeats dropped: C hull colour, D hull depth, I the interior's own
// door, F the door the game adds on the passenger's side.
static std::string Order(const Capture *capture, int door)
{
    std::string order;
    for (const CapturedDraw &d : capture->draws) {
        char step = 0;
        if (d.vertices.empty()) continue;
        if (TextureOf(d) == nullptr) {
            const bool keepsColour = d.state.alphaBlend && d.state.srcBlend == GFX_BLEND_ZERO && d.state.destBlend == GFX_BLEND_ONE;
            step = d.state.depthWrite ? (keepsColour ? 'D' : '?') : (d.state.alphaBlend ? '?' : 'C');
        } else if (TextureOf(d) == textures[door].pSurface) {
            float side = 0;
            for (const GfxVertex &v : d.vertices) side = std::min(side, v.z);
            step = side < -.6f ? 'F' : 'I';
            if (!d.state.depthWrite) step = '?';
        }
        if (step && (order.empty() || order.back() != step)) order += step;
    }
    return order;
}

// Alpha of every texel of a 4x4 texture: the first `solid` ones 255, the rest `alpha`.
static void Paint(int texture, int solid, int alpha)
{
    GfxLockedRect r = {};
    Gfx_LockTexture(textures[texture].pSurface, 0, 0, &r);
    for (int i = 0; i < 16; i++) ((DWORD *)((BYTE *)r.pixels + i / 4 * r.pitch))[i % 4] = (DWORD)(i < solid ? 255 : alpha) << 24;
    Gfx_UnlockTexture(textures[texture].pSurface, 0, 0);
}

int main()
{
    Capture *capture = Capture::Install();
    for (int i = 0; i < TEXTURES; i++) {
        textures[i].textureId = (USHORT)i;
        textures[i].pSurface = Gfx_CreateTexture(4, 4, GFX_FORMAT_BGRA8, 1, 0);
        GraphicsTestAccess::Textures()[i] = &textures[i];
    }
    for (const char *option : {"video.windshield_crack_overlay", "video.windshield_cracks", "video.cockpit_glass_fog", "video.windshield_dirt_fine"})
        Sys_SetOptionTemporary(option, 1);
    for (const char *option : {"video.cockpit_cabin_hull", "video.cockpit_full_interior", "video.cockpit_extend_rear", "video.cockpit_mesh", "video.dump_interior"})
        Sys_SetOptionTemporary(option, 0);

    static Car car;
    static CarPartSet parts;
    static SceneNode body, windscreenNode, roofNode, windowNode, interior, wheelNode, wiper;
    g_cars[0] = g_carBuffer = &car;
    g_carCount = 1;
    g_carPartSets = g_carPartSetLookup[0] = &parts;
    Place(body, nullptr, 0, nullptr);
    car.pBodyNode = &body;

    // The windscreen from (1.2, 0.2) up to (0.6, 0.6): the two faces towards the driver are the ones to draw on.
    TestMesh exterior;
    const Point low = {1.2f, .2f, .6f}, high = {.6f, .6f, .5f}, lowR = {1.2f, .2f, -.6f}, highR = {.6f, .6f, -.5f};
    exterior.Triangle({0, 0, 2}, {1, 0, 2}, {1, 1, 2}, BODY);
    exterior.Quad(low, lowR, highR, high, BODY, 0x8400);   // seen from outside
    exterior.Quad(low, high, highR, lowR, BODY, 0x400);
    exterior.Finish();
    Place(windscreenNode, &body, 7, &exterior.mesh);
    windscreenNode.world.position.x = 10 << 16;
    TestMesh roof;
    roof.Triangle({-1, 1, -1}, {-1, 1, 1}, {1, 1, 0}, BODY);
    roof.Finish();
    Place(roofNode, &body, 0x10, &roof.mesh);
    parts.count = 2;
    parts.geometry.nodes[0] = &windscreenNode;
    parts.geometry.meshes[0] = &exterior.mesh;
    parts.geometry.nodes[1] = &roofNode;
    parts.geometry.meshes[1] = &roof.mesh;

    TestMesh cabin, wheel;
    Cabin(cabin, DOOR);
    wheel.Triangle({.2f, 0, .35f}, {.2f, .2f, .25f}, {.2f, .1f, .45f}, WHEEL);
    wheel.Finish();
    Place(interior, &body, 0x1014, &cabin.mesh);
    Place(wheelNode, &interior, 0x1b, &wheel.mesh);
    interior.pFirstChild = &wheelNode;
    Place(wiper, &interior, 0x16, nullptr);
    wiper.local.position.x = (int)(1.15f * 65536);
    wiper.local.position.y = (int)(.23f * 65536);
    g_carInteriorRoots[0] = &interior;
    g_carInteriorNodeRows[0].wiperNodes[0] = &wiper;

    // The interior is attached before the car's glass section and damage textures are there. Neither miss may stick:
    // the one retry after the stage's objects are loaded finds the windscreen, from the CIN itself.
    WindshieldGlass_ResetCache();
    CHECK(WindshieldGlass_SetupCar(0) == -1);
    CHECK(!WindshieldGlass_GetInfo(0, nullptr, nullptr, nullptr, nullptr, nullptr));
    static struct { CarInfoDirectory directory; CarGlassProfile glass; } cin;
    const Point corners[6] = {low, high, {-.2f, .6f, .55f}, {-1.2f, .6f, .5f}, {-1.5f, .2f, .6f}, {.9f, .2f, .65f}};
    for (int i = 0; i < 6; i++) {
        cin.glass.windowVertices[i].x = (int)(corners[i].x * 65536);
        cin.glass.windowVertices[i].y = (int)(corners[i].y * 65536);
        cin.glass.windowVertices[i].z = (int)(corners[i].z * 65536);
    }
    cin.directory.sectionOffsets[CAR_INFO_GLASS] = (int)((BYTE *)&cin.glass - (BYTE *)&cin.directory);
    g_carInfoBuffers[0] = &cin.directory;
    WindshieldGlass_RetryPending();
    CHECK(!WindshieldGlass_GetInfo(0, nullptr, nullptr, nullptr, nullptr, nullptr));
    for (MeshTriangle &t : exterior.triangles)
        if (t.flags & 0x400) { t.textures[3] = CRACKED; t.textures[5] = BROKEN; }
    WindshieldGlass_RetryPending();
    int window = -1, cracked = -1, broken = -1;
    unsigned group = 0;
    CHECK(WindshieldGlass_GetInfo(0, &window, nullptr, &group, &cracked, &broken));
    CHECK(window == 0 && group == 0x100 && cracked == CRACKED && broken == BROKEN);

    // Clean, whole glass: nothing. Dirty glass: one see-through layer on the two inner triangles, where the car is,
    // hidden by the dash and hiding nothing itself.
    Windshield_ResetAll();
    Windshield_DrawCrackPane(0);
    capture->Take();
    CHECK(capture->draws.empty());
    memset(g_windshieldMaps[0].dirt, 120, sizeof g_windshieldMaps[0].dirt);
    Windshield_DrawCrackPane(0);
    capture->Take();
    CHECK(capture->draws.size() == 1);
    const CapturedDraw dirt = capture->draws[0];
    CHECK(!dirt.transformed && dirt.vertices.size() == 6 && dirt.state.world._41 == 10);
    CHECK(dirt.state.depthTest && !dirt.state.depthWrite && dirt.state.alphaBlend);
    CHECK(dirt.state.srcBlend == GFX_BLEND_SRCALPHA && dirt.state.destBlend == GFX_BLEND_INVSRCALPHA);
    for (int i = 0; i < 6; i++) {
        const MeshVertexF &v = exterior.vertices[9 + i];
        CHECK(dirt.vertices[i].x == v.x && dirt.vertices[i].y == v.y && dirt.vertices[i].z == v.z);
    }
    float du = 0;   // the picture is spread over the glass
    for (const GfxVertex &v : dirt.vertices) du = std::max(du, std::fabs(v.u0 - dirt.vertices[0].u0));
    CHECK(du > .5f);

    // Cracked: the damage picture as one more layer, only with the option on.
    Windshield_Reset(&g_windshieldMaps[0], 1);
    for (MeshTriangle &t : exterior.triangles) if (t.flags & 0x400) t.field_0x2c = 3;
    Windshield_DrawCrackPane(0);
    capture->Take();
    CHECK(capture->draws.size() == 2);   // a triangle each
    for (const CapturedDraw &d : capture->draws) {
        CHECK(TextureOf(d) == textures[CRACKED].pSurface && d.vertices.size() == 3 && d.state.world._41 == 10);
        CHECK(d.state.depthTest && !d.state.depthWrite && d.state.alphaBlend);
    }
    Sys_SetOptionTemporary("video.windshield_crack_overlay", 0);
    Windshield_DrawCrackPane(0);
    capture->Take();
    CHECK(capture->draws.empty());
    for (MeshTriangle &t : exterior.triangles) t.field_0x2c = 0;

    // Set up with the cracks option off, the same cockpit still gets its dirt and only loses the cracks.
    WindshieldGlass_ResetCache();
    CHECK(WindshieldGlass_SetupCar(0) == 0);
    Windshield_Reset(&g_windshieldMaps[0], 1);
    memset(g_windshieldMaps[0].dirt, 120, sizeof g_windshieldMaps[0].dirt);
    for (MeshTriangle &t : exterior.triangles) if (t.flags & 0x400) t.field_0x2c = 3;
    Windshield_DrawCrackPane(0);
    capture->Take();
    CHECK(capture->draws.size() == 1 && TextureOf(capture->draws[0]) == TextureOf(dirt) && capture->draws[0].vertices.size() == 6);
    for (MeshTriangle &t : exterior.triangles) t.field_0x2c = 0;

    // A car without a body mesh gives the dirt nothing to lie on, and it does not fall back to a layer on the screen.
    memset(g_windshieldMaps[0].dirt, 120, sizeof g_windshieldMaps[0].dirt);
    parts.geometry.meshes[0] = nullptr;
    Windshield_DrawCrackPane(0);
    capture->Take();
    CHECK(capture->draws.empty());
    parts.geometry.meshes[0] = &exterior.mesh;

    // The exterior model's window (type 0x14) right in front of the driver: writing depth there would tell the fog
    // that the whole view is a hand's breadth away. The interior's root has the same type and must write it.
    TestMesh pane;
    pane.Quad(low, high, highR, lowR, BODY);
    pane.Finish();
    Place(windowNode, &body, 0x14, &pane.mesh);
    CGraphics::SetZWriteEnable(1);
    auto writesDepth = [&](SceneNode *node, int cameraType) {
        g_viewRecords[0].type = cameraType;
        Game_DrawViewMaskNode(node, 0);
        capture->Take();
        int state[10];
        Gfx_GetBlendDepthState(state);
        return state[1] != 1 || capture->draws.empty() ? -1 : (int)capture->draws[0].state.depthWrite;
    };
    const int cockpit = 3, chase = 4;
    CHECK(writesDepth(&windowNode, cockpit) == 0);
    CHECK(writesDepth(&windowNode, chase) == 1);
    CHECK(writesDepth(&interior, cockpit) == 1);

    // The cockpit model's own windscreen, as every shipped car has it: solid vertices, a tinted texture with the solid
    // frame in it, in one mesh with a sun strip and a cut-out. Only the tint must leave the scenery's depth alone; its solid
    // texels are drawn first, with depth.
    Paint(TINTED, 4, 100);
    Paint(CUT_OUT, 8, 0);
    Paint(STICKER, 16, 0);
    TestMesh glass;
    for (int texture : {TINTED, CUT_OUT, STICKER}) glass.Quad(low, high, highR, lowR, texture);
    glass.Finish();
    glass.mesh.flags |= 0x8 | MESH_FLAG_GLASS_NO_ZWRITE;
    static SceneNode glassNode;
    Place(glassNode, &interior, 7, &glass.mesh);
    g_viewRecords[0].type = cockpit;
    extern int g_depthSortDrawLists;
    auto passes = [&] {   // per draw: texture, depth written or not, lowest alpha kept
        Game_DrawViewMaskNode(&glassNode, 0);
        capture->Take();
        std::string s;
        for (const CapturedDraw &d : capture->draws)
            for (int t : {TINTED, CUT_OUT, STICKER})
                if (TextureOf(d) == textures[t].pSurface)
                    s += (t == TINTED ? "tint" : t == CUT_OUT ? "cut" : "sticker") + std::string(d.state.depthWrite ? "+" : "-") + std::to_string(d.state.alphaRef) + " ";
        return s;
    };
    const int sorted = g_depthSortDrawLists;
    g_depthSortDrawLists = 1;
    CHECK(passes() == "tint+250 tint-1 cut+1 sticker+1 ");
    Paint(TINTED, 16, 0);     // repainted solid: noticed
    CHECK(passes() == "tint+1 cut+1 sticker+1 ");
    Paint(TINTED, 4, 100);
    glass.mesh.flags &= ~MESH_FLAG_GLASS_NO_ZWRITE;   // the option off, or not a cockpit
    CHECK(passes() == "tint+1 cut+1 sticker+1 ");
    glass.mesh.flags |= MESH_FLAG_GLASS_NO_ZWRITE;
    g_depthSortDrawLists = 0;   // drawn without blending: nothing to see through, one draw
    CHECK(passes() == "tint+1 cut+1 sticker+1 ");
    g_depthSortDrawLists = sorted;
    Sys_SetOptionTemporary("video.cockpit_glass_fog", 0);
    CHECK(writesDepth(&windowNode, cockpit) == 1);
    Sys_SetOptionTemporary("video.cockpit_glass_fog", 1);

    // The closed cabin. The hull's colour goes first and the interior covers it; its depth goes last.
    static SceneNode camera;
    Place(camera, nullptr, 0, nullptr);
    camera.world.position.y = (int)(.2f * 65536);
    camera.world.position.z = (int)(.35f * 65536);
    g_viewNodes[0] = g_unk0x0059be6c = &camera;
    auto cabinOrder = [&](SceneNode *root, int cameraType, int hull, int full, int door) {
        Sys_SetOptionTemporary("video.cockpit_cabin_hull", hull);
        Sys_SetOptionTemporary("video.cockpit_full_interior", full);
        g_viewRecords[0].type = cameraType;
        CGame::m_transparentDrawNodes[0] = root;
        CGame::m_transparentDrawCount = 1;
        Game_DrawSortedNodes(0);
        capture->Take();
        return Order(capture, door);
    };
    CHECK(cabinOrder(&interior, cockpit, 1, 1, DOOR) == "CIFD");
    CHECK(cabinOrder(&interior, cockpit, 0, 1, DOOR) == "IF");
    CHECK(cabinOrder(&interior, cockpit, 1, 0, DOOR) == "CID");
    CHECK(cabinOrder(&interior, cockpit, 0, 0, DOOR) == "I");
    CHECK(cabinOrder(&interior, chase, 1, 1, DOOR) == "I");   // from outside the car is only what it is
    static SceneNode otherView;
    g_viewNodes[0] = &otherView;                               // a camera that is not this view's own (mirrors, reflections)
    CHECK(cabinOrder(&interior, cockpit, 1, 1, DOOR) == "I");
    g_viewNodes[0] = &camera;

    // Another interior is completed from its own parts, and so is a new stage's at the address of the old one.
    TestMesh second;
    Cabin(second, NEW_DOOR);
    static SceneNode interior2;
    Place(interior2, &body, 0x1014, &second.mesh);
    interior2.pFirstChild = &wheelNode;
    g_carInteriorRoots[0] = &interior2;
    CHECK(cabinOrder(&interior2, cockpit, 0, 1, NEW_DOOR) == "IF");
    interior2.pObject = &cabin.mesh;
    WindshieldGlass_ResetCache();
    CHECK(cabinOrder(&interior2, cockpit, 0, 1, DOOR) == "IF");
    puts("cockpit draw: glass resolved late, dirt and cracks on the pane, window and windscreen depth, closed cabin in order");
    return 0;
}
