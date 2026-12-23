// A replay starts with an undamaged car, a restarted race with clean glass and cold brakes: the real functions
// behind both (game/Race.cpp), one car with one damaged body part. No window, no game data.
#include "port/types.h"
#include "BrakeGlow.h"
#include "CallbackState.h"
#include "Car.h"
#include "CarParts.h"
#include "Mesh.h"
#include "MeshVertex.h"
#include "SceneNode.h"
#include "WindshieldDirt.h"
#include "port/sys.h"
#include "capture_executor.h"
#include <cmath>
#include <cstdio>
#include <cstring>

extern void Race_StartPlayerAndOpponentReplays(int player);
extern void Race_TeardownStage(CallbackStateMachine *machine, int param2, char flag);
extern void Scene_InitFixedMathTables();
extern void Car_DecrementContactTimers(short *list, short count);
extern CarPartSet *g_carPartSets, *g_carPartSetLookup[8];
extern int g_carDamageModelEnabled[8];
extern WindshieldMap g_windshieldMaps[];
extern Car *g_cars[40], *g_carBuffer;
extern int g_carCount;
extern short g_carOrderCount, g_carOrder[48];

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "race fresh start: line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static Car cars[2];
static Car &car = cars[0];
static CarPartSet parts;
static Mesh body;
static MeshVertexF bodyVertices[3];
static DeformVertex pristine[3];
static SceneNode bodyNode, wheels[4];

static void Damage()
{
    for (int i = 0; i < 34; i++) parts.damageValues[i] = parts.damageBiases[i] = 40000 + i;
    for (int i = 0; i < 9; i++) (&parts.damageGrid[0][0])[i] = 30000 + i;
    for (int i = 0; i < 8; i++) parts.partBroken[i] = parts.partDamaged[i] = 1;
    parts.glassCooldown = 3;
    for (int v = 0; v < 3; v++) bodyVertices[v].x = -5;
}
static bool Intact()
{
    for (int i = 0; i < 34; i++) if (parts.damageValues[i] || parts.damageBiases[i]) return false;
    for (int i = 0; i < 9; i++) if ((&parts.damageGrid[0][0])[i]) return false;
    for (int i = 0; i < 8; i++) if (parts.partBroken[i] || parts.partDamaged[i]) return false;
    for (int v = 0; v < 3; v++) if (bodyVertices[v].x != (float)(v + 1)) return false;
    return parts.glassCooldown == 0;
}
static size_t GlowingDiscs(Capture *capture)   // additive quads of six vertices
{
    BrakeGlow_Draw();
    capture->Take();
    size_t n = 0;
    for (const CapturedDraw &d : capture->draws)
        if (d.state.alphaBlend && d.state.destBlend == GFX_BLEND_ONE) n += d.vertices.size() / 6;
    return n;
}

int main()
{
    Capture *capture = Capture::Install();
    Sys_SetOptionTemporary("video.brake_glow", 1);
    g_cars[0] = g_carBuffer = cars;
    g_carCount = g_carOrderCount = 1;
    g_carOrder[0] = 0;
    car.pBodyNode = &bodyNode;
    static FixMatrix place;
    place.right.x = place.up.y = place.forward.z = 65536;
    car.pWorld = car.pBodyMatrix = &place;
    Scene_InitFixedMathTables();
    g_carPartSets = g_carPartSetLookup[0] = &parts;
    g_carDamageModelEnabled[0] = 1;
    parts.count = 1;
    parts.vertexCount[0] = 3;
    parts.geometry.meshes[0] = &body;
    parts.geometry.nodes[0] = &bodyNode;
    parts.geometry.vertices[0] = pristine;
    bodyNode.pObject = &body;
    body.pVertexData = (DWORD *)bodyVertices;
    body.field_0x10 = 3;
    for (int v = 0; v < 3; v++) pristine[v].pos.x = (v + 1) << 16;
    Mesh_UploadVertices(&body);

    // The replay shown after the finish starts from the intact car, not the wreck that crossed the line.
    Damage();
    CHECK(!Intact());
    Race_StartPlayerAndOpponentReplays(0);
    CHECK(Intact());

    // Brakes: heat builds up per physics step, so a paused game (no steps) neither heats nor cools them.
    for (int w = 0; w < 4; w++) {
        for (int i = 0; i < 16; i += 5) wheels[w].worldF[i] = 1;
        car.pWheelNodes[w] = &wheels[w];
    }
    // The size comes from the wheel's own mesh (0.4 across the radius); the three without one borrow it.
    static MeshVertexF tyre[2];
    static Mesh wheel;
    tyre[0].x = -.4f;
    tyre[1].x = .4f;
    wheel.pVertexData = (DWORD *)tyre;
    wheel.field_0x10 = 2;
    wheels[0].pObject = &wheel;
    car.brakeInput = 65536;
    car.brakeBias = 32768;
    car.speed = 98304;
    car.simulationRateHz = 25;
    short order[1] = {0};
    for (int i = 0; i < 100; i++) Car_DecrementContactTimers(order, 1);
    CHECK(GlowingDiscs(capture) == 0);
    for (int i = 0; i < 25; i++) { car.simulationStepsRemaining = 1; Car_DecrementContactTimers(order, 1); }
    CHECK(GlowingDiscs(capture) == 4);
    for (size_t i = 0; i < 24; i += 6) {
        const GfxVertex *quad = &capture->draws[0].vertices[i];
        CHECK(std::fabs(std::fabs(quad[0].z - quad[2].z) - 2 * .55f * .4f) < .001f);
    }
    const DWORD hot = capture->draws[0].vertices[0].diffuse;
    car.brakeInput = 0;
    for (int i = 0; i < 100; i++) Car_DecrementContactTimers(order, 1);
    CHECK(GlowingDiscs(capture) == 4 && capture->draws[0].vertices[0].diffuse == hot);
    // Between races the car table is freed while its order count stays: menus draw through the same pass.
    g_carBuffer = nullptr;
    CHECK(GlowingDiscs(capture) == 0);
    g_carBuffer = cars;

    // Nor is a car past the end of the table drawn, however hot it was.
    cars[1] = car;
    cars[1].brakeInput = 65536;
    order[0] = 1;
    for (int i = 0; i < 25; i++) { cars[1].simulationStepsRemaining = 1; Car_DecrementContactTimers(order, 1); }
    g_carOrder[0] = 1;
    CHECK(GlowingDiscs(capture) == 0);
    g_carCount = 2;
    CHECK(GlowingDiscs(capture) == 4);
    g_carOrder[0] = 0;

    // Restart: clean windscreens and cold discs. Without cars on the grid: putting them back on it needs a stage.
    for (int view = 0; view < 2; view++) memset(g_windshieldMaps[view].dirt, 90, sizeof g_windshieldMaps[view].dirt);
    CallbackStateMachine machine = {};
    g_carOrderCount = 0;
    Race_TeardownStage(&machine, 0, 0);
    g_carOrderCount = 1;
    for (int view = 0; view < 2; view++) CHECK(Windshield_TotalDirt(&g_windshieldMaps[view]) == 0);
    CHECK(GlowingDiscs(capture) == 0);
    puts("race fresh start: replay car intact, restart glass clean and brakes cold");
    return 0;
}
