// The colour grade of a race follows its weather and light, and stays in the race: the game's own calls for a race view
// (StageObject_DrawProjectedViewIcon, RallyData_DrawViewEndFrameOverlay) run with made-up weather, and the grade each
// recorded world carries is read back (capture_executor.h). What a renderer does with it: race_light_render.cpp.
#include "port/types.h"
#include "CallbackState.h"
#include "Car.h"
#include "FixedPoint.h"
#include "Game.h"
#include "Graphics.h"
#include "SceneNode.h"
#include "StageWeather.h"
#include "platform/testing.h"
#include "port/sys.h"
#include "capture_executor.h"
#include "test_mesh.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern Graphics *g_pGraphics;
extern SceneNode *g_viewNodes[3];
extern SceneNode *g_stageSkyNode;
extern FixVector g_lightMeshReferencePoint;
void Scene_InitFixedMathTables(void);
void StageObject_DrawProjectedViewIcon(int *rect, int view);
void RallyData_DrawViewEndFrameOverlay(CallbackStateMachine *key, int view);

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "race grade: line %d: %s\n", __LINE__, #x); return 1; } } while (0)

struct Grade { int temperature, tint, saturation, contrast; };
static Grade Of(const int *g) { return { g[0], g[1], g[2], g[3] }; }
static int Far(Grade a, Grade b)
{
    return std::abs(a.temperature - b.temperature) + std::abs(a.tint - b.tint) + std::abs(a.saturation - b.saturation) + std::abs(a.contrast - b.contrast);
}

static Capture *capture;
static ViewWeatherState weather[2];
static DWORD now = 1000;
static DWORD Ticks() { return now; }
static double Precise() { return now; }

static bool raced;   // the last view was recorded as a race's world, once
static Grade Frame()   // one frame of the first view
{
    static CallbackStateRecord records[2];
    static CallbackStateMachine machine;
    records[0].bits.state = records[1].bits.state = 8;   // driving
    machine.count = 2;                                   // the frame is shown after the last view: not here
    machine.records = records;
    now += 40;
    StageObject_DrawProjectedViewIcon(nullptr, 0);
    RallyData_DrawViewEndFrameOverlay(&machine, 0);
    capture->Take();
    raced = capture->worlds.size() == 1 && capture->worlds[0].raceWorld;
    return capture->worlds.empty() ? Grade{-1, -1, -1, -1} : Of(capture->worlds[0].grade);
}
static Grade Settled() { Grade g = {}; for (int i = 0; i < 250; i++) g = Frame(); return g; }

static void Light(float height, float red, float blue)   // how high the sun stands (sine) and the colour of its light
{
    g_lightMeshReferencePoint.x = 0;
    g_lightMeshReferencePoint.y = (int)(height * 65536);
    g_lightMeshReferencePoint.z = (int)(std::sqrt(1 - height * height) * 65536);
    g_stageLighting.primary.lightColour.x = g_stageLighting.secondary.lightColour.x = (int)(red * 65536);
    g_stageLighting.primary.lightColour.z = g_stageLighting.secondary.lightColour.z = (int)(blue * 65536);
}

int main()
{
    capture = Capture::Install();
    Scene_InitFixedMathTables();
    const PlatformTestClock clock = {Ticks, nullptr, 0, Precise};
    Platform_SetTestClock(&clock);
    static SceneNode camera, sky;
    static Car car;
    Place(camera, nullptr, 0, nullptr);
    Place(sky, nullptr, 0, nullptr);
    g_viewNodes[0] = &camera;
    g_stageSkyNode = &sky;
    g_carBuffer = g_cars[0] = &car;
    g_viewWeather = weather;
    g_pGraphics->resX = 640;
    g_pGraphics->resY = 480;

    Sys_SetOptionTemporary("video.color_grading", 1);
    Sys_SetOptionTemporary("video.grade_amount", 100);
    Light(.7f, 1, 1);
    const Grade day = Settled(), menu = Of(capture->grade);
    CHECK(raced);
    CHECK(day.temperature > 0 && day.saturation > 100 && day.contrast > 100);
    CHECK(Far(day, menu) > 5 && Far(Settled(), day) == 0);   // the menus have a milder one, and get it back after every race view

    Light(.15f, 1, .4f);
    const Grade evening = Settled();
    CHECK(evening.temperature > day.temperature + 5);
    CHECK(Far(Of(capture->grade), menu) == 0);
    Light(.7f, 1, 1);
    for (int kind : {1, 2}) {   // rain, snow: cool and dull, and not at once
        CHECK(Far(Settled(), day) == 0);
        weather[0].kind = kind;
        const Grade first = Frame();
        CHECK(Far(first, day) > 0 && Far(first, day) < 15);
        const Grade wet = Settled();
        CHECK(wet.temperature < 0 && wet.saturation < 100 && wet.contrast > day.contrast);
        CHECK(Far(Of(capture->grade), menu) == 0);
        weather[0].kind = 0;
        weather[1].kind = kind;   // the second player's weather is not this view's
    }
    CHECK(Far(Settled(), day) == 0);
    Sys_SetOptionTemporary("video.grade_amount", 50);
    CHECK(std::abs(Settled().temperature * 2 - day.temperature) <= 1);
    Sys_SetOptionTemporary("video.color_grading", 0);
    CHECK(Far(Settled(), {0, 0, 100, 100}) == 0);

    Platform_SetTestClock(nullptr);
    puts("race grade: day, evening, rain and snow reach the race's world, and only that");
    return 0;
}
