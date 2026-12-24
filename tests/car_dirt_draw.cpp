// Dirt on a car, through the game's own functions with a made-up car: the wipers' own blades clean the glass they
// pass over and nothing else, and road dirt is drawn on the car's paint only. No window, no game data.
#include "port/types.h"
#include "CameraRecord.h"
#include "Car.h"
#include "CarBodyDirt.h"
#include "CarInfo.h"
#include "CarInterior.h"
#include "CarParts.h"
#include "Game.h"
#include "Graphics.h"
#include "Mesh.h"
#include "SceneNode.h"
#include "StageBlock.h"
#include "StageWeather.h"
#include "Texture.h"
#include "WindshieldDirt.h"
#include "port/sys.h"
#include "capture_executor.h"
#include "test_mesh.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

extern int WindshieldGlass_SetupCar(int car);
extern void WindshieldGlass_ResetCache();
extern void Windshield_ResetAll();
extern void Windshield_UpdateView(int view, int slot);
extern void Windshield_DrawCrackPane(int view);
extern int Windshield_GetBladeSource(int view);
extern void CarInterior_AnimateWipers(int index);
extern void Game_DrawViewMaskNode(SceneNode *node, int bit);
extern WindshieldMap g_windshieldMaps[];
extern CarPartSet *g_carPartSets, *g_carPartSetLookup[8];
extern CarInfoDirectory *g_carInfoBuffers[8];
extern CameraRecord g_viewRecords[4];
extern Car *g_cars[40], *g_carBuffer;
extern int g_carCount;
void Scene_InitFixedMathTables(void);

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "car dirt: line %d: %s\n", __LINE__, #x); return 1; } } while (0)

enum { PAINT = 1, GLASS, UNLISTED, LISTED, CRACKED, BROKEN, TEXTURES };
static Texture textures[TEXTURES];
static Capture *capture;

// The windscreen rises from (1.2, 0.2) to (0.6, 0.6) and is 1.2 wide. On its surface: `across` along z, `down` from the
// upper edge along the slope, in the car's own units.
static const Point kLow = {1.2f, .2f, .6f}, kHigh = {.6f, .6f, .6f};
static const float kSlope = std::sqrt(.6f * .6f + .4f * .4f), kWidth = 1.2f;
struct OnGlass { float across, down; };

struct Blade {
    SceneNode node = {};
    TestMesh mesh;
    FixAngles rest = {};
    short most = 0;
    float across, down;                // its pivot
    float inner, outer;                // the rubber, from the pivot
    float from = 1e9f, to = -1e9f;     // directions it has pointed in, radians

    float side;                        // which way it lies when parked: 1 or -1 along z

    void Make(SceneNode *interior, float a, float d, short maximum, float s)
    {
        across = a; down = d; most = maximum; side = s;
        from = 1e9f; to = -1e9f;
        mesh = TestMesh();
        // An arm along the node's forward axis, which lies across the glass at rest. The rubber is its outer half.
        const float length = .45f;
        mesh.Quad({-.004f, 0, 0}, {.004f, 0, 0}, {.004f, 0, length}, {-.004f, 0, length}, GLASS);
        mesh.Finish();
        inner = length * kBladeRubberStart; outer = length;
        Place(node, interior, 0x16, &mesh.mesh);
        const float sx = (kLow.x - kHigh.x) / kSlope, sy = (kLow.y - kHigh.y) / kSlope;   // down the glass
        for (FixMatrix *m : {&node.local, &node.current}) {
            m->right.x = (int)(sx * side * 65536); m->right.y = (int)(sy * side * 65536);
            m->forward.z = (int)(side * 65536);
            m->up.x = (int)(-sy * 65536); m->up.y = (int)(sx * 65536);                    // straight out of the glass
            m->position.x = (int)((kHigh.x + sx * down) * 65536);
            m->position.y = (int)((kHigh.y + sy * down) * 65536);
            m->position.z = (int)((a - kWidth / 2) * 65536);
        }
    }
    void Look()   // where the arm points now, from the node the game turned
    {
        const FixMatrix &m = node.current;
        const float x = m.forward.x / 65536.f, y = m.forward.y / 65536.f, z = m.forward.z / 65536.f;
        const float sx = (kLow.x - kHigh.x) / kSlope, sy = (kLow.y - kHigh.y) / kSlope;
        const float a = std::atan2(-(x * sx + y * sy), z * side);   // 0 where it parks, positive up the glass
        from = std::fmin(from, a); to = std::fmax(to, a);
    }
    enum Judged { CROSSED, NEAR, MISSED };
    Judged Passed(OnGlass p) const
    {
        const float da = p.across - across, du = down - p.down, r = std::hypot(da, du), a = std::atan2(du, da * side);
        const float edge = .03f, turn = .05f;   // a map cell is .0125 by .011; the rubber is .05 radians wide to each side
        if (r > inner + edge && r < outer - edge && a > from && a < to) return CROSSED;
        if (r < inner - edge || r > outer + edge || a < from - turn - edge / inner || a > to + turn + edge / inner) return MISSED;
        return NEAR;
    }
};

static int Wipers(SceneNode &interior)
{
    static ViewWeatherState weather[2];   // dry: the blades start because the glass is dirty, and nothing smears
    g_viewWeather = weather;
    static Blade blades[2];
    CarInteriorProfilePointers &profile = g_carInteriorProfilePointers[0];
    profile.firstWiperRotation = &blades[0].rest;  profile.firstWiperMaxAngle = &blades[0].most;
    profile.secondWiperRotation = &blades[1].rest; profile.secondWiperMaxAngle = &blades[1].most;
    WindshieldMap &map = g_windshieldMaps[0];

    for (int reversed = 0; reversed < 2; reversed++) {
        // The two layouts of the game's cars: parked towards one side or the other, both sweep up the glass.
        g_carWiperDirectionReversed[0] = reversed;
        const float side = reversed ? 1.f : -1.f, middle = kWidth / 2;
        blades[0].Make(&interior, middle - side * .45f, .68f, 1100, side);
        blades[1].Make(&interior, middle + side * .10f, .66f, 700, side);
        for (int b = 0; b < 2; b++) g_carInteriorNodeRows[0].wiperNodes[b] = &blades[b].node;
        Windshield_ResetAll();
        memset(map.dirt, 160, sizeof map.dirt);
        g_carWiperStates[0] = {};
        g_carWiperStates[0].sweepingForward = 1;
        int frames = 0;
        for (bool out = false; frames < 200; frames++) {   // out and back once
            CarInterior_AnimateWipers(0);
            if (reversed) g_carWiperStates[0].step = 160;   // a fast stroke in slow frames: 14 degrees at a time, still no stripes
            for (Blade &b : blades) b.Look();
            Windshield_UpdateView(0, 0);
            out |= !g_carWiperStates[0].sweepingForward;
            if (out && g_carWiperStates[0].angle == 0) break;
        }
        CHECK(frames > 10 && frames < 200);
        CHECK(Windshield_GetBladeSource(0) == 2);
        int crossed = 0, dirty = 0, missed = 0, wiped = 0;
        for (int y = 1; y < WINDSHIELD_MAP_H - 1; y++)
            for (int x = 1; x < WINDSHIELD_MAP_W - 1; x++) {
                const OnGlass p = {(x + .5f) / WINDSHIELD_MAP_W * kWidth, (y + .5f) / WINDSHIELD_MAP_H * kSlope};
                const Blade::Judged a = blades[0].Passed(p), b = blades[1].Passed(p);
                const int left = map.dirt[y * WINDSHIELD_MAP_W + x];
                if (a == Blade::CROSSED || b == Blade::CROSSED) { crossed++; dirty += left > 25; }
                else if (a == Blade::MISSED && b == Blade::MISSED) { missed++; wiped += left < 160 - 20; }   // the glass also clears by itself, slowly
            }
        printf("wipers%s: %d of %d cells the blades crossed are still dirty, %d of %d others were wiped\n",
               reversed ? ", reversed" : "", dirty, crossed, wiped, missed);
        CHECK(crossed > 500 && missed > 1500);
        CHECK(dirty == 0 && wiped == 0);
    }
    g_carWiperDirectionReversed[0] = 0;

    // Switched off in mid-stroke, the blades go on to their rest and the glass keeps its dirt.
    Sys_SetOptionTemporary("video.windscreen_wipers", 0);
    g_carWiperStates[0] = {};
    g_carWiperStates[0].mode = 2;
    g_carWiperStates[0].angle = 500;
    g_carWiperStates[0].step = 50;
    memset(map.dirt, 160, sizeof map.dirt);
    for (int i = 0; i < 15; i++) { CarInterior_AnimateWipers(0); Windshield_UpdateView(0, 0); }
    CHECK(g_carWiperStates[0].mode == 0);
    for (int i = 0; i < WINDSHIELD_MAP_W * WINDSHIELD_MAP_H; i++) CHECK(map.dirt[i] >= 158);
    Sys_SetOptionTemporary("video.windscreen_wipers", 1);
    return 0;
}

// The dirt film by the state of the glass: whole, cracked (half as strong if the player wants the cracks to show), broken.
static int Film(CarPartSet &parts)
{
    static WindshieldMap &map = g_windshieldMaps[0];
    Sys_SetOptionTemporary("video.windscreen_wipers", 0);
    auto film = [&](bool damaged, bool broken) -> long {   // all its opacity together; -1: not drawn
        parts.partDamaged[0] = damaged; parts.partBroken[0] = broken;
        memset(map.dirt, 160, sizeof map.dirt);
        long sum = -1;
        for (int i = 0; i < 6; i++) { Windshield_UpdateView(0, 0); Windshield_DrawCrackPane(0); capture->Take(); }
        for (const CapturedDraw &d : capture->draws) {
            GfxTexture *t = d.state.stages[0].texture;
            GfxLockedRect r;
            if (!t || t->width < WINDSHIELD_MAP_W || !Gfx_LockTexture(t, 0, 0, &r)) continue;
            sum = 0;
            for (int y = 0; y < t->height; y++) for (int x = 0; x < t->width; x++) sum += ((BYTE *)r.pixels)[y * r.pitch + x * 4 + 3];
            Gfx_UnlockTexture(t, 0, 0);
        }
        return sum;
    };
    for (int fine = 0; fine < 2; fine++) {
        Sys_SetOptionTemporary("video.windshield_dirt_fine", fine);
        Sys_SetOptionTemporary("video.windshield_dirt_fade_cracked", 0);
        const long whole = film(false, false), cracked = film(true, false);
        CHECK(whole > 100000 && std::labs(cracked - whole) < whole / 20);
        Sys_SetOptionTemporary("video.windshield_dirt_fade_cracked", 1);
        CHECK(std::labs(film(true, false) * 2 - whole) < whole / 10);
        CHECK(std::labs(film(false, false) - whole) < whole / 20);
        CHECK(film(false, true) == -1);                 // through the holes there is nothing to be dirty
    }
    parts.partDamaged[0] = parts.partBroken[0] = 0;
    Sys_SetOptionTemporary("video.windscreen_wipers", 1);
    return 0;
}

static const CapturedDraw *With(int texture)
{
    for (const CapturedDraw &d : capture->draws)
        if (d.state.stages[0].texture == textures[texture].pSurface) return &d;
    return nullptr;
}

static int Paint(SceneNode &body, SceneNode &otherBody)
{
    static SceneNode panel, otherPanel, tree;
    TestMesh mesh;
    for (int t : {PAINT, GLASS, UNLISTED, LISTED}) mesh.Triangle({0, 0, 0}, {1, 0, 0}, {0, 1, 0}, t);
    mesh.Finish();
    Place(panel, &body, 0x10, &mesh.mesh);
    Place(otherPanel, &otherBody, 0x10, &mesh.mesh);
    Place(tree, nullptr, 0x10, &mesh.mesh);
    g_viewRecords[0].type = 4;
    auto draw = [&](SceneNode *node) { Game_DrawViewMaskNode(node, 0); capture->Take(); };

    CarBodyDirt::Reset();
    CarBodyDirt::cars[0] = {.6f, .4f, .3f, .2f};
    draw(&panel);
    CHECK(capture->draws.size() == 4);
    for (int t : {PAINT, LISTED}) {   // the car's own paint, and a mod's that the player named in video.body_dirt_extra
        const CapturedDraw *d = With(t);
        CHECK(d && d->state.bodyDirt[0] == .6f && d->state.bodyDirt[1] == .4f && d->state.bodyDirt[2] == .3f && d->state.bodyDirt[3] == .2f);
    }
    for (int t : {GLASS, UNLISTED}) CHECK(With(t) && With(t)->state.bodyDirt[0] == 0);
    draw(&otherPanel);                                   // another car has its own dirt: none
    CHECK(capture->draws.size() == 4);
    for (const CapturedDraw &d : capture->draws) CHECK(d.state.bodyDirt[0] == 0);
    draw(&panel);                                        // and what is not a car has none, right after a dirty one
    draw(&tree);
    CHECK(capture->draws.size() == 4);
    for (const CapturedDraw &d : capture->draws) CHECK(d.state.bodyDirt[0] == 0);
    Sys_SetOptionTemporary("video.body_dirt", 0);
    draw(&panel);
    CHECK(With(PAINT) && With(PAINT)->state.bodyDirt[0] == 0);
    return 0;
}

int main()
{
    namespace fs = std::filesystem;
    const fs::path back = fs::current_path(), dir = fs::temp_directory_path() / ("cmr-car-dirt-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(dir);
    fs::current_path(dir);
    std::ofstream("opencmr2.ini", std::ios::binary) << "[video]\n";
    Sys_SetOption("video.body_dirt_extra", 22);   // the list a player writes by hand; as a number it names the paint "22"

    capture = Capture::Install();
    Scene_InitFixedMathTables();
    const char *names[TEXTURES] = {"", "textures\\ASIDBODF.BMP", "asidglas.bmp", "subaru_22b.png", "mods/22.png", "", ""};
    for (int i = 0; i < TEXTURES; i++) {
        textures[i].textureId = (USHORT)i;
        textures[i].pSurface = Gfx_CreateTexture(4, 4, GFX_FORMAT_BGRA8, 1, 0);
        snprintf(textures[i].name, sizeof textures[i].name, "%s", names[i]);
        GraphicsTestAccess::Textures()[i] = &textures[i];
    }
    static Car cars[2];
    static CarPartSet parts;
    static SceneNode bodies[2], windscreen, interior;
    g_carBuffer = cars;
    g_carCount = 2;
    for (int i = 0; i < 2; i++) { g_cars[i] = &cars[i]; Place(bodies[i], nullptr, 0, nullptr); cars[i].pBodyNode = &bodies[i]; }

    const Point low = kLow, high = kHigh, lowR = {kLow.x, kLow.y, -kLow.z}, highR = {kHigh.x, kHigh.y, -kHigh.z};
    TestMesh exterior;
    exterior.Quad(low, lowR, highR, high, GLASS, 0x8400);   // seen from outside
    exterior.Quad(low, high, highR, lowR, GLASS, 0x400);    // and by the driver
    exterior.Finish();
    for (MeshTriangle &t : exterior.triangles) if (t.flags & 0x400) { t.textures[3] = CRACKED; t.textures[5] = BROKEN; }
    Place(windscreen, &bodies[0], 7, &exterior.mesh);
    g_carPartSets = g_carPartSetLookup[0] = &parts;
    parts.count = 1;
    parts.geometry.nodes[0] = &windscreen;
    parts.geometry.meshes[0] = &exterior.mesh;
    static struct { CarInfoDirectory directory; CarGlassProfile glass; } cin;
    const Point corners[6] = {low, high, {-.2f, .6f, .55f}, {-1.2f, .6f, .5f}, {-1.5f, .2f, .6f}, {.9f, .2f, .65f}};
    for (int i = 0; i < 6; i++) {
        cin.glass.windowVertices[i].x = (int)(corners[i].x * 65536);
        cin.glass.windowVertices[i].y = (int)(corners[i].y * 65536);
        cin.glass.windowVertices[i].z = (int)(corners[i].z * 65536);
    }
    cin.directory.sectionOffsets[CAR_INFO_GLASS] = (int)((BYTE *)&cin.glass - (BYTE *)&cin.directory);
    g_carInfoBuffers[0] = &cin.directory;
    Place(interior, &bodies[0], 0x1014, nullptr);
    static SceneNode wiper;   // tells the setup which window the driver looks through
    Place(wiper, &interior, 0x16, nullptr);
    wiper.local.position.x = (int)(1.15f * 65536);
    wiper.local.position.y = (int)(.23f * 65536);
    g_carInteriorRoots[0] = &interior;
    g_carInteriorNodeRows[0].wiperNodes[0] = &wiper;
    // This made-up cockpit has no glass of its own, as the Subaru's: the window is only kept with this option on.
    Sys_SetOptionTemporary("video.windshield_crack_overlay", 1);
    WindshieldGlass_ResetCache();
    CHECK(WindshieldGlass_SetupCar(0) == 0);

    const int failed = Wipers(interior) || Film(parts) || Paint(bodies[0], bodies[1]);
    fs::current_path(back);
    std::error_code ignored;
    fs::remove_all(dir, ignored);
    if (!failed) puts("car dirt: the blades clean what they cross, dirt lies on the paint");
    return failed;
}
