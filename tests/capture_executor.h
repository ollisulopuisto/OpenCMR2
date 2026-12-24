#pragma once
// For tests that link the game (opencmr2_platform) and run its real drawing code: keeps what was recorded
// instead of drawing it. No window, no GPU.
//     Capture *capture = Capture::Install();   ... draw ...   capture->Take();   // then look at capture->draws
#include "render/gfx_internal.h"
#include <cstring>
#include <vector>

struct CapturedDraw {
    GfxDrawState state;
    bool transformed;
    bool afterWorld;                     // drawn after Gfx_EndWorldEffects: over the world and its effects
    std::vector<GfxVertex> vertices;     // in draw order, indices resolved; empty for transformed draws
    std::vector<GfxTLVertex> flat;       // the same for transformed draws (HUD, menus)
};

struct Capture : GfxExecutor {
    std::vector<CapturedDraw> draws;
    std::vector<GfxCommand> worlds;              // one for each world drawn: its marker, with what was set for it
    bool dustVolume = false;                     // answer that dust volumes can be drawn, and keep their lobes
    std::vector<GfxDustLobe> lobes;
    float streak = -1, focus = -1, vapor = -1;   // last values fed, -1 for none since Forget
    int suppressed = -1;
    int bloom = -1, bloomAmount = -1, fog = -1, fogAmount = -1, blur = -1, rays = -1;   // -1: never set
    int grade[4] = {-1, -1, -1, -1};              // the last colour grade set, whether or not a world was drawn with it
    int cleared = 0;                              // Gfx_ClearSpeedEffects calls

    static Capture *Install()
    {
        Capture *c = new Capture;
        Gfx_UseExecutor(c);
        return c;
    }
    void Take() { draws.clear(); worlds.clear(); Gfx_Present(FALSE); }
    void Forget() { streak = focus = vapor = -1; cleared = 0; suppressed = -1; }

    bool SetVideoMode(int, int, bool) override { return true; }
    void SetFullscreen(bool) override {}
    bool SupportsDustVolume() override { return dustVolume; }
    void DestroyTexture(GfxTexture *) override {}
    void ReadTexture(GfxTexture *) override {}
    void SetBloom(BOOL on, int amount) override { bloom = on; bloomAmount = amount; }
    void SetPostFog(BOOL on, int amount, int) override { fog = on; fogAmount = amount; }
    void SetDepthOfField(BOOL on, int, int, int) override { blur = on; }
    void SetColorGrading(int temperature, int tint, int saturation, int contrast) override
    {
        grade[0] = temperature; grade[1] = tint; grade[2] = saturation; grade[3] = contrast;
    }
    void SetGodRays(BOOL on, int) override { rays = on; }
    void SetSpeedStreak(float v) override { streak = v; }
    void SetSpeedFocus(float v) override { focus = v; }
    void SetVaporTrail(float v) override { vapor = v; }
    void SetSpeedEffectsSuppressed(bool v) override { suppressed = v; }
    void ClearSpeedEffects() override { cleared++; }
    void Execute(GfxFrame &frame, std::vector<GfxTexture *> &, GfxReadback &, bool, bool, bool) override
    {
        lobes.insert(lobes.end(), frame.dustLobes.begin(), frame.dustLobes.end());
        bool ended = false;
        for (const GfxCommand &c : frame.commands) {
            if (c.type == GFX_CMD_WORLD_END) { ended = true; worlds.push_back(c); }
            if (c.type != GFX_CMD_DRAW) continue;
            CapturedDraw d;
            d.state = frame.states[c.state];
            d.transformed = c.transformed;
            d.afterWorld = ended;
            const uint32_t count = c.firstIndex == ~0u ? c.vertexCount : c.indexCount;
            if (c.transformed && !c.buffer)
                for (uint32_t i = 0; i < count; i++) {
                    GfxTLVertex v;
                    const uint32_t at = c.firstIndex == ~0u ? i : frame.indices[c.firstIndex + i];
                    memcpy(&v, frame.vertices.data() + c.firstVertexByte + at * sizeof v, sizeof v);
                    d.flat.push_back(v);
                }
            if (!c.transformed) {
                const GfxVertex *from = c.buffer ? Gfx_PeekVertexBuffer(c.buffer, c.firstVertexByte / sizeof(GfxVertex), c.vertexCount)
                                                 : (const GfxVertex *)(frame.vertices.data() + c.firstVertexByte);
                for (uint32_t i = 0; from && i < count; i++) {
                    GfxVertex v;
                    memcpy(&v, from + (c.firstIndex == ~0u ? i : frame.indices[c.firstIndex + i]), sizeof v);
                    d.vertices.push_back(v);
                }
            }
            draws.push_back(d);
        }
    }
};
