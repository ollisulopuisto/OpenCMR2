// The driving pads reach the screen: real gfx_core and touch_overlay, calls in the order the game makes them.
// RallyData_DrawRaceViews sets the race-world flag, draws the world, ends it and clears the flag again before the HUD
// and the present. A check on the flag itself at the present never drew a pad on any device.
#include "port/gfx.h"
#include "port/input.h"
#include "render/gfx_internal.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

static int padsActive = 1;
extern "C" double Sys_GetTicksPrecise(void) { return 0; }
extern "C" DWORD Sys_GetTicks() { return 0; }
extern "C" void Sys_GetDesktopSize(int *w, int *h) { *w = 1180; *h = 820; }
extern "C" void Sys_Log(const char *, ...) {}
extern "C" int Sys_GetOption(const char *, int fallback) { return fallback; }
int Platform_GetSettingInt(const char *, int value) { return value; }
const char *Platform_GetSetting(const char *, const char *value) { return value; }
static int pictureW, pictureH;
void Input_SetTouchPicture(int w, int h, BOOL) { pictureW = w; pictureH = h; }
int Input_TouchOverlayActive(void) { return padsActive; }
// A held driving circle and an idle pause button on a 2360 x 1640 screen.
int Input_GetTouchPads(TouchPadView *pads, int maxPads, int *w, int *h)
{
    CHECK(maxPads >= 6);   // two circles or four classic pads, and four buttons
    *w = 2360; *h = 1640;
    std::memset(pads, 0, sizeof(*pads) * maxPads);
    pads[0].active = 1; pads[0].kind = 6;
    pads[0].anchorX = pads[0].currentX = 107; pads[0].anchorY = pads[0].currentY = 107;
    pads[0].radiusX = pads[0].radiusY = 74;
    pads[1].active = pads[1].pressed = 1; pads[1].kind = 0;
    pads[1].anchorX = 500; pads[1].anchorY = 1100; pads[1].currentX = 560; pads[1].currentY = 1000;
    pads[1].radiusX = pads[1].radiusY = 197;
    return 2;
}

struct Quad { float x0, y0, x1, y1; bool blended, depthTest; int texture; };
static std::vector<Quad> afterWorld;
static int beforeWorld;
struct CaptureExecutor : GfxExecutor {
    bool SetVideoMode(int, int, bool) override { return true; }
    void SetFullscreen(bool) override {}
    void Execute(GfxFrame &frame, std::vector<GfxTexture *> &, GfxReadback &, bool, bool, bool) override {
        afterWorld.clear(); beforeWorld = 0;
        bool ended = false;
        for (const auto &c : frame.commands) {
            if (c.type == GFX_CMD_WORLD_END) ended = true;
            if (c.type != GFX_CMD_DRAW) continue;
            if (!ended) { beforeWorld++; continue; }
            const GfxDrawState &s = frame.states[c.state];
            const GfxTLVertex *v = (const GfxTLVertex *)(frame.vertices.data() + c.firstVertexByte);
            CHECK(c.transformed && c.vertexCount == 4);
            afterWorld.push_back({v[0].sx, v[0].sy, v[3].sx, v[3].sy, s.alphaBlend != 0, s.depthTest != 0, s.stages[0].texture != nullptr});
        }
    }
    void DestroyTexture(GfxTexture *) override {}
    void ReadTexture(GfxTexture *) override {}
};
GfxExecutor *Gfx_CreateGpuExecutor() { return new CaptureExecutor; }

static void Frame(bool race)
{
    Gfx_Clear(GFX_CLEAR_TARGET | GFX_CLEAR_ZBUFFER, 0, 1.0f);
    if (race) {
        Gfx_SetRaceWorld(TRUE);
        Gfx_EndWorldEffects();
        Gfx_SetRaceWorld(FALSE);   // before the HUD, as in RallyData.cpp
    } else {
        Gfx_EndWorldEffects();
    }
    Gfx_Present(FALSE);
}

int main()
{
    CHECK(Gfx_SetVideoMode(2360, 1640, FALSE));
    Frame(true);
    // Button; ring and thumb dot of the circle. On top of the world, blended, not hidden by its depth.
    CHECK(beforeWorld == 0 && afterWorld.size() == 3);
    for (const Quad &q : afterWorld) CHECK(q.blended && !q.depthTest && q.texture);
    const Quad &ring = afterWorld[1], &dot = afterWorld[2];
    CHECK(ring.x0 == 500 - 197 && ring.x1 == 500 + 197 && ring.y0 == 1100 - 197 && ring.y1 == 1100 + 197);
    CHECK((dot.x0 + dot.x1) / 2 == 560 && (dot.y0 + dot.y1) / 2 == 1000);   // under the thumb
    // Not on menus and movies, not on the menu frame after a race frame, and back with the next race frame.
    // The menus still learn where the picture is: their gestures need it.
    pictureW = pictureH = 0;
    Frame(false); CHECK(afterWorld.empty() && pictureW == 2360 && pictureH == 1640);
    Frame(true); CHECK(afterWorld.size() == 3);
    padsActive = 0; Frame(true); CHECK(afterWorld.empty());
    std::puts("touch_overlay_frame ok");
}
