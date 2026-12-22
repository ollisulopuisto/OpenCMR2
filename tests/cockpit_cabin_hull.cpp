// Cockpit cabin hull (video.cockpit_cabin_hull) pure helpers: which exterior
// triangles become hull, which side is drawn, the tint, the sort order and the
// world-space build. Synthetic meshes only (no game assets).
#include "CabinHull.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

static int failures;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static int lum(DWORD c) { return (int)((c >> 16) & 0xff) + (int)((c >> 8) & 0xff) + (int)(c & 0xff); }

// Closed unit cube centred on the origin, 12 triangles wound outward
// ((b-a)x(c-a) away from the centre), like the exterior body shells.
static MeshVertexF g_v[8];
static MeshTriangle g_t[13];
static Mesh g_cube;
static void buildCube(bool withGlass)
{
    for (int i = 0; i < 8; i++) {
        std::memset(&g_v[i], 0, sizeof g_v[i]);
        g_v[i].x = (i & 1) ? 1.f : -1.f; g_v[i].y = (i & 2) ? 1.f : -1.f; g_v[i].z = (i & 4) ? 1.f : -1.f;
    }
    // Faces as quads (outward when walked counter-clockwise seen from outside).
    const int q[6][4] = { {1,3,7,5}, {0,4,6,2}, {2,6,7,3}, {0,1,5,4}, {4,5,7,6}, {0,2,3,1} };
    int n = 0;
    for (auto &f : q) {
        const int tri[2][3] = { { f[0], f[1], f[2] }, { f[0], f[2], f[3] } };
        for (auto &t : tri) {
            MeshTriangle &m = g_t[n++];
            std::memset(&m, 0, sizeof m);
            for (int k = 0; k < 10; k++) m.textures[k] = -1;
            m.textures[0] = 2;
            m.flags = 0x8100;
            for (int k = 0; k < 3; k++) m.vertexIndex[k] = (unsigned short)t[k];
        }
    }
    int count = 12;
    if (withGlass) {   // a window triangle (damage swap) on the +x face
        MeshTriangle &m = g_t[count++];
        m = g_t[0];
        m.textures[3] = 14; m.textures[5] = 15;
    }
    std::memset(&g_cube, 0, sizeof g_cube);
    g_cube.pVertexData = (DWORD *)g_v;
    g_cube.field_0x10 = 8;
    g_cube.pTriangles = g_t;
    g_cube.triangleCount = count;
}

int main()
{
    // Node types: wheels, the window node and the lamp node are never hull.
    for (int t : { 1, 2, 3, 4, 7, 0x0e }) CHECK(CabinHull::SkipNodeType(t));
    for (int t : { 5, 6, 8, 9, 0x0a, 0x0b, 0x0c, 0x0d, 0x0f }) CHECK(!CabinHull::SkipNodeType(t));

    // Triangles: glass (any damage swap) is skipped; node 6 cabin dressing
    // (no 0x8000) is skipped, node 6 body (0x8000) and other nodes are kept.
    int tex[10];
    for (int &x : tex) x = -1;
    tex[0] = 2;
    CHECK(!CabinHull::SkipTriangle(8, 0x8100, tex));
    CHECK(!CabinHull::SkipTriangle(8, 0x0100, tex));   // body without 0x8000 on other nodes stays
    CHECK(!CabinHull::SkipTriangle(6, 0x8000, tex));
    CHECK(CabinHull::SkipTriangle(6, 0x0000, tex));
    tex[3] = 14;
    CHECK(CabinHull::SkipTriangle(8, 0x8100, tex));
    tex[3] = -1; tex[5] = 15;
    CHECK(CabinHull::SkipTriangle(5, 0x8000, tex));

    // Facing: a +z-facing triangle is seen from behind by an eye at -z only.
    const float a[3] = { 0, 0, 0 }, b[3] = { 1, 0, 0 }, c[3] = { 0, 1, 0 };
    const float behind[3] = { 0.2f, 0.2f, -1.f }, front[3] = { 0.2f, 0.2f, 1.f };
    CHECK(CabinHull::EyeBehind(a, b, c, behind));
    CHECK(!CabinHull::EyeBehind(a, b, c, front));

    // Tint: opaque, head-on brighter than grazing, darker under a dark
    // ambient but never black, NaN safe, never brighter than the trim grey.
    const DWORD day = 0xff909090, night = 0xff101018;
    CHECK((CabinHull::FaceColour(1.f, day) >> 24) == 0xff);
    CHECK(lum(CabinHull::FaceColour(1.f, day)) > lum(CabinHull::FaceColour(0.1f, day)));
    CHECK(lum(CabinHull::FaceColour(1.f, night)) < lum(CabinHull::FaceColour(1.f, day)));
    CHECK(lum(CabinHull::FaceColour(0.f, 0xff000000)) > 30);
    CHECK(CabinHull::FaceColour(NAN, day) == CabinHull::FaceColour(1.f, day));
    CHECK(lum(CabinHull::FaceColour(1.f, 0xffffffff)) <= 92 + 92 + 98);
    CHECK(CabinHull::FaceColour(-0.7f, day) == CabinHull::FaceColour(0.7f, day));

    // Build: eye inside a closed shell sees every face from behind -> all 12
    // triangles; eye outside sees only the 3 far faces from behind -> 6.
    buildCube(false);
    const float identity[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
    std::vector<CabinHull::Tri> tris;
    const float inside[3] = { 0.1f, 0.2f, -0.3f }, outside[3] = { 5.f, 4.f, 3.f };
    CHECK(CabinHull::AppendMesh(tris, &g_cube, 8, identity, inside, day) == 12);
    CHECK(tris.size() == 12);
    tris.clear();
    CHECK(CabinHull::AppendMesh(tris, &g_cube, 8, identity, outside, day) == 6);
    // Excluded node types draw nothing at all.
    tris.clear();
    CHECK(CabinHull::AppendMesh(tris, &g_cube, 7, identity, inside, day) == 0);
    CHECK(CabinHull::AppendMesh(tris, &g_cube, 2, identity, inside, day) == 0);
    // A glass triangle in the body mesh is left open.
    buildCube(true);
    tris.clear();
    CHECK(CabinHull::AppendMesh(tris, &g_cube, 8, identity, inside, day) == 12);

    // World transform applied (row-vector layout, translation in row 3) and
    // the facing decided in world space; normals point at the eye side.
    buildCube(false);
    const float moved[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 100,0,0,1 };
    const float eyeMoved[3] = { 100.1f, 0.2f, -0.3f };
    tris.clear();
    CHECK(CabinHull::AppendMesh(tris, &g_cube, 8, moved, eyeMoved, day) == 12);
    bool shifted = true, inward = true;
    for (const auto &t : tris)
        for (int k = 0; k < 3; k++) {
            if (t.v[k].x < 98.9f || t.v[k].x > 101.1f) shifted = false;
            const float d = t.v[k].nx * (eyeMoved[0] - t.v[k].x) + t.v[k].ny * (eyeMoved[1] - t.v[k].y) +
                            t.v[k].nz * (eyeMoved[2] - t.v[k].z);
            if (d <= 0) inward = false;
            if ((t.v[k].diffuse >> 24) != 0xff) inward = false;
        }
    CHECK(shifted);
    CHECK(inward);
    // The untransformed eye is now outside the moved cube on its -x side but
    // within its y/z slab: only the near -x face is seen from the front.
    tris.clear();
    CHECK(CabinHull::AppendMesh(tris, &g_cube, 8, moved, inside, day) == 10);

    // Bad input: out-of-range index, non-finite matrix, empty mesh.
    buildCube(false);
    g_t[0].vertexIndex[1] = 99;
    tris.clear();
    CHECK(CabinHull::AppendMesh(tris, &g_cube, 8, identity, inside, day) == 11);
    float bad[16];
    std::memcpy(bad, identity, sizeof bad);
    bad[13] = NAN;
    CHECK(CabinHull::AppendMesh(tris, &g_cube, 8, bad, inside, day) == 0);
    Mesh empty;
    std::memset(&empty, 0, sizeof empty);
    CHECK(CabinHull::AppendMesh(tris, &empty, 8, identity, inside, day) == 0);
    CHECK(CabinHull::AppendMesh(tris, nullptr, 8, identity, inside, day) == 0);

    // Painter's order: far first, and Flatten keeps three vertices each.
    buildCube(false);
    tris.clear();
    const float corner[3] = { 0.9f, 0.9f, 0.9f };
    CabinHull::AppendMesh(tris, &g_cube, 8, identity, corner, day);
    CabinHull::SortFarToNear(tris);
    bool ordered = true;
    for (size_t i = 1; i < tris.size(); i++)
        if (tris[i - 1].key < tris[i].key) ordered = false;
    CHECK(ordered);
    CHECK(tris.front().key > tris.back().key);
    std::vector<GfxVertex> flat;
    CabinHull::Flatten(tris, flat);
    CHECK(flat.size() == tris.size() * 3);

    if (failures) { std::printf("%d failure(s)\n", failures); return 1; }
    std::printf("cockpit_cabin_hull ok\n");
    return 0;
}
