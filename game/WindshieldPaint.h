#ifndef OPENCMR2_WINDSHIELD_PAINT_H
#define OPENCMR2_WINDSHIELD_PAINT_H
// How the windscreen's dirt map looks (video.windshield_dirt_fine, default 1).
//
// The map (WindshieldDirt.h) stays the coarse record of how much dirt landed
// where and what the blades lifted. This turns it into a picture: many small
// splashes that appear one by one as dirt builds up, over a thin dust film.
// The area the blades cover keeps only a light film, whether or not they run
// now; what they push aside lies as a ridge along the edge of their fans. So
// dirt stays where wipers never reach: upper corners, the wedge between the
// fans, the strip along the bottom and the far side.
// Pure maths, no engine types; tests/windshield_paint.cpp.
#include "WindshieldDirt.h"
#include <vector>

#define WINDSHIELD_PAINT_W 384
#define WINDSHIELD_PAINT_H 256

struct WindshieldPaint {
    std::vector<unsigned char> splash;   // dirt level at which a splash covers this texel, 255 = never
    std::vector<unsigned char> grain;    // fine unevenness of the film
};

inline void WindshieldPaint_Build(WindshieldPaint *p)
{
    const int W = WINDSHIELD_PAINT_W, H = WINDSHIELD_PAINT_H;
    p->splash.assign(W * H, 255);
    p->grain.assign(W * H, 0);
    unsigned rng = 0x51ed269bu;
    auto rnd = [&rng]() { rng = rng * 1664525u + 1013904223u; return (float)((rng >> 8) & 0xffff) / 65535.0f; };
    for (auto &g : p->grain) g = (unsigned char)(rnd() * 255.0f);
    for (int i = 0; i < 11000; i++) {
        const float cx = rnd() * W, cy = rnd() * H, small = rnd();
        const float r = 0.55f + 2.1f * small * small * small * small;   // mostly specks, a few real splashes
        const float stretch = 1.0f + 0.9f * rnd();                    // the airflow drags them up the glass
        const float level = 0.04f + 0.92f * rnd();
        for (int y = (int)(cy - r * stretch) - 1; y <= (int)(cy + r * stretch) + 1; y++)
            for (int x = (int)(cx - r) - 1; x <= (int)(cx + r) + 1; x++) {
                if (x < 0 || y < 0 || x >= W || y >= H) continue;
                const float dx = (x + 0.5f - cx) / r, dy = (y + 0.5f - cy) / (r * stretch), d2 = dx * dx + dy * dy;
                if (d2 >= 1.0f) continue;
                const int at = (int)((level + 0.30f * d2) * 255.0f);  // the rim fills in last
                unsigned char &s = p->splash[y * W + x];
                if (at < s) s = (unsigned char)at;
            }
    }
}

// Adds the band one blade crosses between two sampled positions to `swept` (0..255 per paint texel).
inline void WindshieldPaint_Sweep(std::vector<unsigned char> &swept, float aspect, const WsBladeUV *a, const WsBladeUV *b)
{
    const int W = WINDSHIELD_PAINT_W, H = WINDSHIELD_PAINT_H;
    if (!a->valid || !b->valid || !(aspect > 0.0f)) return;
    swept.resize(W * H, 0);
    const float a1 = Windshield_UnwrapAngle(a->angle, b->angle);
    const float lo = (a->angle < a1 ? a->angle : a1) - 0.01f, hi = (a->angle < a1 ? a1 : a->angle) + 0.01f;
    const float inner = a->inner < b->inner ? a->inner : b->inner, outer = a->outer > b->outer ? a->outer : b->outer;
    const float soft = 0.012f;   // width units
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const float du = (x + 0.5f) / W - b->pivotU, dv = ((y + 0.5f) / H - b->pivotV) * aspect;
            const float d = sqrtf(du * du + dv * dv);
            if (d <= inner || d >= outer) continue;
            const float angle = Windshield_UnwrapAngle(0.5f * (lo + hi), atan2f(du, -dv));
            if (angle < lo || angle > hi) continue;
            float edge = (outer - d < d - inner ? outer - d : d - inner) / soft;
            const int s = (int)(255.0f * (edge > 1.0f ? 1.0f : edge));
            unsigned char &cell = swept[y * W + x];
            if (s > cell) cell = (unsigned char)s;
        }
}

// Softens the straight start and end edges of the fans (a blade does not stop on a razor line).
inline void WindshieldPaint_Soften(std::vector<unsigned char> &swept)
{
    const int W = WINDSHIELD_PAINT_W, H = WINDSHIELD_PAINT_H;
    if (swept.empty()) return;
    for (int pass = 0; pass < 2; pass++) {
        const std::vector<unsigned char> from = swept;
        for (int y = 2; y < H - 2; y++)
            for (int x = 2; x < W - 2; x++) {
                int sum = 0;
                for (int k = -2; k <= 2; k++) sum += pass ? from[(y + k) * W + x] : from[y * W + x + k];
                swept[y * W + x] = (unsigned char)(sum / 5);
            }
    }
}

// The ridge beside the fans: how close the nearest swept texel is (255 = touching), outside them only.
inline std::vector<unsigned char> WindshieldPaint_Ridge(const std::vector<unsigned char> &swept)
{
    const int W = WINDSHIELD_PAINT_W, H = WINDSHIELD_PAINT_H, R = 7;
    std::vector<unsigned char> ridge(W * H, 0);
    if (swept.empty()) return ridge;
    const int limit = R * R + 1;
    // Within a row only the nearest swept texel matters. Two scans find
    // its squared horizontal distance; anything beyond R stays capped.
    std::vector<unsigned char> rowDistance2(W * H);
    for (int y = 0; y < H; ++y) {
        auto *row = rowDistance2.data() + y * W;
        const auto *mask = swept.data() + y * W;
        int distance = R + 1;
        for (int x = 0; x < W; ++x) {
            distance = mask[x] >= 128 ? 0 : distance + 1;
            row[x] = (unsigned char)(distance <= R ? distance * distance : limit);
        }
        distance = R + 1;
        for (int x = W - 1; x >= 0; --x) {
            distance = mask[x] >= 128 ? 0 : distance + 1;
            if (distance <= R && distance * distance < row[x])
                row[x] = (unsigned char)(distance * distance);
        }
    }
    unsigned char opacity[limit];
    for (int d2 = 0; d2 < limit; ++d2)
        opacity[d2] = (unsigned char)(255.0f * (1.0f - sqrtf((float)d2) / (R + 1)));
    for (int y = 0; y < H; ++y) {
        const int first = y < R ? -y : -R;
        const int last = H - 1 - y < R ? H - 1 - y : R;
        const auto *row = rowDistance2.data() + y * W;
        for (int x = 0; x < W; ++x) {
            if (row[x] == 0) continue;   // draw only outside the swept area
            int best = limit;
            for (int j = first; j <= last; ++j) {
                const int d2 = j * j + row[j * W + x];
                if (d2 < best) best = d2;
            }
            if (best < limit) ridge[y * W + x] = opacity[best];
        }
    }
    return ridge;
}

// One BGRA picture of the map. `swept`/`ridge` may be empty (no wipers known).
inline void WindshieldPaint_Draw(const WindshieldPaint &p, const WindshieldMap &m, const std::vector<unsigned char> &swept,
                                 const std::vector<unsigned char> &ridge, int alphaScale, unsigned char *pixels, int pitch)
{
    const int W = WINDSHIELD_PAINT_W, H = WINDSHIELD_PAINT_H;
    const bool fans = !swept.empty() && !ridge.empty();
    for (int y = 0; y < H; y++) {
        unsigned char *row = pixels + y * pitch;
        const float fy = (y + 0.5f) * WINDSHIELD_MAP_H / H - 0.5f;
        const int y0 = fy < 0 ? 0 : (int)fy, y1 = y0 + 1 < WINDSHIELD_MAP_H ? y0 + 1 : y0;
        const float ty = fy < 0 ? 0 : fy - y0;
        for (int x = 0; x < W; x++) {
            const float fx = (x + 0.5f) * WINDSHIELD_MAP_W / W - 0.5f;
            const int x0 = fx < 0 ? 0 : (int)fx, x1 = x0 + 1 < WINDSHIELD_MAP_W ? x0 + 1 : x0;
            const float tx = fx < 0 ? 0 : fx - x0;
            const unsigned char *d0 = m.dirt + y0 * WINDSHIELD_MAP_W, *d1 = m.dirt + y1 * WINDSHIELD_MAP_W;
            float level = (d0[x0] * (1 - tx) + d0[x1] * tx) * (1 - ty) + (d1[x0] * (1 - tx) + d1[x1] * tx) * ty;
            const int i = y * W + x;
            if (fans) level *= 1.0f - 0.85f * swept[i] / 255.0f + 0.5f * ridge[i] / 255.0f;
            if (level > 255.0f) level = 255.0f;
            float splash = p.splash[i] == 255 ? 0.0f : (level - p.splash[i]) / 60.0f;
            splash = splash < 0 ? 0 : splash > 1 ? 1 : splash;
            const float film = level / 255.0f * (0.44f + 0.14f * p.grain[i] / 255.0f);
            const float alpha = 1.0f - (1.0f - film) * (1.0f - 0.62f * splash);
            unsigned char *o = row + x * 4;
            o[0] = 0x48; o[1] = 0x62; o[2] = 0x7a;
            o[3] = (unsigned char)(alpha * alphaScale);
        }
    }
}
#endif
