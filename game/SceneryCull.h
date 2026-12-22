#ifndef OPENCMR2_SCENERY_CULL_H
#define OPENCMR2_SCENERY_CULL_H
// View-frustum test for port-added scenery (3D tree shells). The original queues every static
// object of every visible sector and leaves clipping to the rasteriser, which is free for a
// 2-triangle card but not for a 3D shell with wind: its vertices are rebuilt on the CPU and
// streamed to the GPU every frame. A shell whose bounding sphere is entirely outside the view
// produces no pixels, so skipping it changes nothing on screen.
//
// Conservative: only perspective projections (Direct3D layout, _34 = 1, _44 = 0) are tested;
// anything else (orthographic shadow/reflection passes, odd matrices) is never culled. Row-vector
// convention as in gfx.h: v' = v * M.
#include "port/gfx.h"
#include <cmath>

namespace SceneryCull {

// True when the world-space sphere (cx, cy, cz, radius) lies completely outside the view frustum
// of `view` * `proj` (left/right/top/bottom/near planes; the far plane is left to the game's own
// draw distance and fog).
inline bool SphereOutside(const GfxMatrix &view, const GfxMatrix &proj, float cx, float cy, float cz, float radius)
{
    if (!(radius >= 0) || proj._34 != 1.0f || proj._44 != 0.0f || !(proj._11 > 0) || !(proj._22 > 0))
        return false;
    // View space position.
    float x = cx * view._11 + cy * view._21 + cz * view._31 + view._41;
    float y = cx * view._12 + cy * view._22 + cz * view._32 + view._42;
    float z = cx * view._13 + cy * view._23 + cz * view._33 + view._43;
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
        return false;
    // Behind the eye (near plane at z = 0 is conservative for any positive near distance).
    if (z < -radius)
        return true;
    // Side planes through the eye: clip x = sx * x + ox * z must stay within [-z, z] (w = z), and
    // likewise for y. Each plane's signed distance is its linear form over the normal's length.
    float sx = proj._11, sy = proj._22, ox = proj._31, oy = proj._32;
    const float slack = 1.0001f;
    if (sx * x + (ox - 1) * z > radius * slack * std::sqrt(sx * sx + (ox - 1) * (ox - 1))) return true;
    if (-sx * x - (ox + 1) * z > radius * slack * std::sqrt(sx * sx + (ox + 1) * (ox + 1))) return true;
    if (sy * y + (oy - 1) * z > radius * slack * std::sqrt(sy * sy + (oy - 1) * (oy - 1))) return true;
    if (-sy * y - (oy + 1) * z > radius * slack * std::sqrt(sy * sy + (oy + 1) * (oy + 1))) return true;
    return false;
}

} // namespace SceneryCull
#endif
