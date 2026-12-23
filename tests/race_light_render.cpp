// Light and air in a race frame, drawn by the real renderer the argument names ("sdl_gpu" or "opengl") and read back:
// shadows, sun glare, god rays, bloom, the colour grade and (SDL_GPU only) the vapour trails. Synthetic scene, see
// race_frame_harness.h. Each effect must show where it belongs with its option on, leave the rest of the picture and
// the HUD alone, and be gone with the option off. Where an effect belongs is worked out here, not in the renderer.
#include "race_frame_harness.h"

static const WORD kQuad[6] = {0, 1, 2, 0, 2, 3};

static void Level(float x0, float x1, float y, float z0, float z1, DWORD colour)   // a horizontal rectangle at height y
{
    GfxVertex v[4] = {};
    const float xs[4] = {x0, x1, x1, x0}, zs[4] = {z0, z0, z1, z1}, us[4] = {0, 1, 1, 0};
    for (int i = 0; i < 4; i++) { v[i].x = xs[i]; v[i].y = y; v[i].z = zs[i]; v[i].u0 = us[i]; v[i].v0 = .5f; v[i].diffuse = colour; }
    Gfx_DrawIndexedPrimitive(GFX_TRIANGLELIST, v, 4, kQuad, 6);
}

static void Upright(float x0, float x1, float y0, float y1, float z, DWORD colour)   // in shares of the picture's half width and height
{
    GfxVertex v[4] = {};
    const float xs[4] = {x0, x1, x1, x0}, ys[4] = {y1, y1, y0, y0};
    for (int i = 0; i < 4; i++) { v[i].x = xs[i] * z; v[i].y = ys[i] * z; v[i].z = z; v[i].diffuse = colour; }
    Gfx_DrawIndexedPrimitive(GFX_TRIANGLELIST, v, 4, kQuad, 6);
}

static const int kHudX = 6, kHudY = 150, kHudSize = 20;
static bool InHud(int x, int y) { return x >= kHudX && x < kHudX + kHudSize && y >= kHudY && y < kHudY + kHudSize; }
static void Hud()
{
    GfxTLVertex v[4] = {};
    const float x0 = (float)kHudX, y0 = (float)kHudY, xs[4] = {x0, x0 + kHudSize, x0 + kHudSize, x0}, ys[4] = {y0, y0, y0 + kHudSize, y0 + kHudSize};
    for (int i = 0; i < 4; i++) { v[i].sx = xs[i]; v[i].sy = ys[i]; v[i].rhw = 1; v[i].color = 0xffffff00; }
    Gfx_SetDepthTest(FALSE);
    Gfx_DrawIndexedPrimitiveTL(GFX_TRIANGLELIST, v, 4, kQuad, 6);
    Gfx_SetDepthTest(TRUE);
}

static void Sun(float u, float v)   // where the picture has the sun, 0..1 from the top left; the game gives a direction
{
    Gfx_SetCloudEnvironment(0, 0, u * 2 - 1, 1 - v * 2, 1);
}

static int Difference(const Picture &a, const Picture &b, int x, int y)   // largest channel, signed: b brighter is positive
{
    const Rgb p = At(a, x, y), q = At(b, x, y);
    int worst = 0;
    for (int d : {q.r - p.r, q.g - p.g, q.b - p.b})
        if (std::abs(d) > std::abs(worst)) worst = d;
    return worst;
}

template <class Where> static int Moved(const Picture &a, const Picture &b, Where where)   // pixels that changed, of those `where` picks
{
    int n = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) n += where(x, y) && std::abs(Difference(a, b, x, y)) > 2;
    return n;
}
static int Moved(const Picture &a, const Picture &b) { return Moved(a, b, [](int, int) { return true; }); }

// ---- shadows ----

enum Caster { SLAB, SLAB_IN_A_BUFFER, LEAVES, GLASS };
static GfxTexture *leaves;          // opaque for u below a half, clear beyond
static GfxVertexBuffer *stage;
static const float kFloor = -5, kRoof = 4, kX0 = -6, kX1 = 6, kZ0 = 20, kZ1 = 30;

static void MakeLeavesAndStage()
{
    leaves = Gfx_CreateTexture(8, 8, GFX_FORMAT_BGRA8, 1, 0);
    GfxLockedRect r = {};
    Check(leaves && Gfx_LockTexture(leaves, 0, 0, &r), "test texture");
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            const DWORD c = x < 4 ? 0xff30a030 : 0x0030a030;
            memcpy((BYTE *)r.pixels + y * r.pitch + x * 4, &c, 4);
        }
    Gfx_UnlockTexture(leaves, 0, 0);
    stage = Gfx_CreateVertexBuffer(8);
    GfxVertex *v = stage ? Gfx_LockVertexBuffer(stage) : NULL;
    Check(v != NULL, "vertex buffer");
    memset(v, 0, 8 * sizeof *v);
    const float xs[4] = {kX0, kX1, kX1, kX0}, zs[4] = {kZ0, kZ0, kZ1, kZ1};
    for (int i = 0; i < 4; i++) { v[4 + i].x = xs[i]; v[4 + i].y = kRoof; v[4 + i].z = zs[i]; v[4 + i].diffuse = 0xff4060c0; }   // not at the buffer's start
    Gfx_UnlockVertexBuffer(stage);
}

static void ShadowFrame(Caster caster)
{
    BeginWorld(true, 0xff6080a0);
    Level(-70, 70, kFloor, 5.5f, 70, 0xffa0a0a0);
    if (caster == LEAVES) {
        Gfx_SetTexture(0, leaves);
        Gfx_SetStageColorOp(0, GFX_TOP_SELECTARG1);
        Gfx_SetStageAlphaOp(0, GFX_TOP_SELECTARG1);
        Gfx_SetAlphaTest(TRUE);
        Gfx_SetAlphaFunc(GFX_CMP_GREATEREQUAL);
        Gfx_SetAlphaRef(128);
    } else if (caster == GLASS) {
        Gfx_SetAlphaBlend(TRUE);
        Gfx_SetSrcBlend(GFX_BLEND_SRCALPHA);
        Gfx_SetDestBlend(GFX_BLEND_INVSRCALPHA);
    }
    if (caster == SLAB_IN_A_BUFFER) Gfx_DrawIndexedPrimitiveVB(GFX_TRIANGLELIST, stage, 4, 4, kQuad, 6);
    else Level(kX0, kX1, kRoof, kZ0, kZ1, caster == GLASS ? 0x804060c0 : 0xff4060c0);
    Gfx_SetAlphaBlend(FALSE);
    Gfx_SetAlphaTest(FALSE);
    Gfx_SetTexture(0, NULL);
    Gfx_EndWorldEffects();
    Hud();
}

// A full shadow takes 72 of the floor's 160. The floor also shadows itself faintly, in grains of up to a third of that,
// with the bias the game uses (5): counted and printed, not judged here.
// How far inside (positive) or outside the caster's shadow the floor seen in this pixel is, in world units.
static bool FloorPoint(int px, int py, float right, float *inside)
{
    const float nx = (px + .5f) / W * 2 - 1, ny = 1 - (py + .5f) / H * 2;
    if (ny > -.09f) return false;   // floor ends at 70 units
    const float z = kFloor / ny, x = nx * z;
    if (z < 6 || InHud(px, py)) return false;
    // The renderers' sun shines along (0.35, -0.8, -0.55): from the floor back up to the caster's height.
    const float up = (kRoof - kFloor) / .8f, sx = x - .35f * up, sz = z + .55f * up;
    *inside = std::fmin(std::fmin(sx - kX0, right - sx), std::fmin(sz - kZ0, kZ1 - sz));
    return true;
}

static void ShadowCase(const char *name, Caster caster, bool casts, float right)
{
    Gfx_SetShadows(0, 5);
    const Picture off = ReadFrames([&] { ShadowFrame(caster); });
    Gfx_SetShadows(1, 5);
    const Picture on = ReadFrames([&] { ShadowFrame(caster); });
    Gfx_SetShadows(0, 5);
    int dark = 0, wanted = 0, stray = 0, grain = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            float inside;
            const int d = Difference(off, on, x, y);
            if (!FloorPoint(x, y, right, &inside)) { if (InHud(x, y)) stray += d != 0; continue; }
            const bool shadow = casts && inside > 1;
            if (shadow) { wanted++; dark += d < -40; }
            else if (!casts || inside < -1) { stray += std::abs(d) > 36; grain += std::abs(d) > 2; }
        }
    printf("%s, shadow of %s: %d of %d floor pixels dark, outside it %d, faint grain on %d\n", renderer, name, dark, wanted, stray, grain);
    Check(casts ? wanted > 300 && dark == wanted : true, (std::string("the floor is dark under ") + name).c_str());
    Check(stray == 0, (std::string("and only there: ") + name).c_str());
}

// ---- sun ----

static void SkyFrame(bool race, bool wall)   // bright sky above a dark hill; `wall`: something stands before the sun
{
    BeginWorld(race, 0xffd8d0c0);
    Upright(-1.2f, 1.2f, -1.2f, .1f, 100, 0xff303830);
    if (wall) Upright(-1.2f, 1.2f, 0, 1.2f, 90, 0xffd8d0c0);   // the colour of the sky: only its depth tells
    Gfx_EndWorldEffects();
    Hud();
}

static void SunEffects()
{
    const int sunX = W * 6 / 10, sunY = H * 3 / 10;
    auto near = [&](int x, int y) { return std::hypot((float)x - sunX, (float)y - sunY) < 14; };
    Sun(.6f, .3f);
    const Picture open = ReadFrames([] { SkyFrame(true, false); }), walled = ReadFrames([] { SkyFrame(true, true); });

    Gfx_SetGodRays(TRUE, 255);
    Picture rays = ReadFrames([] { SkyFrame(true, false); });
    int lit = 0, darker = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) { lit += y > H / 2 && Difference(open, rays, x, y) > 4; darker += Difference(open, rays, x, y) < -2; }
    printf("%s, god rays: %d pixels of the hill lit\n", renderer, lit);
    Check(lit > 1000 && !darker, "god rays reach over the hill");
    Check(!Moved(open, rays, InHud), "god rays leave the HUD alone");
    Check(!Moved(walled, ReadFrames([] { SkyFrame(true, true); })), "no god rays when the sun is behind something");
    Sun(1.6f, .3f);
    Check(!Moved(open, ReadFrames([] { SkyFrame(true, false); })), "no god rays with the sun out of the picture");
    Sun(.6f, .3f);
    Gfx_SetGodRays(FALSE, 255);
    Check(!Moved(open, ReadFrames([] { SkyFrame(true, false); })), "god rays off");

    // The eye takes about a second to answer the sun. At most 8/255 brighter, so on a sky with room above it.
    options["video.sun_glare"] = 100;
    const Picture glare = ReadFrames([] { SkyFrame(true, false); }, 10, 120);
    int glow = 0, far = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) { const int d = Difference(open, glare, x, y); glow += near(x, y) && d >= 1; far += y > H * 3 / 4 && d > 2; }
    int nearPixels = 0;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) nearPixels += near(x, y);
    printf("%s, sun glare: %d of %d pixels round the sun brighter\n", renderer, glow, nearPixels);
    Check(glow > nearPixels / 3 && far == 0, "sun glare glows round the sun and not on the ground");
    Check(!Moved(open, glare, InHud), "sun glare leaves the HUD alone");
    Check(!Moved(walled, ReadFrames([] { SkyFrame(true, true); }, 5, 120)), "no glare when the sun is behind something");
    options["video.sun_glare"] = 0;
    Check(!Moved(open, ReadFrames([] { SkyFrame(true, false); })), "sun glare off");
}

// ---- bloom ----

static void LampFrame(DWORD lamp)
{
    BeginWorld(true, 0xff101418);
    Upright(-.1f, .1f, -.1f, .1f, 50, lamp);
    Gfx_EndWorldEffects();
    Hud();
}

static void Bloom()
{
    auto lamp = [](int x, int y) { return std::abs(x + .5f - W / 2) < W / 20 + 1 && std::abs(y + .5f - H / 2) < H / 20 + 1; };
    auto ring = [&](int x, int y) { return !lamp(x, y) && std::abs(x + .5f - W / 2) < W / 20 + 3 && std::abs(y + .5f - H / 2) < H / 20 + 3; };
    auto away = [](int x, int y) { return std::abs(x - W / 2) > W / 4 || std::abs(y - H / 2) > H / 4; };
    const Picture bright = ReadFrames([] { LampFrame(0xffffffff); }), dull = ReadFrames([] { LampFrame(0xff707070); });
    Gfx_SetBloom(TRUE, 255);
    const Picture glow = ReadFrames([] { LampFrame(0xffffffff); });
    int ringPixels = 0, lit = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) if (ring(x, y)) { ringPixels++; lit += Difference(bright, glow, x, y) > 4; }
    printf("%s, bloom: %d of %d pixels round the lamp lit\n", renderer, lit, ringPixels);
    Check(lit > ringPixels * 3 / 4, "bloom spreads a bright lamp");
    Check(!Moved(bright, glow, away), "bloom stays near the lamp and off the HUD");
    Check(!Moved(dull, ReadFrames([] { LampFrame(0xff707070); })), "a dull surface does not bloom");
    Gfx_SetBloom(FALSE, 255);
    Check(!Moved(bright, ReadFrames([] { LampFrame(0xffffffff); })), "bloom off");
}

// ---- colour grade ----

struct Grade { int temperature, tint, saturation, contrast; };
static void GradeFrame(Grade race, Grade after)   // the race's grade, then the menu's, as the game sets them in one frame
{
    Gfx_SetColorGrading(race.temperature, race.tint, race.saturation, race.contrast);
    BeginWorld(true, 0xff6080a0);
    Level(-70, 70, kFloor, 5.5f, 70, 0xffa07050);
    Gfx_EndWorldEffects();
    Hud();
    Gfx_SetColorGrading(after.temperature, after.tint, after.saturation, after.contrast);
}

static void Grades()
{
    const Grade none = {0, 0, 100, 100}, wet = {-60, 0, 50, 120}, warm = {60, 0, 130, 110};
    const Picture plain = ReadFrames([&] { GradeFrame(none, none); });
    const Picture asWet = ReadFrames([&] { GradeFrame(wet, wet); }), asWarm = ReadFrames([&] { GradeFrame(warm, warm); });
    auto world = [](int x, int y) { return !InHud(x, y); };
    const int size = W * H - kHudSize * kHudSize;
    Check(Moved(plain, asWet, world) > size * 9 / 10 && Moved(plain, asWarm, world) > size * 9 / 10, "the grade shows");
    const Rgb a = At(asWet, W / 2, H - 20), b = At(asWarm, W / 2, H - 20);
    Check(a.r - a.b < b.r - b.b, "a wet grade is cooler than a warm one");
    Check(!Moved(plain, asWet, InHud), "the grade leaves the HUD alone");
    Check(!Moved(asWet, ReadFrames([&] { GradeFrame(wet, warm); })), "a grade set after the world was recorded does not reach its frame");
    Check(!Moved(plain, ReadFrames([&] { GradeFrame(none, warm); })), "and does not turn one on");
    // A frame without a world in it (a menu drawn over nothing) is never graded, whatever was set last.
    auto flat = [&](Grade g) { return ReadFrames([&, g] { Gfx_SetColorGrading(g.temperature, g.tint, g.saturation, g.contrast); BeginWorld(false, 0xff6080a0); Hud(); }); };
    Check(!Moved(flat(none), flat(wet)), "no world, no grade");
    // Contrast bends the tones along a smoothstep around the middle: ends and middle stay, more than 100 % deepens.
    for (int contrast : {80, 100, 120, 150}) {
        const Picture tones = ReadFrames([&] {
            Gfx_SetColorGrading(0, 0, 100, contrast);
            BeginWorld(true, 0xff000000);
            for (int i = 0; i < 16; i++) { const DWORD t = i * 17; Upright(-1 + i / 8.f, -1 + (i + 1) / 8.f, -1.2f, 1.2f, 100, 0xff000000 | t << 16 | t << 8 | t); }
            Gfx_EndWorldEffects();
        });
        for (int i = 0; i < 16; i++) {
            const float x = i / 15.f, k = std::fmax(-1.f, std::fmin(1.f, (contrast - 100) / 50.f));
            const float expected = 255 * (x + (x * x * (3 - 2 * x) - x) * k);
            const Rgb c = At(tones, i * W / 16 + W / 32, H / 2);
            Check(std::fabs(c.r - expected) < 2.5f && c.r == c.g && c.g == c.b, "contrast bends the tones as intended");
        }
    }
    Gfx_SetColorGrading(0, 0, 100, 100);
}

// ---- everything at once ----

// Bloom, darkened corners, the speed streak and the grade hand the picture on to one another. Each must still be in it.
static void Together()
{
    auto picture = [&](bool bloom, bool corners, bool streak, bool grade) {
        Gfx_ClearSpeedEffects();
        Gfx_SetBloom(bloom, 255);
        Gfx_SetVignette(corners ? 100 : 0);
        Gfx_SetSpeedStreak(streak ? 1.f : 0.f);
        Gfx_SetColorGrading(0, 0, grade ? 0 : 100, 100);
        const Picture p = ReadFrames([] {
            BeginWorld(true, 0xff102040);
            for (int i = 0; i < 20; i++) Upright(-1 + i * .1f, -1 + (i + 1) * .1f, -1.2f, 1.2f, 100, i & 1 ? 0xff80a0d0 : 0xff102040);
            Upright(-.1f, .1f, -.1f, .1f, 50, 0xffffffff);
            Gfx_EndWorldEffects();
            Hud();
        }, streak ? 4 : 0, 120);
        return p;
    };
    options["video.speed_lines"] = 0;
    const Picture all = picture(true, true, true, true);
    auto corner = [](int x, int y) { return x < 40 && y < 30; };
    const Picture noCorners = picture(true, false, true, true), noStreak = picture(true, true, false, true), noGrade = picture(true, true, true, false), noBloom = picture(false, true, true, true);
    Check(Moved(noCorners, all, corner) > 400, "the corners darken with every other effect on");
    Check(Moved(noStreak, all) > W * H / 40, "the speed streak shows with every other effect on");
    Check(Moved(noGrade, all) > W * H / 4, "the grade shows with every other effect on");
    Check(Moved(noBloom, all) > 100, "bloom shows with every other effect on");
    for (int x = 0; x < W; x += 7) { const Rgb c = At(all, x, 20); Check(std::abs(c.r - c.g) <= 2 && std::abs(c.g - c.b) <= 2, "the grade comes last: no colour is left"); }
    Gfx_ClearSpeedEffects();
    Gfx_SetVignette(0);
    Gfx_SetBloom(FALSE, 0);
    Gfx_SetColorGrading(0, 0, 100, 100);
}

// ---- vapour trails ----

static const unsigned kCar = 3;
static void Car(float x, float z)   // 8 units high, 8 long; its top corners shed the trails
{
    const float x0 = x - 4, x1 = x + 4, y0 = -5, y1 = 3, z0 = z - 2, z1 = z + 2;
    GfxVertex v[8] = {};
    for (int i = 0; i < 8; i++) { v[i].x = i & 1 ? x1 : x0; v[i].y = i & 2 ? y1 : y0; v[i].z = i & 4 ? z1 : z0; v[i].diffuse = 0xff902020; }
    const WORD index[] = {0, 2, 3, 0, 3, 1, 4, 6, 7, 4, 7, 5, 0, 2, 6, 0, 6, 4, 1, 3, 7, 1, 7, 5, 2, 3, 7, 2, 7, 6};
    Gfx_SetObjectId(kCar);
    Gfx_DrawIndexedPrimitive(GFX_TRIANGLELIST, v, 8, index, 30);
    Gfx_SetObjectId(0);
}

static void DriveFrame(float x, float z)
{
    Gfx_SetPlayerObject(kCar);
    BeginWorld(true, 0xff000000);
    Upright(-1.2f, 1.2f, -1.2f, 1.2f, 800, 0xff202830);
    Car(x, z);
    Gfx_EndWorldEffects();
    Hud();
}

static Picture Drive(float strength, bool jump)   // to the right across the picture; `jump`: then set down elsewhere, as after a restart
{
    Gfx_ClearVaporTrail();
    Gfx_SetVaporTrail(strength);
    for (int i = 0; i < 60; i++) { DriveFrame(-14 + i * .4f, jump ? 400.f : 20.f); Gfx_Present(FALSE); SDL_Delay(16); }
    // A few frames where it stopped, until the picture is delivered. A trail lasts 0.8 s.
    return ReadFrames([] { DriveFrame(-14 + 59 * .4f, 20); });
}

static void VapourTrails()
{
    const Picture none = Drive(0, false), trail = Drive(1, false), jumped = Drive(1, true);
    const float stop = -14 + 59 * .4f;
    const int nearRear = (int)((1 + (stop - 4) / 18) * W / 2), farRear = (int)((1 + (stop - 4) / 22) * W / 2);   // the car's rear corners in the picture
    const int behind = Moved(none, trail, [&](int x, int) { return x < farRear; }), ahead = Moved(none, trail, [&](int x, int) { return x > nearRear + 4; });
    printf("%s, vapour trails: %d pixels behind the car, %d ahead of its rear\n", renderer, behind, ahead);
    Check(behind > 60, "vapour trails behind a moving car");
    Check(ahead == 0, "and nowhere else");
    Check(!Moved(none, jumped, [&](int x, int) { return x < farRear - 3; }), "no trail across a jump");
    Gfx_ClearVaporTrail();
    Gfx_SetPlayerObject(0);
}

int main(int argc, char **argv)
{
    if (int code = OpenRenderer(argc, argv, "race light")) return code;
    MakeLeavesAndStage();
    const bool gpu = !strcmp(renderer, "sdl_gpu");
    if (gpu) {   // OpenGL draws no shadow at all: its light looks the wrong way (gfx_gl.cpp, BuildLightMatrices). See HANDOFF.
        ShadowCase("a slab", SLAB, true, kX1);
        ShadowCase("stage geometry", SLAB_IN_A_BUFFER, true, kX1);
        ShadowCase("leaves with holes", LEAVES, true, (kX0 + kX1) / 2);
        ShadowCase("a pane of glass", GLASS, false, kX1);
    }
    SunEffects();
    Bloom();
    Grades();
    if (gpu) Together();                                 // OpenGL has no darkened corners
    if (gpu) VapourTrails();   // OpenGL has none
    return CloseRenderer("race light");
}
