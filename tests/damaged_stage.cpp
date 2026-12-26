// The data files of a stage (collision mesh, route, computer cars, shadows, cameras ...) whose counts and indices
// lie. Without an argument: the checks themselves and the files a stage can do without. With one: the game's own
// loader of a file it cannot do without, which has to end the game with a message.
#include "damaged_file.h"
#include <algorithm>
#include "AIReferenceRoute.h"
#include "FixedPoint.h"
#include "GameInfo.h"
#include "LightZone.h"
#include "Mesh.h"
#include "RallyData.h"
#include "RallyRoute.h"
#include "RallyRouteNode.h"
#include "Sector.h"
#include "StageFiles.h"
#include "StageTimeProfile.h"
#include "TrackCollisionData.h"

extern BYTE *GameMenu_GetChampionshipTransitionState();
extern void GameInfo_SetConfiguredGameMode(BYTE);
extern void GameInfo_SetConfiguredDifficulty(BYTE);
extern void RallyData_SetStageSelectionAndRefreshFlags(BYTE);
extern void Race_LoadHPCData();
extern void Race_LoadCoDriverCallData();
extern void Race_LoadStageLightPlacement();
extern void RallyData_LoadSelectedRouteNodes();
extern void StageTiming_LoadCspData();
extern void StageTiming_LoadSelectedTimeProfile();
extern void TrackCollision_LoadFinishRecords();
extern BYTE *AI_LoadStageRouteTables();
extern int StageObject_SelectNonemptyRecordList(int *);
extern void StageObject_LookupKeyedValuePair(int, int, int, int *, int *);
extern int Track_FindTriangle(FixVector *, short *, int);
extern void Scene_LoadLighting(int *);
extern void Scene_InitLighting(int *, int *);
extern int *g_triangleVertexHeights;
extern BYTE *StageLights_BlendTimeOfDayPreset(unsigned short, int, BYTE **);
extern int g_unk0x005918c8;
extern struct LightZone *g_sceneLightZones;
extern int g_stageLightHasMatrix;
extern unsigned int *g_loadedCoDriverCalls;
extern StageTimeProfile *g_stageTimeProfile;
extern void Mesh_BuildParts(Mesh *);
struct StageFile;
extern StageFile *StageTiming_GetStageFile3();

static std::string Text(const char *fault) { return fault != NULL ? fault : ""; }

// One quadtree cell with its sixteen children, each listing the one triangle.
enum { kLevel1 = 20 + 8, kVertices = kLevel1 + 16 * 8 + 4, kTriangles = kVertices + 3 * 12 + 4, kIndices = kTriangles + 8 + 4, kGrid = kIndices + 2 };
static Bytes Collision()
{
    Bytes b(kGrid + 4, 0);
    Set16(b, 8, 1); Set16(b, 10, 16);
    Set16(b, 20, 0xffff);
    for (int i = 0; i < 16; i++) Set16(b, kLevel1 + i * 8, 1);
    Set16(b, kVertices - 4, 3);
    Set32(b, kVertices + 12 + 8, 0xf000);
    Set32(b, kVertices + 24, 0xf000);
    Set16(b, kTriangles - 4, 1);
    for (int v = 0; v < 3; v++) Set16(b, kTriangles + v * 2, (unsigned)v);
    Set32(b, kIndices - 4, 1);
    Set16(b, kGrid, 1); Set16(b, kGrid + 2, 1);
    return b;
}

// One route, input descriptor, reference route and network (two inputs, one output).
enum { kRoute = 28, kDescriptor = kRoute + 0x88 + 4, kPoint = kDescriptor + 0x14 + 4, kNetwork = kPoint + 0x10 + 4, kWeights = kNetwork + 0x20,
       kNodes = kWeights + 3 * 4 + 0x100, kReference = kNodes + 370 * 0x10, kAIEnd = kReference + 0x1720 };
static Bytes AI()
{
    Bytes b(kAIEnd, 0);
    for (int i = 0; i < 6; i++) Set32(b, i * 4, 1);
    b[24] = b[kDescriptor - 4] = b[kPoint - 4] = b[kNetwork - 4] = 1;
    b[kRoute + 4] = 5; b[kRoute + 6] = 1; b[kRoute + 7] = 1;    // key, descriptor, reference route
    Set32(b, kRoute + 0x84, 1);
    b[kDescriptor] = 1; b[kDescriptor + 1] = 1;                 // output 1 of network 1
    b[kNetwork + 1] = 20; b[kNetwork + 2] = 6;
    Set32(b, kNetwork + 8, 2);
    b[kNetwork + 0xc] = 2; b[kNetwork + 0xd] = 1;
    for (int n = 0; n < 370; n++) Set32(b, kNodes + n * 0x10 + 4, n == 7 ? 6 : 5);
    return b;
}

// One zone with one item and a triangle.
enum { kZone = 50, kItem = kZone + 0x14, kHeader = kItem + 0x30, kShadowVertices = kHeader + 0x14, kShadowTriangle = kShadowVertices + 3 * 0x30, kShadowEnd = kShadowTriangle + 0x4c + 3 * 4 };
static Bytes Shadow()
{
    Bytes b(kShadowEnd, 0);
    Set16(b, 48, 1);
    Set16(b, kZone + 2, 1);
    Set32(b, kItem + 0x28, 3);
    Set32(b, kHeader, 1); Set32(b, kHeader + 4, 3);
    for (int v = 0; v < 3; v++) Set16(b, kShadowTriangle + 0x40 + v * 2, (unsigned)v);
    return b;
}

static Bytes Route(int nodes, int call = 0xff)
{
    Bytes b((size_t)nodes * sizeof(RallyRouteNode), 0);
    for (int i = 0; i < nodes; i++) b[(size_t)i * sizeof(RallyRouteNode) + 0x19] = (unsigned char)(i == 1 ? call : 0xff);
    return b;
}

typedef const char *(*Check)(const Bytes &);
static const char *CollisionFault(const Bytes &b) { return StageFile_FindCollisionFault(b.data(), b.size()); }
static const char *AIFault(const Bytes &b) { return StageFile_FindAIFault(b.data(), b.size(), 100); }
static const char *ShadowFault(const Bytes &b) { return StageFile_FindShadowFault(b.data(), b.size()); }

// Intact passes, every shorter one does not, and any bytes changed get an answer without leaving the file.
static void Everywhere(Check check, const Bytes &good)
{
    REQUIRE(Text(check(good)) == "");
    for (size_t n = 0; n < good.size(); n++) REQUIRE(check(Bytes(good.begin(), good.begin() + (long)n)) != NULL);
    uint32_t random = 3;
    for (int i = 0; i < 20000; i++) {
        Bytes bad = good;
        for (int k = 0; k <= i % 3; k++) {
            random = random * 1664525 + 1013904223;
            const size_t range = i % 2 ? bad.size() : (bad.size() < 400 ? bad.size() : 400);
            bad[(random >> 8) % range] = (unsigned char)(random >> 3);
        }
        check(bad);
    }
}
static std::string With(Check check, const Bytes &good, size_t at, uint32_t value, int bytes = 4)
{
    Bytes bad = good;
    if (bytes == 1) bad[at] = (unsigned char)value;
    else if (bytes == 2) Set16(bad, at, value);
    else Set32(bad, at, value);
    return Text(check(bad));
}

static void Checks()
{
    const Bytes hpc = Collision(), ai = AI(), shadow = Shadow();
    Everywhere(CollisionFault, hpc);
    auto collision = [&](size_t at, uint32_t v, int n = 4) { return With(CollisionFault, hpc, at, v, n); };
    REQUIRE(collision(8, 0xffff, 2) == "quadtree" && collision(24, 1) == "quadtree" && collision(24, 0xffffffffu) == "quadtree");
    REQUIRE(collision(kLevel1, 2, 2) == "quadtree" && collision(kLevel1 + 4, 1) == "quadtree" && collision(kLevel1 + 4, 0x80000000u) == "quadtree");
    REQUIRE(collision(kLevel1, 0xffff, 2) == "quadtree");       // children in a level without nodes
    REQUIRE(collision(kTriangles + 4, 3, 2) == "vertex numbers" && collision(kIndices, 1, 2) == "triangle list" && collision(kIndices, 0xffff, 2) == "triangle list");
    REQUIRE(collision(kIndices - 4, 0x80000000u) == "triangle list" && collision(kGrid, 2, 2) == "grid" && collision(kGrid + 2, 0x7fff, 2) == "grid");

    Everywhere(AIFault, ai);
    auto cars = [&](size_t at, uint32_t v, int n = 4) { return With(AIFault, ai, at, v, n); };
    REQUIRE(cars(0, 2) == "routes" && cars(20, 0xffffffffu) == "routes" && cars(24, 6, 1) == "routes" && cars(24, 0x80, 1) == "routes");
    REQUIRE(cars(kRoute + 0x84, 17) == "routes" && cars(kRoute + 0x84, 0xffffffffu) == "routes");
    REQUIRE(cars(kRoute + 6, 2, 1) == "routes" && cars(kRoute + 7, 0, 1) == "routes" && cars(kRoute + 7, 0x90, 1) == "routes");
    REQUIRE(cars(kDescriptor - 4, 40, 1) == "descriptors" && cars(kDescriptor + 1, 2, 1) == "descriptors" && cars(kDescriptor, 12, 1) == "descriptors" && cars(kDescriptor, 0xff, 1) == "descriptors");
    REQUIRE(cars(kPoint - 4, 9, 1) == "reference routes" && cars(kNetwork - 4, 10, 1) == "networks");
    REQUIRE(cars(kNetwork + 8, 5) == "networks" && cars(kNetwork + 8, 0) == "networks" && cars(kNetwork + 0xc, 8, 1) == "networks" && cars(kNetwork + 0xd, 12, 1) == "networks");
    REQUIRE(cars(kNetwork + 1, 5, 1) == "networks" && cars(kNetwork + 1, 21, 1) == "networks" && cars(kNetwork + 0xd, 11, 1) == "size");
    REQUIRE(StageFile_FindAIFault(ai.data(), ai.size(), 370) == NULL && StageFile_FindAIFault(ai.data(), ai.size(), 371) != NULL);

    Everywhere(ShadowFault, shadow);
    auto baked = [&](size_t at, uint32_t v, int n = 4) { return With(ShadowFault, shadow, at, v, n); };
    REQUIRE(baked(48, 0xffff, 2) == "size" && baked(kZone + 2, 0xffff, 2) == "size" && baked(kHeader, 0x7fffffff) == "size" && baked(kHeader + 4, 0x7fffffff) == "size");
    REQUIRE(baked(kHeader, 0x80000000u) == "meshes" && baked(kItem + 0x28, 4) == "items" && baked(kItem + 0x28, 0xffffffffu) == "items");
    REQUIRE(baked(kShadowTriangle + 4, 1) == "triangles" && baked(kShadowTriangle + 4, 0xffffffffu) == "triangles" && baked(kShadowTriangle + 0x44, 3, 2) == "triangles");

    const Bytes calls(12, 0);
    const Bytes route = Route(3, 2);
    REQUIRE(StageFile_FindCallFault(route.data(), 3, calls.data(), 12) == NULL && StageFile_FindCallFault(route.data(), 3, calls.data(), 11) != NULL);
    REQUIRE(StageFile_FindCallFault(route.data(), 3, NULL, SIZE_MAX) != NULL && StageFile_FindCallFault(route.data(), 1, NULL, 0) == NULL);
}

typedef std::vector<std::pair<std::string, Bytes>> Stage;
static Stage Good()
{
    Bytes fin(0x30 * 2, 0), cameras(4 + 2 * 0x6c, 0);
    Set32(fin, 0x28, 1);
    Set32(cameras, 0, 2);
    return { { ".hpc", Collision() }, { ".cat", Route(3, 2) }, { ".cod", Bytes(12, 0) }, { ".csp", Bytes(80, 0) }, { "fin.dat", fin }, { ".bsp", Bytes(48, 0) },
             { ".tsc", cameras }, { ".tre", Shadow() }, { ".tm0", Bytes(1360, 10) }, { ".tm1", Bytes(1360, 11) }, { ".tm2", Bytes(1360, 12) },
             { ".ai0", AI() }, { ".ai1", AI() }, { ".ai2", AI() } };
}
static Bytes &File(Stage &stage, const std::string &name)
{
    for (auto &file : stage) if (file.first == name) return file.second;
    REQUIRE(false);
    return stage[0].second;
}

// Makes the archive the race's stage file, and the members' names those of a stage without a name.
static GenericFile &Use(DamagedFiles &files, const Stage &stage)
{
    static Sector sectors[2];
    sectors[1].x = 0x1000000;
    g_sectors[0] = &sectors[0];
    g_sectors[1] = &sectors[1];
    g_sectorCount = 2;
    *GameMenu_GetChampionshipTransitionState() = 0;
    GenericFile &file = *(GenericFile *)StageTiming_GetStageFile3();
    file = files.Archive(ArchiveOf(stage));
    REQUIRE(file.didFileLoad);
    return file;
}
static void *Member(GenericFile &file, const char *name)
{
    std::string path = name;
    return CGenericFileLoader::FindFile(&file, &path[0], NULL, NULL, 0);
}
static void Mode(int mode, int difficulty)
{
    GameInfo_SetConfiguredGameMode((BYTE)mode);
    GameInfo_SetConfiguredDifficulty((BYTE)difficulty);
    RallyData_SetStageSelectionAndRefreshFlags(0);
}

static void Loaders(DamagedFiles &files)
{
    // The intact stage loads through every loader, and each finds what is in the file.
    GenericFile &file = Use(files, Good());
    Race_LoadHPCData();
    FixVector point = { 0x1000, 0, 0x1000 };
    short triangle = -1;
    REQUIRE(Track_FindTriangle(&point, &triangle, 0) == 1 && triangle == 0);
    RallyData_LoadSelectedRouteNodes();
    REQUIRE(g_routeNodes != NULL && g_routeNodeCount == 3 && g_unk0x00538a88 == 3);
    Race_LoadCoDriverCallData();
    REQUIRE(g_loadedCoDriverCalls == Member(file, ".cod"));
    StageTiming_LoadCspData();
    TrackCollision_LoadFinishRecords();
    Race_LoadStageLightPlacement();
    REQUIRE(g_stageLightHasMatrix == 1);
    REQUIRE(StageObject_SelectNonemptyRecordList((int *)Member(file, ".tsc")) == 1 && g_unk0x005918c8 == 2);

    // The profile of the difficulty goes over the first one.
    Mode(0, 2);
    StageTiming_LoadSelectedTimeProfile();
    REQUIRE((void *)g_stageTimeProfile == Member(file, ".tm0") && g_stageTimeProfile->drivers[15].baseValue == 12);

    // The computer cars' data; a node without an entry in the route gets the first ones, not what the caller held.
    Use(files, Good());
    Mode(5, 1);
    extern BYTE *g_unk0x00541f8c;
    g_unk0x00541f8c = NULL;
    AI_LoadStageRouteTables();
    int first = 99, second = 99;
    StageObject_LookupKeyedValuePair(0, 1, 6, &first, &second);
    REQUIRE(first == 1 && second == 1);
    first = second = 0x7fffffff;
    StageObject_LookupKeyedValuePair(0, 1, 7, &first, &second);
    REQUIRE(first == 1 && second == 1);

    // Files a stage can do without: left out.
    Stage stage = Good();
    Set32(File(stage, ".tsc"), 0, 0x7fffffff);
    std::swap(stage.back(), *std::find_if(stage.begin(), stage.end(), [](auto &f) { return f.first == ".tsc"; }));
    GenericFile &bad = Use(files, stage);
    REQUIRE(StageObject_SelectNonemptyRecordList((int *)Member(bad, ".tsc")) == 0 && g_unk0x005918c8 == 0);
    Use(files, { { ".bsp", Bytes() } });
    Race_LoadStageLightPlacement();
    REQUIRE(g_stageLightHasMatrix == 0);
    stage = Good();
    Set32(File(stage, ".tre"), kShadowTriangle + 4, 0x7fffff);
    GenericFile &shadows = Use(files, stage);
    g_sceneLightZones = NULL;
    Scene_LoadLighting((int *)Member(shadows, ".tre"));
    REQUIRE(g_sceneLightZones == NULL);

    // An intact shadow of something the stage does not have: no texture to take.
    Bytes shadow = Shadow();
    Set32(shadow, kZone + 4, 77);                           // of no sector, so that it needs no graphics
    BYTE *pShadow = (BYTE *)Member(Use(files, { { ".tre", shadow } }), ".tre");
    Scene_LoadLighting((int *)pShadow);
    REQUIRE(g_sceneLightZones != NULL && g_sceneLightZones[0].sector == -1);

    // Heights for all vertices, and a light preset for each hour, or too few bytes even with the archive's list of
    // files behind them.
    Bytes large = Collision();
    large.insert(large.begin() + kTriangles - 4, 100 * 12, 0);
    Set16(large, kVertices - 4, 103);
    for (int missing = 0; missing < 2; missing++) {
        stage = { { ".hpc", large }, { ".xhi", Bytes(missing ? 12 : 412, 0) } };
        GenericFile &heights = Use(files, stage);
        Race_LoadHPCData();
        int *pHeights = (int *)Member(heights, ".xhi");
        REQUIRE(pHeights != NULL);
        Scene_InitLighting(NULL, pHeights);
        REQUIRE(g_triangleVertexHeights == (missing ? NULL : pHeights));

        GenericFile &light = Use(files, { { "0500.hor", Bytes(missing ? 10 : 0x4e, 7) } });
        BYTE *presets[48];
        for (auto &preset : presets) preset = (BYTE *)Member(light, "0500.hor");
        REQUIRE(presets[0] != NULL);
        REQUIRE((StageLights_BlendTimeOfDayPreset(1000, 0, presets) != NULL) == !missing);
    }

    // As many textures as a mesh has room for, and one more.
    std::vector<MeshTriangle> triangles(51);
    for (size_t i = 0; i < triangles.size(); i++) triangles[i].textures[0] = (int)(i % 2);
    Mesh mesh = {};
    mesh.pTriangles = triangles.data();
    mesh.triangleCount = 50;
    Mesh_BuildParts(&mesh);
    REQUIRE(mesh.partCount == 50);
    Mesh full = {};
    full.pTriangles = triangles.data();
    full.triangleCount = 51;
    Mesh_BuildParts(&full);     // the fifty-first went over the fields that follow
    REQUIRE(full.partCount == 2 && full.triangleCount == 51 && full.lodIndex == 0);   // sorted by texture (tests/mesh_parts.cpp)
}

static std::string expected;
static bool Shown(const SDL_MessageBoxData *box, int *)
{
    const bool right = strstr(box->message, expected.c_str()) != NULL && strstr(box->message, "is damaged") != NULL;
    if (!right) fprintf(stderr, "the message is: %s\n", box->message);
    fflush(NULL);
    std::_Exit(right ? 0 : 1);
}

int main(int argc, char **argv)
{
    DamagedFiles files;
    if (argc < 2) {
        Checks();
        Loaders(files);
        puts("damaged stage: every count and index of a stage's files is checked");
        return 0;
    }
    const std::string name = argv[1];
    PlatformTestDialogs dialogs = {};
    dialogs.messageBox = Shown;
    Stage stage = Good();
    auto run = [&](const char *file, auto load) {
        Use(files, stage);
        std::error_code ignored;
        std::filesystem::remove_all(files.root, ignored);   // the message ends the program
        expected = file;
        Platform_SetTestDialogs(&dialogs);
        load();
        fprintf(stderr, "%s: loaded\n", name.c_str());
        std::_Exit(1);
    };
    if (name == "collision") {
        Set16(File(stage, ".hpc"), kTriangles, 60000);
        run(".hpc", Race_LoadHPCData);
    } else if (name == "route") {
        File(stage, ".cat").resize(20);
        run(".cat", RallyData_LoadSelectedRouteNodes);
    } else if (name == "calls") {
        File(stage, ".cat") = Route(3, 0xfe);
        stage.erase(std::remove_if(stage.begin(), stage.end(), [](auto &f) { return f.first == ".cod"; }), stage.end());
        run(".cod", [] { RallyData_LoadSelectedRouteNodes(); Race_LoadCoDriverCallData(); });
    } else if (name == "start") {
        stage = { { ".csp", Bytes() } };
        run(".csp", StageTiming_LoadCspData);
    } else if (name == "fin") {
        Set32(File(stage, "fin.dat"), 0x28, 2);
        run("fin.dat", TrackCollision_LoadFinishRecords);
    } else if (name == "profile") {
        // the last one is longer than all that follows the first
        stage = { { ".tm1", Bytes(1360, 1) }, { ".tm2", Bytes(9000, 2) }, { ".tm0", Bytes(1360, 0) } };
        run(".tm2", [] { Mode(0, 2); StageTiming_LoadSelectedTimeProfile(); });
    } else if (name == "profile_missing") {
        stage = { { ".tm0", Bytes(1360, 0) } };
        run(".tm2", [] { Mode(0, 1); StageTiming_LoadSelectedTimeProfile(); });
    } else if (name == "ai") {
        File(stage, ".ai2")[kRoute + 7] = 90;       // the second of nine reference routes
        run(".ai2", [] { Mode(5, 2); AI_LoadStageRouteTables(); });
    } else if (name == "ai_missing") {
        stage = { { ".hpc", Collision() } };
        run(".ai2", [] { Mode(5, 2); AI_LoadStageRouteTables(); });
    }
    fprintf(stderr, "no case %s\n", name.c_str());
    return 1;
}
