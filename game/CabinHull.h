#ifndef OPENCMR2_CABIN_HULL_H
#define OPENCMR2_CABIN_HULL_H
// Cockpit cabin hull (video.cockpit_cabin_hull, default 0 = off).
//
// The cockpit model of most cars stops close behind the driver and
// has no roof, rear pillars, rear doors or floor at the edges. When the view
// widens (speed FOV) or the eye moves back, the world shows through those
// holes. The hull fills them with the car's OWN exterior body, seen from the
// inside: every exterior body triangle whose back faces the eye, flat
// interior-tinted, with glass, wheels and lamps left out so the windows stay
// open. Works for every car because it reads the car's exterior mesh.
//
// The original interior must always win where it exists. That cannot be a
// depth comparison: on some cars (offline check) the exterior
// roof sits nearer the eye than the cockpit headliner. The runtime therefore
// draws the hull in two passes around the interior root's draw
// (game/Game.cpp Game_DrawSortedNodes):
//   1. colour, depth tested against the world, NO depth write, far to near;
//   2. the interior draws as before and covers the hull wherever it exists;
//   3. depth only (colour kept), so later world effects, particles and fog
//      beams treat the hull as opaque.
//
// Pure helpers (engine-free apart from the Mesh layout), unit-tested in
// tests/cockpit_cabin_hull.cpp and drawn through the real GL executor in
// tests/cockpit_cabin_hull_render.cpp.
#include "port/gfx.h"
#include "Mesh.h"
#include "MeshVertex.h"
// port/msvcrt.h (force-included) defines rand -> Crt_Rand, which breaks libstdc++'s <algorithm>.
#pragma push_macro("rand")
#undef rand
#include <algorithm>
#include <cmath>
#include <vector>
#pragma pop_macro("rand")

namespace CabinHull {

// Exterior part node types (SceneNode flags low byte) that are never hull:
// wheels 1..4, the window node 7 (every triangle glass on every car) and the
// lamp node 0x0e (lenses carry damage swaps).
inline bool SkipNodeType(int type)
{
    return (type >= 1 && type <= 4) || type == 7 || type == 0x0e;
}

// Triangles left out of the hull. A damage swap (textures[3] damaged,
// textures[5] broken) marks glass: offline over the shipped exteriors every such
// triangle outside the window/lamp/wheel nodes uses a window texture, so
// skipping them keeps rear quarter and side glass see-through. Node 6
// triangles without flag 0x8000 are the low-poly cabin dressing (seats,
// headliner) built to be seen through the windows from outside; the cockpit
// model replaces them and they would block the view right in front of a
// pulled-back eye.
inline bool SkipTriangle(int nodeType, unsigned flags, const int *textures)
{
    if (textures[3] >= 0 || textures[5] >= 0)
        return true;
    if (nodeType == 6 && (flags & 0x8000u) == 0)
        return true;
    return false;
}

// Exterior winding: (b - a) x (c - a) points out of the body (offline check
// over the exteriors). The hull keeps the faces whose BACK is towards the
// eye: the shell seen from inside. Front faces (bonnet top, boot lid) are the
// car's outside and stay as the native passes draw them.
inline bool EyeBehind(const float *a, const float *b, const float *c, const float *eye)
{
    const float u[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] };
    const float w[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] };
    const float n[3] = { u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0] };
    const float d = n[0] * (eye[0] - a[0]) + n[1] * (eye[1] - a[1]) + n[2] * (eye[2] - a[2]);
    return d < 0.0f;
}

// Flat interior tint (opaque ARGB). Dark grey trim, scaled by the scene
// ambient's luminance (a night stage must not get a glowing roof; never
// fully black) and by the view angle (grazing faces darker, so the roof,
// pillar and door planes read as separate surfaces).
inline DWORD FaceColour(float cosView, DWORD ambient)
{
    float c = std::fabs(cosView);
    if (!(c <= 1.0f)) c = 1.0f;   // NaN or overshoot
    const float r = (float)((ambient >> 16) & 0xff), g = (float)((ambient >> 8) & 0xff), b = (float)(ambient & 0xff);
    const float lum = (0.30f * r + 0.59f * g + 0.11f * b) / 255.0f;
    const float k = (0.45f + 0.55f * lum) * (0.55f + 0.45f * c);
    auto channel = [k](float base) {
        int v = (int)(base * k + 0.5f);
        return (DWORD)(v < 0 ? 0 : v > 255 ? 255 : v);
    };
    return 0xff000000u | channel(92.0f) << 16 | channel(92.0f) << 8 | channel(98.0f);
}

struct Tri {
    GfxVertex v[3];
    float key;   // squared distance eye -> centroid (sort key)
};

// Row-vector affine transform (the engine's node world layout, see
// WgWorldFromFixed): p' = x*row0 + y*row1 + z*row2 + row3.
inline void Transform(const float *m, float x, float y, float z, float *out)
{
    out[0] = x * m[0] + y * m[4] + z * m[8] + m[12];
    out[1] = x * m[1] + y * m[5] + z * m[9] + m[13];
    out[2] = x * m[2] + y * m[6] + z * m[10] + m[14];
}

// Appends one exterior part's hull triangles in WORLD space (the draw uses an
// identity world matrix so parts with different nodes sort together).
// Returns the number appended. The mesh is read, never changed.
inline int AppendMesh(std::vector<Tri> &out, const Mesh *mesh, int nodeType, const float *world,
                      const float *eye, DWORD ambient)
{
    if (SkipNodeType(nodeType) || !mesh || !mesh->pVertexData || !mesh->pTriangles ||
        mesh->field_0x10 < 1 || mesh->field_0x10 > 65536 ||
        mesh->triangleCount < 1 || mesh->triangleCount > 65536)
        return 0;
    for (int i = 0; i < 16; i++)
        if (!std::isfinite(world[i])) return 0;
    const auto *source = reinterpret_cast<const MeshVertexF *>(mesh->pVertexData);
    int added = 0;
    for (int t = 0; t < mesh->triangleCount; t++) {
        const MeshTriangle &tri = mesh->pTriangles[t];
        if (SkipTriangle(nodeType, tri.flags, tri.textures))
            continue;
        float p[3][3];
        bool valid = true;
        for (int k = 0; k < 3 && valid; k++) {
            if (tri.vertexIndex[k] >= mesh->field_0x10) { valid = false; break; }
            const MeshVertexF &v = source[tri.vertexIndex[k]];
            Transform(world, v.x, v.y, v.z, p[k]);
            for (int j = 0; j < 3; j++)
                if (!std::isfinite(p[k][j])) valid = false;
        }
        if (!valid || !EyeBehind(p[0], p[1], p[2], eye))
            continue;
        const float u[3] = { p[1][0] - p[0][0], p[1][1] - p[0][1], p[1][2] - p[0][2] };
        const float w[3] = { p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2] };
        float n[3] = { u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0] };
        const float nl = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (!(nl > 1e-12f))
            continue;   // degenerate
        for (float &x : n) x /= -nl;   // inward: the side the eye sees
        const float cen[3] = { (p[0][0] + p[1][0] + p[2][0]) / 3.0f, (p[0][1] + p[1][1] + p[2][1]) / 3.0f,
                               (p[0][2] + p[1][2] + p[2][2]) / 3.0f };
        const float view[3] = { cen[0] - eye[0], cen[1] - eye[1], cen[2] - eye[2] };
        const float dist2 = view[0] * view[0] + view[1] * view[1] + view[2] * view[2];
        const float cosView = dist2 > 0 ? (n[0] * view[0] + n[1] * view[1] + n[2] * view[2]) / std::sqrt(dist2) : 1.0f;
        Tri h;
        h.key = dist2;
        const DWORD colour = FaceColour(cosView, ambient);
        for (int k = 0; k < 3; k++)
            h.v[k] = { p[k][0], p[k][1], p[k][2], n[0], n[1], n[2], colour, 0, 0, 0, 0, 0 };
        out.push_back(h);
        added++;
    }
    return added;
}

// Painter's order for the colour pass (it writes no depth): far first.
inline void SortFarToNear(std::vector<Tri> &tris)
{
    std::stable_sort(tris.begin(), tris.end(), [](const Tri &a, const Tri &b) { return a.key > b.key; });
}

inline void Flatten(const std::vector<Tri> &tris, std::vector<GfxVertex> &out)
{
    out.clear();
    out.reserve(tris.size() * 3);
    for (const Tri &t : tris)
        for (int k = 0; k < 3; k++) out.push_back(t.v[k]);
}

// Draw states of the two passes. Pass 0 = colour (depth test, no depth
// write, opaque flat diffuse); pass 1 = depth only (colour kept through
// ZERO/ONE blending). Shared by the game and the render regression.
inline void SetPassState(int pass)
{
    Gfx_SetLighting(FALSE);
    Gfx_SetFog(FALSE);
    Gfx_SetAlphaTest(FALSE);
    Gfx_SetDepthTest(TRUE);
    Gfx_SetDepthWrite(pass == 1 ? TRUE : FALSE);
    Gfx_SetCullMode(GFX_CULL_NONE);   // facing was chosen on the CPU
    Gfx_SetBodyDirt(0, 0, 0, 0);
    Gfx_SetDistanceFade(0, 0);
    if (pass == 1) {
        Gfx_SetAlphaBlend(TRUE);
        Gfx_SetSrcBlend(GFX_BLEND_ZERO);
        Gfx_SetDestBlend(GFX_BLEND_ONE);
    } else {
        Gfx_SetAlphaBlend(FALSE);
    }
    Gfx_SetTexture(0, NULL);
    Gfx_SetStageColorOp(0, GFX_TOP_SELECTARG1);
    Gfx_SetStageColorArg1(0, GFX_TA_DIFFUSE);
    Gfx_SetStageAlphaOp(0, GFX_TOP_SELECTARG1);
    Gfx_SetStageAlphaArg1(0, GFX_TA_DIFFUSE);
    Gfx_SetStageColorOp(1, GFX_TOP_DISABLE);
    Gfx_SetStageAlphaOp(1, GFX_TOP_DISABLE);
    Gfx_SetStageTexCoordIndex(0, 0);
    Gfx_SetStageTextureTransform(0, GFX_TTFF_DISABLE);
}

} // namespace CabinHull
#endif
