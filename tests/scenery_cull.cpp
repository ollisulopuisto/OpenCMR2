// SceneryCull::SphereOutside: 3D tree shells skip their wind rebuild, streaming and draw only when
// the whole bounding sphere is outside a perspective view; anything else must never be culled.
#include "SceneryCull.h"
#include <cmath>
#include <cstdio>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static GfxMatrix Identity() { GfxMatrix m = {}; m._11 = m._22 = m._33 = m._44 = 1; return m; }
// Direct3D left-handed perspective (row vectors): x scale sx, y scale sy, near n, far f.
static GfxMatrix Perspective(float fovY, float aspect, float n, float f)
{
    GfxMatrix p = {};
    float sy = 1.0f / std::tan(fovY / 2), sx = sy / aspect;
    p._11 = sx; p._22 = sy; p._33 = f / (f - n); p._34 = 1; p._43 = -n * f / (f - n);
    return p;
}

int main()
{
    GfxMatrix view = Identity(), proj = Perspective(1.2f, 16.f / 9, 1, 2000);
    using SceneryCull::SphereOutside;
    CHECK(!SphereOutside(view, proj, 0, 0, 50, 5));          // straight ahead
    CHECK(SphereOutside(view, proj, 0, 0, -50, 5));          // behind
    CHECK(!SphereOutside(view, proj, 0, 0, -3, 5));          // behind but overlapping the eye
    CHECK(SphereOutside(view, proj, 500, 0, 50, 5));         // far right
    CHECK(SphereOutside(view, proj, -500, 0, 50, 5));        // far left
    CHECK(SphereOutside(view, proj, 0, 300, 50, 5));         // far above
    CHECK(SphereOutside(view, proj, 0, -300, 50, 5));        // far below
    // A sphere straddling the right edge stays: sample along x at depth 100 and compare with a
    // brute-force test of points on the sphere surface against the clip volume.
    float sx = proj._11;
    for (float x = 0; x < 400; x += 0.5f) {
        float r = 8, z = 100;
        bool anyInside = false;
        for (int i = 0; i < 64 && !anyInside; i++)
            for (int j = 0; j < 32 && !anyInside; j++) {
                float th = i * 6.2831853f / 64, ph = j * 3.14159265f / 31;
                float px = x + r * std::sin(ph) * std::cos(th), py = r * std::cos(ph), pz = z + r * std::sin(ph) * std::sin(th);
                anyInside = std::fabs(px * sx) <= pz && std::fabs(py * proj._22) <= pz && pz > 0;
            }
        if (anyInside) CHECK(!SphereOutside(view, proj, x, 0, z, r));   // never cull something visible
    }
    // A camera turned 180 degrees about y: what was behind is now ahead.
    GfxMatrix turned = Identity(); turned._11 = -1; turned._33 = -1;
    CHECK(!SphereOutside(turned, proj, 0, 0, -50, 5));
    CHECK(SphereOutside(turned, proj, 0, 0, 50, 5));
    // A translated camera (eye at z = 200 looking +z): a tree at z = 150 is behind it.
    GfxMatrix moved = Identity(); moved._43 = -200;
    CHECK(SphereOutside(moved, proj, 0, 0, 150, 5));
    CHECK(!SphereOutside(moved, proj, 0, 0, 260, 5));
    // Orthographic or invalid projections are never culled.
    GfxMatrix ortho = Identity(); ortho._11 = 0.01f; ortho._22 = 0.01f; ortho._33 = 0.001f;
    CHECK(!SphereOutside(view, ortho, 0, 0, -50, 5));
    CHECK(!SphereOutside(view, proj, NAN, 0, 50, 5));
    CHECK(!SphereOutside(view, proj, 0, 0, -50, NAN));
    puts("scenery cull: pass");
    return 0;
}
