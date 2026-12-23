// Which parts of a recorded frame the executor joins, draws earlier or skips (src/render/frame_plan.h).
#include "render/frame_plan.h"
#include <cstdio>

static int failures = 0;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); failures++; } } while (0)

struct Frame {
    std::vector<GfxCommand> commands;
    std::vector<GfxDrawState> states;
    GfxCommand &Add(GfxCommandType type) { commands.push_back(GfxCommand()); commands.back().type = type; return commands.back(); }
    size_t Draw(unsigned object, bool blend = false, bool write = true)
    {
        GfxDrawState s;
        s.objectId = object; s.alphaBlend = blend; s.depthWrite = write;
        states.push_back(s);
        GfxCommand &c = Add(GFX_CMD_DRAW);
        c.transformed = false; c.state = (uint32_t)states.size() - 1;
        return commands.size() - 1;
    }
    size_t End(unsigned player, bool interior)
    {
        GfxCommand &c = Add(GFX_CMD_WORLD_END);
        c.playerObject = player; c.interiorView = interior;
        return commands.size() - 1;
    }
};

// sky, backdrop copy, scenery, interior shell, windscreen glass, a part behind the glass
static Frame Cockpit(size_t *glass)
{
    Frame f;
    f.Draw(0);
    f.Add(GFX_CMD_BACKDROP);
    f.Draw(0);
    f.Draw(1);
    *glass = f.Draw(1, true);
    f.Draw(1);
    return f;
}

int main()
{
    size_t glass;
    {
        Frame f = Cockpit(&glass);
        size_t end = f.End(1, true);
        InteriorDepthFirst p = FramePlan_InteriorDepthFirst(f.commands, f.states, end);
        CHECK(p.begin == 2);
        CHECK(p.end == glass);   // the part behind the glass must not hide the scenery seen through it
        CHECK(!FramePlan_InteriorOccluder(f.commands[2], f.states[f.commands[2].state], 1));   // scenery
        CHECK(FramePlan_InteriorOccluder(f.commands[3], f.states[f.commands[3].state], 1));
        CHECK(!FramePlan_InteriorOccluder(f.commands[4], f.states[f.commands[4].state], 1));   // blended
        CHECK(!FramePlan_InteriorOccluder(f.commands[3], f.states[f.commands[3].state], 2));   // another car
    }
    {   // not in the other views, nor without a car
        Frame f = Cockpit(&glass);
        size_t end = f.End(1, false);
        CHECK(FramePlan_InteriorDepthFirst(f.commands, f.states, end).begin == 0);
        f.commands[end].interiorView = true;
        f.commands[end].playerObject = 0;
        CHECK(FramePlan_InteriorDepthFirst(f.commands, f.states, end).begin == 0);
    }
    {   // glass that writes no depth does not end the list
        Frame f = Cockpit(&glass);
        f.states[f.commands[glass].state].depthWrite = false;
        size_t end = f.End(1, true);
        CHECK(FramePlan_InteriorDepthFirst(f.commands, f.states, end).end == end);
    }
    for (int bad = 0; bad < 4; bad++) {   // anything that breaks "hidden stays hidden": draw as recorded
        Frame f = Cockpit(&glass);
        if (bad == 0) f.Add(GFX_CMD_CLEAR);
        if (bad == 1) f.Add(GFX_CMD_TARGET);
        if (bad == 2) f.states[f.commands[f.Draw(0)].state].depthFunc = GFX_CMP_GREATER;
        if (bad == 3) f.Add(GFX_CMD_BACKDROP);
        size_t end = f.End(1, true);
        CHECK(FramePlan_InteriorDepthFirst(f.commands, f.states, end).begin == 0);
    }
    {   // clear, reflection faces, then drawing: the clear waits
        GfxTexture *face = reinterpret_cast<GfxTexture *>(&glass);
        Frame f;
        f.Add(GFX_CMD_CLEAR); f.Add(GFX_CMD_CLEAR);
        f.Add(GFX_CMD_TARGET).target = face;
        f.Add(GFX_CMD_CLEAR); f.Draw(0);
        f.Add(GFX_CMD_TARGET).target = NULL;
        CHECK(!FramePlan_DeferClears(f.commands, 0, 2, f.commands.size()));   // nothing drawn after: the clear must happen
        f.Draw(0);
        CHECK(FramePlan_DeferClears(f.commands, 0, 2, f.commands.size()));
        CHECK(!FramePlan_DeferClears(f.commands, 0, 2, f.commands.size() - 1));
        CHECK(!FramePlan_DeferClears(f.commands, 0, 1, f.commands.size()));   // a clear follows, not a target
        CHECK(!FramePlan_DeferClears(f.commands, 0, 0, f.commands.size()));
        f.commands[4].type = GFX_CMD_BACKDROP;   // reads the back buffer before it is drawn
        CHECK(!FramePlan_DeferClears(f.commands, 0, 2, f.commands.size()));
    }
    CHECK(FramePlan_GlareReadsSky(0.5f, 0.1f, 2214, 1440));
    CHECK(FramePlan_GlareReadsSky(0.5f, -0.001f, 2214, 1440));   // the tap 2 pixels below is inside
    CHECK(!FramePlan_GlareReadsSky(0.42f, -0.0301f, 2214, 1440));
    CHECK(!FramePlan_GlareReadsSky(1.86f, 0.5f, 2214, 1440));
    CHECK(!FramePlan_GlareReadsSky(-0.0005f, -0.0005f, 2214, 1440));   // no tap moves both ways
    if (!failures) puts("frame plan: interior depth first, deferred clear, glare off screen pass");
    return failures != 0;
}
