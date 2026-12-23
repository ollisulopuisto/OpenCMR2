#ifndef OPENCMR2_FRAME_PLAN_H
#define OPENCMR2_FRAME_PLAN_H
// OpenCMR2: which parts of a recorded frame the executor may join, draw earlier or leave out without
// changing a pixel. Pure functions over the command list, so tests/frame_plan.cpp can check them.
#include "gfx_internal.h"
#include <cstddef>
#include <vector>

// Full-size back buffer clears at `first` (`count` of them, counted by the caller) that are followed at once by
// off-screen targets (the car reflection faces) and then by back buffer drawing. The clear can wait for that drawing:
// a render pass that only clears would write the whole colour and depth buffer out just to read them back.
inline bool FramePlan_DeferClears(const std::vector<GfxCommand> &commands, size_t first, size_t count, size_t last)
{
    size_t i = first + count;
    if (count == 0 || i >= last || commands[i].type != GFX_CMD_TARGET || commands[i].target == NULL)
        return false;
    for (; i < last; i++)
        if (commands[i].type == GFX_CMD_TARGET && commands[i].target == NULL)
            return i + 1 < last && commands[i + 1].type == GFX_CMD_DRAW;
        else if (commands[i].type == GFX_CMD_BACKDROP || commands[i].type == GFX_CMD_DUST_VOLUME ||
                 commands[i].type == GFX_CMD_WORLD_END)
            return false;
    return false;
}

// A draw of the interior model that covers what is behind it: the view's own car, unblended, depth tested and written.
inline bool FramePlan_InteriorOccluder(const GfxCommand &c, const GfxDrawState &s, unsigned player)
{
    return c.type == GFX_CMD_DRAW && !c.transformed && player != 0 && s.objectId == player && !s.alphaBlend && s.depthTest &&
           s.depthWrite && s.depthFunc == GFX_CMP_LESSEQUAL;
}

// Cockpit view: the interior covers most of the frame but is drawn last, over scenery that was shaded for nothing. The
// executor first writes the interior's depth alone, then draws everything in the recorded order. The hidden scenery fails the
// depth test; the interior passes it (less or equal) and gives the same colours. `begin` is the command to do it before (after
// the backdrop copy, where a new render pass starts anyway); 0 = not this frame: not an interior view, or something after it
// clears, changes the target or tests depth the other way round. Occluders count up to `end`, the car's first blended draw
// that writes depth (the windscreen): an opaque part drawn after that and behind it (the bonnet scoop) is not visible in the
// recorded order, so it must not hide the scenery seen through the glass either.
struct InteriorDepthFirst { size_t begin = 0, end = 0; };
inline InteriorDepthFirst FramePlan_InteriorDepthFirst(const std::vector<GfxCommand> &commands,
                                                       const std::vector<GfxDrawState> &states, size_t worldEnd)
{
    InteriorDepthFirst plan;
    if (worldEnd >= commands.size() || !commands[worldEnd].interiorView || commands[worldEnd].playerObject == 0)
        return plan;
    const unsigned player = commands[worldEnd].playerObject;
    bool occluder = false;
    for (size_t i = 0; i < worldEnd; i++) {
        const GfxCommand &c = commands[i];
        if (c.type == GFX_CMD_BACKDROP) {
            if (plan.begin != 0) return InteriorDepthFirst();
            plan.begin = i + 1;
        } else if (plan.begin != 0) {
            if (c.type == GFX_CMD_CLEAR || c.type == GFX_CMD_TARGET) return InteriorDepthFirst();
            if (c.type != GFX_CMD_DRAW) continue;
            const GfxDrawState &s = states[c.state];
            if (s.depthTest && s.depthFunc != GFX_CMP_LESSEQUAL && s.depthFunc != GFX_CMP_LESS) return InteriorDepthFirst();
            if (plan.end != 0) continue;
            if (s.objectId == player && s.alphaBlend && s.depthTest && s.depthWrite) plan.end = i;
            else occluder = occluder || FramePlan_InteriorOccluder(c, s, player);
        }
    }
    if (plan.end == 0) plan.end = worldEnd;
    return occluder ? plan : InteriorDepthFirst();
}

// sun_glare.frag reads the depth at the sun and 2 pixels around it; with all five outside the frame its strength is 0
// and it returns the scene unchanged.
inline bool FramePlan_GlareReadsSky(float x, float y, int width, int height)
{
    if (width <= 0 || height <= 0) return false;
    const float ox = 2.0f / width, oy = 2.0f / height;
    auto in = [](float v) { return v >= 0.0f && v <= 1.0f; };
    return (in(y) && (in(x) || in(x + ox) || in(x - ox))) || (in(x) && (in(y + oy) || in(y - oy)));
}
#endif
