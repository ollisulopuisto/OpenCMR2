#include "touch_overlay.h"

#include "platform/platform.h"
#include "port/gfx.h"
#include "port/input.h"

#include <math.h>
#include <string.h>
#include <string.h>

// ---- recording -------------------------------------------------------------

static GfxTexture *s_ring;
static GfxTexture *s_dot;
static GfxTexture *s_rail[2];
static GfxTexture *s_arrow;
static GfxTexture *s_sector, *s_disc;
static GfxTexture *s_button[4];

static void FillPause(unsigned char *out, int size) { TouchOverlay_FillButtonBGRA(out, size, 0); }
static void FillCamera(unsigned char *out, int size) { TouchOverlay_FillButtonBGRA(out, size, 1); }
static void FillGearUp(unsigned char *out, int size) { TouchOverlay_FillButtonBGRA(out, size, 2); }
static void FillGearDown(unsigned char *out, int size) { TouchOverlay_FillButtonBGRA(out, size, 3); }

static void FillSteerRail(unsigned char *out, int size) { TouchOverlay_FillRailBGRA(out, size, false); }
static void FillPedalRail(unsigned char *out, int size) { TouchOverlay_FillRailBGRA(out, size, true); }

static GfxTexture *MakeTexture(void (*fill)(unsigned char *, int), int size, int wide = 1)
{
    GfxTexture *texture = Gfx_CreateTexture(size * wide, size, GFX_FORMAT_BGRA8, 1, 0);
    if (texture == NULL)
        return NULL;
    unsigned char *contiguous = new unsigned char[size * wide * size * 4];
    fill(contiguous, size);
    GfxLockedRect locked;
    if (!Gfx_LockTexture(texture, 0, 0, &locked)) {
        delete[] contiguous;
        Gfx_DestroyTexture(texture);
        return NULL;
    }
    for (int y = 0; y < size; y++)
        memcpy((unsigned char *)locked.pixels + y * locked.pitch, contiguous + y * size * wide * 4, size * wide * 4);
    Gfx_UnlockTexture(texture, 0, 0);
    delete[] contiguous;
    return texture;
}

// A quad from point `from` to `to`, `half` wide to either side, showing the texture's columns u0..u1 along it.
static void DrawStrip(GfxTexture *texture, const float from[2], const float to[2], float half, float u0, float u1, DWORD color)
{
    const float dx = to[0] - from[0], dy = to[1] - from[1], length = sqrtf(dx * dx + dy * dy);
    if (length <= 0.0f)
        return;
    const float nx = -dy / length * half, ny = dx / length * half;
    const float *ends[2] = {from, to};
    GfxTLVertex v[4];
    for (int i = 0; i < 4; i++) {
        const float *p = ends[i & 1], side = i < 2 ? -1.0f : 1.0f;
        v[i].sx = p[0] + side * nx;
        v[i].sy = p[1] + side * ny;
        v[i].sz = 0.0f;
        v[i].rhw = 1.0f;
        v[i].color = color;
        v[i].specular = 0;
        v[i].tu = i & 1 ? u1 : u0;
        v[i].tv = i < 2 ? 0.0f : 1.0f;
    }
    const WORD indices[6] = {0, 1, 2, 2, 1, 3};
    Gfx_SetTexture(0, texture);
    Gfx_DrawIndexedPrimitiveTL(GFX_TRIANGLELIST, v, 4, indices, 6);
}

static DWORD Alpha(DWORD rgb, float alpha) { return (DWORD)(alpha * 255.0f + 0.5f) << 24 | rgb; }

// One floating pad: the rail stays where the thumb landed, the knob and its arrows follow the thumb.
static void DrawRailPad(const TouchPadView *pad, const float anchor[4])
{
    const bool pedals = pad->kind == 1;
    GfxTexture *&rail = s_rail[pedals ? 1 : 0];
    if (rail == NULL)
        rail = MakeTexture(pedals ? FillPedalRail : FillSteerRail, 64, 2);
    if (s_arrow == NULL)
        s_arrow = MakeTexture(TouchOverlay_FillArrowBGRA, 64);
    if (rail == NULL || s_arrow == NULL)
        return;
    const float scale = pad->radiusX > 0.0f ? anchor[2] / pad->radiusX : 1.0f;
    const float unit = anchor[2];                       // the pad's radius, 0.09 of the short edge
    const float thick = 0.22f * unit, knob = 0.40f * unit; // the dot fades out over its last part
    const float reach = pad->travel * scale + 0.33f * unit;
    const float ax = pedals ? 0.0f : 1.0f, ay = pedals ? 1.0f : 0.0f;
    const float kx = anchor[0] + (pad->currentX - pad->anchorX) * scale;
    const float ky = anchor[1] + (pad->currentY - pad->anchorY) * scale;

    // The rail: two round ends and the stretch between them.
    const float at[4] = {-reach, -reach + thick, reach - thick, reach};
    const float u[4] = {0.0f, 0.25f, 0.75f, 1.0f};
    for (int i = 0; i < 3; i++) {
        const float from[2] = {anchor[0] + ax * at[i], anchor[1] + ay * at[i]};
        const float to[2] = {anchor[0] + ax * at[i + 1], anchor[1] + ay * at[i + 1]};
        DrawStrip(rail, from, to, thick, i == 1 ? 0.5f : u[i], i == 1 ? 0.5f : u[i + 1], pad->pressed ? 0xC0FFFFFF : 0x70FFFFFF);
    }
    if (!pad->pressed)
        return;
    // How far along: green up, red down, white to the sides.
    const float along = pedals ? ky - anchor[1] : kx - anchor[0];
    const float middle[2] = {anchor[0], anchor[1]};
    const float end[2] = {anchor[0] + ax * along, anchor[1] + ay * along};
    DrawStrip(s_dot, middle, end, 0.7f * thick, 0.5f, 0.5f, !pedals ? 0x50FFFFFF : along < 0.0f ? 0xA050DC5A : 0xA0F05A50);
    // The arrows start on the rail where the knob is along it. Hardly there until they are used.
    for (int side = pedals ? -1 : 1; side <= 1 && pad->kind != 10; side += 2) {
        float used = pad->cross * side;
        used = used < 0.0f ? 0.0f : used > 1.0f ? 1.0f : used;
        const float length = (1.0f + 0.45f * used) * unit;
        const float dx = pedals ? (float)side : 0.0f, dy = pedals ? 0.0f : 1.0f;
        const float tip[2] = {end[0] + dx * length, end[1] + dy * length};
        DrawStrip(s_arrow, end, tip, 0.33f * unit, 0.0f, 1.0f, Alpha(pedals ? 0xFFB428 : 0xF04038, 0.14f + 0.66f * used));
    }
    const float left[2] = {kx - knob, ky}, right[2] = {kx + knob, ky};
    DrawStrip(s_dot, left, right, knob, 0.0f, 1.0f, 0xD0FFFFFF);
}

// A square sprite turned clockwise by `degrees`.
static void DrawTurned(GfxTexture *texture, float cx, float cy, float half, float degrees, DWORD color)
{
    const float a = degrees / 57.29578f, dx = cosf(a) * half, dy = sinf(a) * half;
    const float from[2] = {cx - dx, cy - dy}, to[2] = {cx + dx, cy + dy};
    DrawStrip(texture, from, to, half, 0.0f, 1.0f, color);
}

// The gas in the middle and a sector on each side. What is on is bright: the middle too when the sector keeps the gas.
static void DrawSectors(const TouchPadView *pad, const float at[4])
{
    if (s_sector == NULL)
        s_sector = MakeTexture(TouchOverlay_FillSectorBGRA, 256);
    if (s_disc == NULL)
        s_disc = MakeTexture(TouchOverlay_FillDiscBGRA, 128);
    if (s_sector == NULL || s_disc == NULL)
        return;
    const float rest = pad->pressed ? 0.22f : 0.14f, lit = 0.85f;
    static const struct { int sector; float degrees; DWORD rgb; } sides[4] = {
        {4, 0.0f, 0xFFB428}, {1, 90.0f, 0xF04038}, {2, 180.0f, 0xF04038}, {3, 270.0f, 0xFFB428}};
    for (const auto &side : sides)
        DrawTurned(s_sector, at[0], at[1], at[2], side.degrees, Alpha(side.rgb, pad->pressed && pad->sector == side.sector ? lit : rest));
    const bool gas = pad->pressed && pad->sector != 1 && pad->sector != 3;
    DrawTurned(s_disc, at[0], at[1], at[2] * 0.40f, 0.0f, Alpha(0x50DC5A, gas ? lit : rest));
    if (pad->pressed) {
        const float scale = pad->radiusX > 0.0f ? at[2] / pad->radiusX : 1.0f;
        DrawTurned(s_dot, at[0] + (pad->currentX - pad->anchorX) * scale, at[1] + (pad->currentY - pad->anchorY) * scale,
                   0.24f * at[2], 0.0f, 0xB0FFFFFF);
    }
}

// The keys. Steering thumb: the line between its two arrow keys, and a level bar over it, lit from there as far as the wheel is turned. The other thumb: gas,
// the handbrake above it (a push up), the brake below it (a pull down).
static void DrawFlick(const TouchPadView *pad, const float at[4])
{
    if (s_disc == NULL)
        s_disc = MakeTexture(TouchOverlay_FillDiscBGRA, 128);
    if (s_rail[1] == NULL)
        s_rail[1] = MakeTexture(FillPedalRail, 64, 2);
    if (s_disc == NULL || s_rail[1] == NULL)
        return;
    const float unit = at[2], reach = pad->radiusX > 0.0f ? pad->travel * at[2] / pad->radiusX : unit;
    const float rest = pad->pressed ? 0.22f : 0.14f, lit = 0.9f;
    if (pad->sector & 8) {
        const float turn = pad->cross < -1.0f ? -1.0f : pad->cross > 1.0f ? 1.0f : pad->cross;
        const float left[2] = {at[0] - reach, at[1]}, right[2] = {at[0] + reach, at[1]}, middle[2] = {at[0], at[1]}, end[2] = {at[0] + reach * turn, at[1]};
        // Down past the thumb, so that the line shows on both sides of it.
        const float top[2] = {at[0], at[1] - 0.3f * unit}, foot[2] = {at[0], at[1] + 4.0f * unit};
        DrawStrip(s_disc, top, foot, 0.07f * unit, 0.5f, 0.5f, Alpha(0xFFFFFF, 0.22f));
        DrawStrip(s_disc, left, right, 0.16f * unit, 0.5f, 0.5f, Alpha(0xFFFFFF, rest));
        if (turn != 0.0f)
            DrawStrip(s_disc, middle, end, 0.16f * unit, 0.5f, 0.5f, Alpha(0xFFFFFF, lit));
        DrawTurned(s_disc, end[0], end[1], 0.24f * unit, 0.0f, Alpha(0xFFFFFF, pad->pressed ? lit : rest));
        return;
    }
    DrawTurned(s_disc, at[0], at[1] - 0.80f * unit, 0.28f * unit, 0.0f, Alpha(0xFFB428, pad->sector & 2 ? lit : rest));
    DrawTurned(s_disc, at[0], at[1], 0.34f * unit, 0.0f, Alpha(0x50DC5A, pad->sector & 4 ? lit : rest));
    DrawTurned(s_disc, at[0], at[1] + 0.80f * unit, 0.28f * unit, 0.0f, Alpha(0xF04038, pad->sector & 1 ? lit : rest));
}

static void DrawSpriteQuad(GfxTexture *texture, float cx, float cy, float rx, float ry, DWORD color)
{
    GfxTLVertex v[4];
    const float uvs[4][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};
    const float xs[4] = {cx - rx, cx + rx, cx - rx, cx + rx};
    const float ys[4] = {cy - ry, cy - ry, cy + ry, cy + ry};
    for (int i = 0; i < 4; i++) {
        v[i].sx = xs[i];
        v[i].sy = ys[i];
        v[i].sz = 0.0f;
        v[i].rhw = 1.0f;
        v[i].color = color;
        v[i].specular = 0;
        v[i].tu = uvs[i][0];
        v[i].tv = uvs[i][1];
    }
    const WORD indices[6] = {0, 1, 2, 2, 1, 3};
    Gfx_SetTexture(0, texture);
    Gfx_DrawIndexedPrimitiveTL(GFX_TRIANGLELIST, v, 4, indices, 6);
}

void TouchOverlay_RecordFrame(int contentW, int contentH, bool stretch)
{
    if (!Input_TouchOverlayActive())
        return;
    TouchPadView views[8]; // four classic pads or two rails, and four buttons
    int windowW = 0, windowH = 0;
    int padCount = Input_GetTouchPads(views, 8, &windowW, &windowH);
    if (padCount == 0)
        return;
    if (windowW <= 0 || windowH <= 0 || contentW <= 0 || contentH <= 0)
        return;
    if (s_ring == NULL)
        s_ring = MakeTexture(TouchOverlay_FillRingBGRA, 128);
    if (s_dot == NULL)
        s_dot = MakeTexture(TouchOverlay_FillDotBGRA, 64);
    if (s_ring == NULL || s_dot == NULL)
        return;

    // Pads arrive in drawable window pixels; the recorded frame lives in the
    // offscreen content buffer and is letterboxed by the executor's final
    // blit, so map through the same presentation rect (see the bar policy in
    // touch_overlay.h) and draw in content space.
    Gfx_PushState();
    Gfx_SetVirtualScreen(contentW, contentH);
    Gfx_SetLighting(0);
    Gfx_SetFog(0);
    Gfx_SetDepthTest(0);
    Gfx_SetDepthWrite(0);
    Gfx_SetAlphaTest(0);
    Gfx_SetAlphaBlend(1);
    Gfx_SetSrcBlend(GFX_BLEND_SRCALPHA);
    Gfx_SetDestBlend(GFX_BLEND_INVSRCALPHA);
    Gfx_SetCullMode(GFX_CULL_NONE);
    Gfx_SetStageColorOp(0, GFX_TOP_MODULATE);
    Gfx_SetStageColorArg1(0, GFX_TA_TEXTURE);
    Gfx_SetStageColorArg2(0, GFX_TA_DIFFUSE);
    Gfx_SetStageAlphaOp(0, GFX_TOP_MODULATE);
    Gfx_SetStageAlphaArg1(0, GFX_TA_TEXTURE);
    Gfx_SetStageAlphaArg2(0, GFX_TA_DIFFUSE);
    Gfx_SetStageMinFilter(0, GFX_FILTER_LINEAR);
    Gfx_SetStageMagFilter(0, GFX_FILTER_LINEAR);

    // Placeholder look (unsettled design): a faint rim at the anchor and a
    // brighter thumb dot at the live finger position.
    for (int i = 0; i < padCount; i++) {
        const TouchPadView *pad = &views[i];
        if (!pad->active)
            continue;
        // Provisional, configurable bar policy (touch_overlay.h): clamp the
        // visual to the picture edge, or hide the pad while in a bar.
        const char *policy = Platform_GetSetting("input.touch_bar_policy", "clamp");
        bool hide = strcmp(policy, "hide") == 0 || strcmp(policy, "1") == 0; // menu writes ints
        float anchor[4], current[4];
        int anchorClamped =
            TouchOverlay_MapPadToContent(pad->anchorX, pad->anchorY, pad->radiusX, pad->radiusY, windowW,
                                         windowH, contentW, contentH, stretch, anchor);
        int currentClamped =
            TouchOverlay_MapPadToContent(pad->currentX, pad->currentY, pad->radiusX * 0.4f, pad->radiusY * 0.4f,
                                         windowW, windowH, contentW, contentH, stretch, current);
        if (hide && (anchorClamped || currentClamped))
            continue;
        if (pad->kind >= 6 && pad->kind <= 9) {
            static void (*const fill[4])(unsigned char *, int) = {FillPause, FillCamera, FillGearUp, FillGearDown};
            GfxTexture *&texture = s_button[pad->kind - 6];
            if (texture == NULL)
                texture = MakeTexture(fill[pad->kind - 6], 128);
            if (texture != NULL)
                DrawSpriteQuad(texture, anchor[0], anchor[1], anchor[2], anchor[3],
                               pad->pressed ? 0xE0FFFFFF : 0x90FFFFFF);
            continue;
        }
        if (pad->kind == 12) {
            DrawFlick(pad, anchor);
            continue;
        }
        if (pad->kind == 11) {
            DrawSectors(pad, anchor);
            continue;
        }
        if (pad->kind <= 1 || pad->kind == 10) {
            DrawRailPad(pad, anchor);
            continue;
        }
        // Fixed classic pads idle at their region center; the thumb dot only
        // appears while the pad is actually held.
        bool held = pad->pressed != 0;
        DrawSpriteQuad(s_ring, anchor[0], anchor[1], anchor[2], anchor[3], held ? 0x70FFFFFF : 0x40FFFFFF);
        if (held)
            DrawSpriteQuad(s_dot, current[0], current[1], current[2], current[3], 0x90FFFFFF);
    }
    Gfx_PopState();
}
