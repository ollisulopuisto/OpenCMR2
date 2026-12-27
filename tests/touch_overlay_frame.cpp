// The driving pads reach the screen: real gfx_core and touch_overlay, calls in the order the game makes them.
// RallyData_DrawRaceViews sets the race-world flag, draws the world, ends it and clears the flag again before the HUD
// and the present. A check on the flag itself at the present never drew a pad on any device.
#include "port/gfx.h"
#include "port/input.h"
#include "render/gfx_internal.h"
#include <algorithm>
#include <cmath>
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
static TouchPadView held;
void Input_SetTouchPicture(int w, int h, BOOL) { pictureW = w; pictureH = h; }
int Input_TouchOverlayActive(void) { return padsActive; }
// A held pad and an idle pause button on a 2360 x 1640 screen.
int Input_GetTouchPads(TouchPadView *pads, int maxPads, int *w, int *h)
{
    CHECK(maxPads >= 6);   // two rails or four classic pads, and four buttons
    *w = 2360; *h = 1640;
    std::memset(pads, 0, sizeof(*pads) * maxPads);
    pads[0].active = 1; pads[0].kind = 6;
    pads[0].anchorX = pads[0].currentX = 107; pads[0].anchorY = pads[0].currentY = 107;
    pads[0].radiusX = pads[0].radiusY = 74;
    pads[1] = held;
    return 2;
}
static TouchPadView Pad(int kind, float x, float y, float cross)
{
    TouchPadView p = {};
    p.active = p.pressed = 1; p.kind = kind; p.anchorX = 500; p.anchorY = 1100; p.currentX = x; p.currentY = y;
    p.radiusX = p.radiusY = 148; p.travel = 123; p.cross = cross;
    return p;
}

struct Quad { float x0, y0, x1, y1; bool blended, depthTest; int texture; unsigned alpha; };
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
            float x0 = v[0].sx, x1 = x0, y0 = v[0].sy, y1 = y0;
            for (int i = 1; i < 4; i++) {
                x0 = std::min(x0, v[i].sx); x1 = std::max(x1, v[i].sx); y0 = std::min(y0, v[i].sy); y1 = std::max(y1, v[i].sy);
            }
            afterWorld.push_back({x0, y0, x1, y1, s.alphaBlend != 0, s.depthTest != 0, s.stages[0].texture != nullptr, v[0].color >> 24});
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
    // Steering right without braking: button, rail in three parts, how far, arrow, knob. On top of the world, blended,
    // not hidden by its depth.
    held = Pad(0, 600, 1130, 0);
    Frame(true);
    CHECK(beforeWorld == 0 && afterWorld.size() == 7);
    for (const Quad &q : afterWorld) CHECK(q.blended && !q.depthTest && q.texture);
    auto near = [](float a, float b) { return std::fabs(a - b) < 0.6f; };
    auto middle = [](const Quad &q, float x, float y) { return std::fabs((q.x0 + q.x1) / 2 - x) < 0.6f && std::fabs((q.y0 + q.y1) / 2 - y) < 0.6f; };
    // The rail lies across, stays where the thumb landed and reaches past full lock on both sides.
    CHECK(near(500 - afterWorld[1].x0, afterWorld[3].x1 - 500) && afterWorld[1].x0 < 500 - 123 && near(afterWorld[1].x1, afterWorld[2].x0) && near(afterWorld[2].x1, afterWorld[3].x0));
    CHECK(near((afterWorld[2].y0 + afterWorld[2].y1) / 2, 1100) && afterWorld[2].y1 - afterWorld[2].y0 < 80);
    // The arrow points down from the rail where the thumb is along it, faint; the knob is under the thumb.
    const Quad rest = afterWorld[5];
    CHECK(near((rest.x0 + rest.x1) / 2, 600) && near(rest.y0, 1100) && rest.y1 > 1200 && rest.alpha < 50);
    CHECK(middle(afterWorld[6], 600, 1130));
    // Braking lights it, by how much.
    held = Pad(0, 600, 1180, .5f); Frame(true); const Quad half = afterWorld[5];
    held = Pad(0, 600, 1230, 1); Frame(true); const Quad full = afterWorld[5];
    CHECK(half.alpha > rest.alpha + 40 && full.alpha > half.alpha + 40 && near(full.y0, 1100) && full.y1 > half.y1);
    // The pedals' rail stands up, with an arrow to either side of the knob; the handbrake lights the one it is pulled to.
    held = Pad(1, 500, 1000, 0); Frame(true);
    CHECK(afterWorld.size() == 8 && near(1100 - afterWorld[1].y0, afterWorld[3].y1 - 1100) && afterWorld[2].x1 - afterWorld[2].x0 < 80);
    CHECK(near(afterWorld[5].x1, 500) && near(afterWorld[6].x0, 500) && near((afterWorld[5].y0 + afterWorld[5].y1) / 2, 1000));
    CHECK(afterWorld[5].alpha < 50 && afterWorld[5].alpha == afterWorld[6].alpha && middle(afterWorld[7], 500, 1000));
    held = Pad(1, 580, 1000, 1); Frame(true);
    CHECK(afterWorld[5].alpha < 50 && afterWorld[6].alpha > 180);
    held = Pad(1, 420, 1000, -1); Frame(true);
    CHECK(afterWorld[5].alpha > 180 && afterWorld[6].alpha < 50);
    held = Pad(0, 600, 1130, 0);
    // Steering alone is a rail without the brake's arrow. The pedals: four sectors, the gas and, held, the thumb.
    held = Pad(10, 600, 1100, 0); Frame(true);
    CHECK(afterWorld.size() == 6 && near(500 - afterWorld[1].x0, afterWorld[3].x1 - 500) && middle(afterWorld[5], 600, 1100));
    const unsigned bright = afterWorld[1].alpha;
    held.pressed = 0; held.currentX = 500; Frame(true);           // at rest: the rail alone, fainter
    CHECK(afterWorld.size() == 4 && afterWorld[1].alpha + 40 < bright);
    held = Pad(11, 500, 1100, 0); held.pressed = 0; Frame(true);
    CHECK(afterWorld.size() == 6);
    for (int i = 1; i <= 5; i++) CHECK(afterWorld[i].alpha < 60);
    // Which are lit: sectors right, down, left, up, then the gas.
    const bool lit[5][5] = {{0, 0, 0, 0, 1}, {0, 1, 0, 0, 0}, {0, 0, 1, 0, 1}, {0, 0, 0, 1, 0}, {1, 0, 0, 0, 1}};
    for (int sector = 0; sector < 5; sector++) {
        held = Pad(11, 520, 1120, 0); held.sector = sector; Frame(true);
        CHECK(afterWorld.size() == 7 && middle(afterWorld[6], 520, 1120));
        for (int i = 0; i < 5; i++) CHECK((afterWorld[i + 1].alpha > 180) == lit[sector][i]);
    }
    // The flicks. The pedal thumb: handbrake above, gas in the middle, brake below, lit one at a time.
    const int says[3] = {2, 4, 1};
    for (int on = 0; on < 3; on++) {
        held = Pad(12, 500, 1100, 0); held.sector = says[on]; Frame(true);
        CHECK(afterWorld.size() == 4 && afterWorld[1].y1 < 1100 && middle(afterWorld[2], 500, 1100) && afterWorld[3].y0 > 1100);
        for (int i = 0; i < 3; i++) CHECK((afterWorld[i + 1].alpha > 180) == (i == on));
    }
    // The steering thumb: the line between the keys, straight under the bar and past the thumb; the bar, lit from its middle to the side the wheel is turned to, and the knob at the end of that.
    for (float turn : {-.5f, 0.f, 1.f}) {
        held = Pad(12, 500, 1100, turn); held.sector = 8; Frame(true);
        CHECK(afterWorld.size() == (turn != 0 ? 5u : 4u));
        const Quad line = afterWorld[1];
        CHECK(near((line.x0 + line.x1) / 2, 500) && line.x1 - line.x0 < 25 && line.y1 > 1100 + 400 && line.alpha > 40 && line.alpha < 80);
        CHECK(middle(afterWorld[2], 500, 1100) && near(afterWorld[2].x1 - afterWorld[2].x0, 2 * 123) && afterWorld[2].alpha < 60);
        if (turn != 0) CHECK(near(afterWorld[3].x1 - afterWorld[3].x0, 123 * std::fabs(turn)) && afterWorld[3].alpha > 180);
        CHECK(middle(afterWorld.back(), 500 + 123 * turn, 1100) && afterWorld.back().alpha > 180);
    }
    held.pressed = 0; Frame(true);
    CHECK(afterWorld.back().alpha < 60);
    held = Pad(0, 600, 1130, 0);
    // Not on menus and movies, not on the menu frame after a race frame, and back with the next race frame.
    // The menus still learn where the picture is: their gestures need it.
    pictureW = pictureH = 0;
    Frame(false); CHECK(afterWorld.empty() && pictureW == 2360 && pictureH == 1640);
    Frame(true); CHECK(afterWorld.size() == 7);
    padsActive = 0; Frame(true); CHECK(afterWorld.empty());
    std::puts("touch_overlay_frame ok");
}
