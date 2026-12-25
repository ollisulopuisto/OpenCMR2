// The outline of a cut-out picture loses its pixel steps and nothing else (game/CutoutEdge.h). Made-up pictures, doubled
// as tools/scenery-patch/integer_filter.py doubles the game's: three parts the nearest pixel, one part the next.
#include "CutoutEdge.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <new>
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

// Count scratch allocations made by smoothing, not by the input fixture.
static bool measuring;
static size_t allocations;
void* operator new(size_t size)
{
    if (void* p = std::malloc(size ? size : 1)) {
        if (measuring) ++allocations;
        return p;
    }
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }

using Picture = std::vector<unsigned char>;
static const int N = 64, W = 2 * N;
static Picture Doubled(const std::function<bool(float, float)> &there)
{
    auto at = [&](int x, int y) { x = std::min(N - 1, std::max(0, x)); y = std::min(N - 1, std::max(0, y)); return there(x + .5f, y + .5f) ? 255 : 0; };
    Picture out(W * W * 4);
    for (int y = 0; y < W; y++) for (int x = 0; x < W; x++) {
        const int sx = x / 2, sy = y / 2, nx = x & 1 ? sx + 1 : sx - 1, ny = y & 1 ? sy + 1 : sy - 1;
        const int a = (9 * at(sx, sy) + 3 * at(nx, sy) + 3 * at(sx, ny) + at(nx, ny) + 8) / 16;
        unsigned char *p = &out[(y * W + x) * 4];
        p[0] = a ? 40 : 0; p[1] = a ? 90 : 0; p[2] = a ? 30 : 0; p[3] = (unsigned char)a;
    }
    return out;
}
static int Covered(const Picture &p) { int n = 0; for (int i = 0; i < W * W; i++) n += p[i * 4 + 3] >= 128; return n; }
// Where the outline crosses a row, between pixels, as the renderer's filtering finds it.
static float Crossing(const Picture &p, int y)
{
    for (int x = 1; x < W; x++) {
        const float a = p[(y * W + x - 1) * 4 + 3], b = p[(y * W + x) * 4 + 3];
        if (a >= 128 && b < 128) return x - 1 + (a - 128) / (a - b);
    }
    return -1;
}
// The largest distance of the outline from the straight line the picture shows.
static float Steps(const Picture &p, float at, float slope)
{
    float lo = 1e9f, hi = -1e9f;
    for (int y = 24; y < W - 24; y++) { const float d = Crossing(p, y) - (at + slope * y); lo = std::min(lo, d); hi = std::max(hi, d); }
    return hi - lo;
}

int main()
{
    {
        Picture p = Doubled([](float x, float y) { return x < 12 + 0.65f * y; });
        measuring = true;
        const bool done = CutoutEdge::Smooth(p.data(), W, W);
        measuring = false;
        CHECK(done);
        CHECK(allocations <= 3); // two alpha buffers and the original RGBA copy
    }
    // Slanting edges, steep and flat.
    for (float slope : {0.2f, 0.45f, 0.8f, 1.3f}) {
        const float at = 32 - slope * 32;
        Picture p = Doubled([&](float x, float y) { return x < at + slope * y; });
        const float before = Steps(p, 2 * at, slope);
        const int covered = Covered(p);
        CHECK(CutoutEdge::Smooth(p.data(), W, W));
        const float after = Steps(p, 2 * at, slope);
        std::printf("slope %.2f: steps %.2f -> %.2f pixels\n", slope, before, after);
        CHECK(after < before * 0.75f);   // the longest steps, ten pixels apart, can only be rounded
        CHECK(std::abs(Covered(p) - covered) <= covered / 200);
        // No dark rim: what is newly covered has the leaves' colour.
        for (int i = 0; i < W * W; i++) if (p[i * 4 + 3]) CHECK(p[i * 4] == 40 && p[i * 4 + 1] == 90 && p[i * 4 + 2] == 30);
    }
    // A branch two source pixels thick stays whole.
    Picture branch = Doubled([](float x, float) { return x > 30 && x < 32; });
    CHECK(CutoutEdge::Smooth(branch.data(), W, W));
    for (int y = 0; y < W; y++) CHECK(branch[(y * W + 62) * 4 + 3] >= 128);
    // Pictures with soft edges of their own, whole ones and empty ones are left alone.
    Picture soft(W * W * 4);
    for (int i = 0; i < W * W; i++) soft[i * 4 + 3] = (unsigned char)(i % 200);
    Picture whole(W * W * 4, 255), empty(W * W * 4, 0);
    for (Picture *p : {&soft, &whole, &empty}) { const Picture keep = *p; CHECK(!CutoutEdge::Smooth(p->data(), W, W) && *p == keep); }
    std::puts("cutout edge: steps rounded, cover, colours and branches kept");
}
