// Sparkling snow (video.snow_material) on a made-up stage, up to the vertices the renderer draws from: a lamp brightens
// the snow in its beam and nothing else, and switching the option off gives the stage its own colours back.
#include "port/types.h"
#include "Graphics.h"
#include "LightField.h"
#include "Mesh.h"
#include "SceneNode.h"
#include "SnowMaterial.h"
#include "StageWeather.h"
#include "TrackCollisionData.h"
#include "port/sys.h"
#include "capture_executor.h"
#include "test_mesh.h"
#include <cstdio>
#include <vector>

extern SceneNode *g_viewNodes[3];
extern SceneNode *g_stageSkyNode;
extern FixVector g_lightMeshReferencePoint;
void StageObject_DrawProjectedViewIcon(int *rect, int view);
void Scene_InitFixedMathTables(void);

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "snow material scene: line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static void Frame() { StageObject_DrawProjectedViewIcon(nullptr, 0); }   // where the game's race view updates the snow

enum { SNOW_IN_BEAM, TARMAC, SNOW_ASIDE, PATCHES };
static const int kPatch = 6;   // vertices of one

static std::vector<DWORD> Drawn(const TestMesh &ground)   // the colours in the vertex buffer
{
    std::vector<DWORD> out;
    const GfxVertex *v = Gfx_PeekVertexBuffer(GraphicsTestAccess::Buffer(ground.mesh.vertexBufferIndex), ground.mesh.vertexOffset, ground.mesh.field_0x10);
    for (int i = 0; v && i < ground.mesh.field_0x10; i++) out.push_back(v[i].diffuse);
    return out;
}

int main()
{
    Capture::Install();
    Scene_InitFixedMathTables();

    // Three patches of ground, 4 by 4 units, along x. The collision surface beneath has the same triangles and says what
    // each is made of.
    TestMesh ground;
    const float left[PATCHES] = {10, 16, 40};
    const unsigned short surface[PATCHES] = {0x17, 1, 0x17};   // 0x17: snow
    static TrackCollisionHeader header;
    static TrackQuadNode node;
    static short list[PATCHES * 2], one = 1;
    static TrackTriangle triangles[PATCHES * 2];
    static FixVector corners[PATCHES * kPatch];
    for (int p = 0; p < PATCHES; p++) {
        const float x = left[p], z = 10;
        ground.Quad({x, 0, z}, {x, 0, z + 4}, {x + 4, 0, z + 4}, {x + 4, 0, z}, 0);
        for (int t = p * 2; t < p * 2 + 2; t++) {
            list[t] = (short)t;
            triangles[t].surface = surface[p];
            for (int k = 0; k < 3; k++) triangles[t].v[k] = (unsigned short)(t * 3 + k);
        }
    }
    for (MeshVertexF &v : ground.vertices) v.diffuseColour = 0xff405060;
    ground.Finish();
    for (int i = 0; i < PATCHES * kPatch; i++) corners[i] = {(int)(ground.vertices[i].x * 65536), 0, (int)(ground.vertices[i].z * 65536)};
    node.triangleCount = PATCHES * 2;
    g_trackCollisionHeader = &header;
    g_trackCollisionTables.levels[0] = &node;
    g_trackVertices = corners;
    g_trackTriangles = triangles;
    g_trackTriangleIndices = list;
    g_trackGridColumns = g_trackGridRows = &one;
    static TrackCollisionCount triangleCount, vertexCount;
    triangleCount.count = PATCHES * 2; vertexCount.count = PATCHES * kPatch;
    g_trackTriangleCountRecord = &triangleCount; g_trackVertexCountRecord = &vertexCount;

    static SceneNode scene, camera, sky;
    Place(scene, nullptr, 0, &ground.mesh);
    Place(camera, nullptr, 0, nullptr);
    Place(sky, nullptr, 0, nullptr);
    camera.world.position = {12 << 16, 3 << 16, 0};
    g_viewNodes[0] = &camera;
    g_stageSkyNode = &sky;
    g_lightMeshReferencePoint = {0, 65536, 0};
    static ViewWeatherState weather[2];
    g_viewWeather = weather;
    g_stageLighting.intensity = 0;               // overcast: only the lamp can brighten
    const FixVector from = {12 << 16, 1 << 16, 2 << 16}, along = {0, -6000, 65536};
    LightField_Clear();
    LightField_Add(&from, &along, 65536, 65536, 65536, 65536);

    SnowMaterial_SetStageScene(&scene);
    Sys_SetOptionTemporary("video.snow_material", 0);
    Frame();
    const std::vector<DWORD> plain = Drawn(ground);
    CHECK(plain.size() == PATCHES * kPatch);
    for (DWORD c : plain) CHECK(c == 0xff405060);

    Sys_SetOptionTemporary("video.snow_material", 100);
    for (int frame = 0; frame < 3; frame++) Frame();   // the lift does not add up over frames
    const std::vector<DWORD> lit = Drawn(ground);
    int tagged = 0;
    SnowMaterial_GetStats(&tagged, nullptr);
    CHECK(tagged == 2 * kPatch);
    int brighter = 0;
    for (int i = 0; i < PATCHES * kPatch; i++) {
        if (i / kPatch == SNOW_IN_BEAM) brighter += (lit[i] >> 8 & 255) > (plain[i] >> 8 & 255) + 5 && (lit[i] >> 8 & 255) < 250;
        else CHECK(lit[i] == plain[i]);
    }
    CHECK(brighter >= kPatch / 2);
    Frame();
    CHECK(Drawn(ground) == lit);

    Sys_SetOptionTemporary("video.snow_material", 0);
    Frame();
    CHECK(Drawn(ground) == plain);
    Sys_SetOptionTemporary("video.snow_material", 100);
    Frame();
    CHECK(Drawn(ground) == lit);
    SnowMaterial_SetStageScene(nullptr);         // the next stage: this one is given back untouched
    CHECK(Drawn(ground) == plain);
    puts("snow material scene: the beam lights snow only, and lets go of it");
    return 0;
}
