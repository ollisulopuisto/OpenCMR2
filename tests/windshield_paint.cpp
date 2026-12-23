// The windscreen dirt picture (game/WindshieldPaint.h): splashes over a film, light where the wipers reach.
#include "WindshieldPaint.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); std::exit(1); } } while (0)
static const int W = WINDSHIELD_PAINT_W, H = WINDSHIELD_PAINT_H;
static std::vector<unsigned char> Draw(const WindshieldPaint &p, int level, const std::vector<unsigned char> &swept, const std::vector<unsigned char> &ridge, int scale = 255)
{
    static WindshieldMap m;
    Windshield_Reset(&m, 1);
    for (unsigned char &d : m.dirt) d = (unsigned char)level;
    std::vector<unsigned char> px(W * H * 4, 7);
    WindshieldPaint_Draw(p, m, swept, ridge, scale, px.data(), W * 4);
    return px;
}
static double Mean(const std::vector<unsigned char> &px, int x0, int y0, int x1, int y1)
{
    double s = 0;
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) s += px[(y * W + x) * 4 + 3];
    return s / ((x1 - x0) * (y1 - y0));
}
// Reference the original 2D search, including the exact edge cutoff and alpha.
static std::vector<unsigned char> RidgeReference(const std::vector<unsigned char> &mask)
{
    std::vector<unsigned char> ridge(W * H, 0);
    if (mask.empty()) return ridge;
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
        if (mask[y * W + x] >= 128) continue;
        int best = 50;
        for (int dy = -7; dy <= 7; ++dy) for (int dx = -7; dx <= 7; ++dx) {
            const int yy = y + dy, xx = x + dx, d2 = dx * dx + dy * dy;
            if (yy >= 0 && yy < H && xx >= 0 && xx < W && d2 < best && mask[yy * W + xx] >= 128)
                best = d2;
        }
        if (best <= 49) ridge[y * W + x] = (unsigned char)(255.0f * (1.0f - sqrtf((float)best) / 8));
    }
    return ridge;
}
int main()
{
    WindshieldPaint p;
    WindshieldPaint_Build(&p);
    const std::vector<unsigned char> none;
    // Clean glass is clear; more dirt covers more; it is speckled, not one flat tint.
    CHECK(Mean(Draw(p, 0, none, none), 0, 0, W, H) == 0);
    const auto light = Draw(p, 60, none, none), heavy = Draw(p, 220, none, none);
    CHECK(Mean(light, 0, 0, W, H) > 5 && Mean(heavy, 0, 0, W, H) > 2 * Mean(light, 0, 0, W, H));
    int thin = 0, thick = 0;
    for (int i = 0; i < W * H; i++) { thin += heavy[i * 4 + 3] < 130; thick += heavy[i * 4 + 3] > 180; }
    CHECK(thin > W * H / 10 && thick > W * H / 10);
    CHECK(Mean(Draw(p, 220, none, none, 0), 0, 0, W, H) == 0);

    // One blade, pivot at the bottom centre, swinging from the left to upright.
    std::vector<unsigned char> swept;
    WsBladeUV a = {};
    a.valid = 1; a.pivotU = 0.5f; a.pivotV = 1.0f; a.inner = 0.15f; a.outer = 0.45f;
    for (int i = 0; i < 24; i++) {
        WsBladeUV b = a; a.angle = -1.4f + 1.4f * i / 24; b.angle = -1.4f + 1.4f * (i + 1) / 24;
        WindshieldPaint_Sweep(swept, 0.6f, &a, &b);
    }
    const auto ridge = WindshieldPaint_Ridge(swept);
    CHECK(ridge == RidgeReference(swept));
    CHECK(WindshieldPaint_Ridge(none) == RidgeReference(none));
    std::vector<unsigned char> mask(W * H, 127);
    CHECK(WindshieldPaint_Ridge(mask) == RidgeReference(mask));
    mask.front() = 128; mask.back() = 255;
    mask[10 * W + 16] = 128; mask[14 * W + 12] = 129;
    CHECK(WindshieldPaint_Ridge(mask) == RidgeReference(mask));
    for (unsigned seed : {1U, 23U, 97U, 173U}) {
        for (auto &v : mask) {
            seed = seed * 1664525U + 1013904223U;
            v = (seed >> 24) > 247 ? 128 : 127;
        }
        CHECK(WindshieldPaint_Ridge(mask) == RidgeReference(mask));
    }
    std::fill(mask.begin(), mask.end(), 128);
    CHECK(WindshieldPaint_Ridge(mask) == RidgeReference(mask));
    const auto at = [](const std::vector<unsigned char> &m, float u, float v) { return m[(int)(v * H) * W + (int)(u * W)]; };
    CHECK(at(swept, .3f, .7f) == 255);       // inside the fan
    CHECK(at(swept, .5f, .95f) == 0);        // below the rubber
    CHECK(at(swept, .02f, .05f) == 0 && at(swept, .8f, .7f) == 0);   // upper corner, side it never reaches
    // No radial stripes between the sampled positions.
    for (int i = 0; i <= 100; i++) {
        const float g = -1.35f + 1.3f * i / 100;
        CHECK(at(swept, .5f + std::sin(g) * .3f, 1 - std::cos(g) * .3f / .6f) == 255);
    }
    CHECK(at(ridge, .3f, .7f) == 0 && at(ridge, .9f, .1f) == 0);
    const float edge = 0.45f + 0.006f;
    CHECK(at(ridge, .5f + std::sin(-.7f) * edge, 1 - std::cos(-.7f) * edge / .6f) > 60);
    const auto fans = Draw(p, 200, swept, ridge);
    CHECK(Mean(fans, (int)(.27f * W), (int)(.62f * H), (int)(.36f * W), (int)(.74f * H)) * 3 < Mean(fans, (int)(.7f * W), (int)(.3f * H), (int)(.95f * W), (int)(.7f * H)));

    // A blade that could not be resolved adds nothing.
    std::vector<unsigned char> empty;
    WsBladeUV bad = {};
    WindshieldPaint_Sweep(empty, 0.6f, &bad, &a);
    CHECK(empty.empty());
    std::printf("windshield_paint ok\n");
}
