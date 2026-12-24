#ifndef OPENCMR2_ROAD_CREST_DRAW_H
#define OPENCMR2_ROAD_CREST_DRAW_H
// Draw-time side of --road-crest-rounding (video.road_crest_rounding): what
// stands on the visible road is drawn with the offset of the ground under it
// (RoadCrest.h). Offsets are 16.16 and only ever added to scene nodes, copies
// and draw vertices. Simulation state never changes: car nodes get their
// original heights back before the next simulation step.
#include <cstddef>
#include <vector>
#include "FixedPoint.h"
struct Mesh;
struct SceneNode;
// Builds the stage's offsets and moves `model` (the render model about to be
// loaded; `original` is the untouched temp.c3d). False: nothing changed.
bool RoadCrest_Load(const unsigned char *original, size_t size, const char *stage,
                    const unsigned char *route, size_t routeSize, std::vector<unsigned char> &model, bool crests, bool bankRounding);
// The stage's temp.obj/temp.sht before they are loaded: finds the feet of cards that would hang over a dip.
void RoadCrest_AddScenery(const unsigned char *file, size_t size);
void RoadCrest_Clear();
bool RoadCrest_Active();
int RoadCrest_Fixed(int x, int y, int z);  // fixed scenery and marks on the ground
int RoadCrest_Loose(int x, int y, int z);  // things that can leave the ground: fades out by 1.5 above it
// Car nodes: Place adds the car's offsets to its scene nodes right after they
// were written; Restore takes them off again (before a simulation step).
void RoadCrest_ForgetCar(int car);
void RoadCrest_PlaceCar(int car);
void RoadCrest_RestoreCars();
int RoadCrest_CarBody(int car);            // offset of the car's body now
// World-space scenery meshes (temp.obj/temp.sht): offsets are kept beside the
// mesh and added to the vertex buffer copy only.
// Stage shadow mesh (0x30-byte vertices, 0x4c-byte triangles, a level per
// vertex, vertices grouped per owner): re-cut and moved with the ground.
bool RoadCrest_DrapeShadow(const void *vertices, int vertexCount, const void *triangles, int triangleCount,
                           const int *levels, std::vector<int> &counts, std::vector<unsigned char> &outVertices,
                           std::vector<unsigned char> &outTriangles, std::vector<int> &outLevels);
void RoadCrest_LoadingScenery(bool on);
void RoadCrest_NoteMesh(const Mesh *mesh);
void RoadCrest_ApplyMesh(const Mesh *mesh, void *vertices);
// World units per vertex of a moved scenery mesh, null when it did not move. 3D
// bodies built on a strip's cards use the cards' own offsets, so both stay together.
const float *RoadCrest_MeshOffsets(const Mesh *mesh);
float RoadCrest_SceneryOffset(float x, float y, float z);  // the same offset for one vertex, also before its mesh is loaded
#endif
