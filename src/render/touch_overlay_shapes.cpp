#include "touch_overlay.h"
#include "presentation.h"

#include <math.h>

// ---- generated shapes (pure, unit-tested) ---------------------------------

static unsigned char SmoothStep(float lo, float hi, float v)
{
    if (v <= lo)
        return 0;
    if (v >= hi)
        return 255;
    float t = (v - lo) / (hi - lo);
    t = t * t * (3.0f - 2.0f * t);
    return (unsigned char)(t * 255.0f + 0.5f);
}

void TouchOverlay_FillRingBGRA(unsigned char *out, int size)
{
    // Band centred at 82% of the half-size, feathered over 6% either side.
    const float rim = 0.82f, feather = 0.06f;
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float nx = (x + 0.5f) / size * 2.0f - 1.0f;
            float ny = (y + 0.5f) / size * 2.0f - 1.0f;
            float r = sqrtf(nx * nx + ny * ny);
            float rise = SmoothStep(rim - feather, rim, r);
            float fall = 255 - SmoothStep(rim, rim + feather, r);
            float a = rise * fall / 255.0f; // product normalized: no u8 overflow at the peak
            unsigned char *px = out + (y * size + x) * 4;
            px[0] = px[1] = px[2] = 255;
            px[3] = (unsigned char)a;
        }
    }
}

void TouchOverlay_FillDotBGRA(unsigned char *out, int size)
{
    // Solid to 55% of the half-size, feathered to zero at 90%.
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float nx = (x + 0.5f) / size * 2.0f - 1.0f;
            float ny = (y + 0.5f) / size * 2.0f - 1.0f;
            float r = sqrtf(nx * nx + ny * ny);
            unsigned char a = 255 - SmoothStep(0.55f, 0.9f, r);
            unsigned char *px = out + (y * size + x) * 4;
            px[0] = px[1] = px[2] = 255;
            px[3] = a;
        }
    }
}


void TouchOverlay_FillRailBGRA(unsigned char *out, int height, bool pedals)
{
    const int width = height * 2;
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            int rim = 0, body = 0, sign = 0;
            for (int s = 0; s < 16; s++) {
                // -1..1 across; along from the nearer end's round middle, outwards positive
                float ny = (y + ((s >> 2) + 0.5f) / 4.0f) / height * 2.0f - 1.0f;
                float nx = (x + ((s & 3) + 0.5f) / 4.0f) / height * 2.0f;
                float along = nx < 2.0f ? 1.0f - nx : nx - 3.0f;
                float r = along > 0.0f ? sqrtf(along * along + ny * ny) : fabsf(ny);
                body += r <= 0.86f;
                rim += r > 0.86f && r <= 0.98f;
                sign += along >= -0.25f && along <= 0.55f && fabsf(ny) <= (0.55f - along) * 0.62f;
            }
            const bool first = x < height;
            const float k = sign / 16.0f;
            const float b = pedals ? (first ? 110.0f : 80.0f) : 255.0f;
            const float g = pedals ? (first ? 220.0f : 90.0f) : 255.0f;
            const float red = pedals ? (first ? 90.0f : 240.0f) : 255.0f;
            const float white = rim / 16.0f;
            float a = 0.38f * body / 16.0f + 0.75f * white;
            a = a > 0.9f * k ? a : 0.9f * k;
            unsigned char *px = out + (y * width + x) * 4;
            // dark inside, white rim, coloured sign
            px[0] = (unsigned char)(k * b + (1.0f - k) * white * 255.0f + 0.5f);
            px[1] = (unsigned char)(k * g + (1.0f - k) * white * 255.0f + 0.5f);
            px[2] = (unsigned char)(k * red + (1.0f - k) * white * 255.0f + 0.5f);
            px[3] = (unsigned char)(a * 255.0f + 0.5f);
        }
    }
}

void TouchOverlay_FillArrowBGRA(unsigned char *out, int size)
{
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            int inside = 0;
            for (int s = 0; s < 16; s++) {
                float nx = (x + ((s & 3) + 0.5f) / 4.0f) / size;
                float ny = fabsf((y + ((s >> 2) + 0.5f) / 4.0f) / size * 2.0f - 1.0f);
                inside += nx < 0.66f ? nx > 0.02f && ny <= 0.48f : ny <= (0.98f - nx) / 0.32f * 0.96f;
            }
            unsigned char *px = out + (y * size + x) * 4;
            px[0] = px[1] = px[2] = 255;
            px[3] = (unsigned char)(inside * 255 / 16);
        }
    }
}

// Coverage of a shape given by its signed distance in half-sizes (inside negative), over about a texel.
static float Cover(float distance, int size) { float c = 0.5f - distance * size * 0.5f; return c < 0.0f ? 0.0f : c > 1.0f ? 1.0f : c; }

template <class Pixel> static void EachPixel(unsigned char *out, int size, Pixel pixel)
{
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float rgba[4] = {1.0f, 1.0f, 1.0f, 0.0f};
            pixel((x + 0.5f) / size * 2.0f - 1.0f, (y + 0.5f) / size * 2.0f - 1.0f, rgba);
            unsigned char *px = out + (y * size + x) * 4;
            px[0] = (unsigned char)(rgba[2] * 255.0f + 0.5f);
            px[1] = (unsigned char)(rgba[1] * 255.0f + 0.5f);
            px[2] = (unsigned char)(rgba[0] * 255.0f + 0.5f);
            px[3] = (unsigned char)(rgba[3] * 255.0f + 0.5f);
        }
    }
}

void TouchOverlay_FillWheelBGRA(unsigned char *out, int size)
{
    EachPixel(out, size, [size](float x, float y, float *rgba) {
        const float r = sqrtf(x * x + y * y), rim = fabsf(r - 0.86f);
        float body = Cover(rim - 0.12f, size), line = Cover(rim - 0.12f, size) - Cover(rim - 0.095f, size);
        float hub = Cover(r - 0.24f, size);
        body = fmaxf(body, hub);
        line = fmaxf(line, hub - Cover(r - 0.215f, size));
        if (r < 0.80f) { // spokes left, right and down
            float spoke = fmaxf(Cover(fabsf(y) - 0.075f, size), y > 0.0f ? Cover(fabsf(x) - 0.075f, size) : 0.0f);
            body = fmaxf(body, spoke);
        }
        const float mark = Cover(sqrtf(x * x + (y + 0.86f) * (y + 0.86f)) - 0.075f, size);
        rgba[0] = fmaxf(0.06f + 0.94f * line, mark * 0.95f);
        rgba[1] = (0.07f + 0.93f * line) * (1.0f - mark) + 0.25f * mark;
        rgba[2] = (0.09f + 0.91f * line) * (1.0f - mark) + 0.20f * mark;
        rgba[3] = fmaxf(fmaxf(0.55f * body, 0.85f * line), mark);
    });
}

void TouchOverlay_FillSectorBGRA(unsigned char *out, int size)
{
    EachPixel(out, size, [size](float x, float y, float *rgba) {
        const float r = sqrtf(x * x + y * y);
        // Outer and inner edge, and the two diagonals with a gap to the neighbours.
        const float d = fmaxf(fmaxf(r - 0.97f, 0.44f - r), (fabsf(y) - x) * 0.70711f + 0.02f);
        const float inside = Cover(d, size), edge = inside - Cover(d + 0.025f, size);
        rgba[3] = 0.62f * inside + 0.38f * edge;
    });
}

void TouchOverlay_FillDiscBGRA(unsigned char *out, int size)
{
    EachPixel(out, size, [size](float x, float y, float *rgba) {
        const float d = sqrtf(x * x + y * y) - 0.97f, inside = Cover(d, size), edge = inside - Cover(d + 0.06f, size);
        rgba[3] = 0.62f * inside + 0.38f * edge;
    });
}

static bool InBox(float x, float y, float x0, float y0, float x1, float y1)
{
    return x >= x0 && x <= x1 && y >= y0 && y <= y1;
}

static bool ButtonSign(int icon, float x, float y)
{
    float ax = fabsf(x);
    switch (icon) {
    case 0: // two bars
        return ax >= 0.12f && ax <= 0.32f && fabsf(y) <= 0.38f;
    case 1: { // a camera: body with a round lens, and the viewfinder's hump
        float lens = sqrtf(x * x + (y - 0.05f) * (y - 0.05f));
        bool body = InBox(x, y, -0.48f, -0.22f, 0.48f, 0.34f) || InBox(x, y, -0.18f, -0.36f, 0.18f, -0.22f);
        return body && !(lens > 0.13f && lens < 0.21f);
    }
    case 3: // an arrowhead down
        y = -y;
        // fall through
    case 2: // an arrowhead up
        return y >= -0.40f && y <= 0.30f && ax <= (y + 0.40f) * 0.65f;
    default:
        return false;
    }
}

void TouchOverlay_FillButtonBGRA(unsigned char *out, int size, int icon)
{
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            // Four samples a side smooth the sign's edges.
            int inside = 0;
            for (int s = 0; s < 16; s++) {
                float sx = (x + ((s & 3) + 0.5f) / 4.0f) / size * 2.0f - 1.0f;
                float sy = (y + ((s >> 2) + 0.5f) / 4.0f) / size * 2.0f - 1.0f;
                inside += ButtonSign(icon, sx, sy) ? 1 : 0;
            }
            float nx = (x + 0.5f) / size * 2.0f - 1.0f;
            float ny = (y + 0.5f) / size * 2.0f - 1.0f;
            float disc = (255 - SmoothStep(0.90f, 0.98f, sqrtf(nx * nx + ny * ny))) / 255.0f;
            float sign = inside / 16.0f;
            unsigned char *px = out + (y * size + x) * 4;
            px[0] = px[1] = px[2] = (unsigned char)(sign * 255.0f + 0.5f);
            px[3] = (unsigned char)(disc * (0.45f + 0.55f * sign) * 255.0f + 0.5f);
        }
    }
}

static float ClampF(float v, float lo, float hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

int TouchOverlay_MapPadToContent(float px, float py, float rx, float ry, int winW, int winH, int contentW,
                                 int contentH, bool stretch, float out[4])
{
    if (winW <= 0 || winH <= 0 || contentW <= 0 || contentH <= 0) {
        out[0] = out[1] = out[2] = out[3] = 0.0f;
        return 1;
    }
    PresentationRect rect = GetPresentationRect(contentW, contentH, winW, winH, stretch);
    float kx = rect.width > 0 ? (float)contentW / rect.width : 1.0f;
    float ky = rect.height > 0 ? (float)contentH / rect.height : 1.0f;
    float halfX = rx * kx, halfY = ry * ky;
    // Clamp the CENTER so the whole ring stays on the picture when it fits;
    // an oversized pad clamps its center to the picture middle.
    float loX = halfX < contentW * 0.5f ? halfX : contentW * 0.5f;
    float hiX = contentW - loX;
    float loY = halfY < contentH * 0.5f ? halfY : contentH * 0.5f;
    float hiY = contentH - loY;
    float mx = (px - rect.x) * kx, my = (py - rect.y) * ky;
    int clamped = mx < loX || mx > hiX || my < loY || my > hiY;
    out[0] = ClampF(mx, loX, hiX);
    out[1] = ClampF(my, loY, hiY);
    out[2] = halfX;
    out[3] = halfY;
    return clamped;
}
