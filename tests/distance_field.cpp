#include "distance_field.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {
// Independent tiny-mask oracle, including the sentinel used when there is no
// sample of the opposite class at all.
bool Check(const std::vector<float>& coverage, int w, int h) {
    const auto actual = DistanceField::FromCoverage(coverage, w, h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const bool inside = coverage[y*w+x] >= 0.5f;
            float best = 1e20f;
            for (int sy = 0; sy < h; ++sy) {
                for (int sx = 0; sx < w; ++sx) {
                    if ((coverage[sy*w+sx] >= 0.5f) == inside) continue;
                    const int dx = x - sx, dy = y - sy;
                    best = std::min(best, static_cast<float>(dx*dx + dy*dy));
                }
            }
            const float expected = inside ? std::sqrt(best) - 0.5f : 0.5f - std::sqrt(best);
            if (actual[y*w+x] != expected) {
                std::fprintf(stderr, "%dx%d (%d,%d): expected %g, got %g\n",
                             w, h, x, y, expected, actual[y*w+x]);
                return false;
            }
        }
    }
    return true;
}

std::vector<float> Mask(int w, int h) {
    std::vector<float> a(w*h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const bool ink = y > 2 && y < h-3 && x > 3 && x < w-4 &&
                             (x < w/4 || (y*3+x*7)%71 < 17);
            a[y*w+x] = ink ? 0.5f : 0.49f;
        }
    }
    return a;
}

// Opt-in performance check (optimized binary): --bench [median limit in ms].
// Only the correctness checks run in CTest. Set the optional limit from an
// optimized baseline measured on the same machine, not from a CI host.
int Bench(int argc, char** argv) {
    using Clock = std::chrono::steady_clock;
    const auto glyph = Mask(48, 64);
    const auto sprite = Mask(192, 128);
    std::vector<double> ms;
    volatile float sink = 0;
    for (int trial = -4; trial < 19; ++trial) {
        const auto start = Clock::now();
        for (int i = 0; i < 64; ++i) {
            const auto d = DistanceField::FromCoverage(glyph, 48, 64);
            sink = sink + d[i];
        }
        for (int i = 0; i < 16; ++i) {
            const auto d = DistanceField::FromCoverage(sprite, 192, 128);
            sink = sink + d[i];
        }
        const auto end = Clock::now();
        if (trial >= 0) ms.push_back(std::chrono::duration<double, std::milli>(end-start).count());
    }
    std::sort(ms.begin(), ms.end());
    const double median = ms[ms.size()/2];
    std::printf("distance fields median %.3f ms (guard %.3f)\n", median, static_cast<double>(sink));
    return argc > 2 && median > std::strtod(argv[2], nullptr);
}
} // namespace

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "--bench") == 0) return Bench(argc, argv);
    for (unsigned bits = 0; bits < 512; ++bits) {
        std::vector<float> a(9);
        for (unsigned i = 0; i < 9; ++i) a[i] = bits & (1u << i) ? 0.5f : 0.49f;
        if (!Check(a, 3, 3) || !Check(a, 1, 9) || !Check(a, 9, 1)) return 1;
    }
    if (!Check(Mask(15, 23), 15, 23) || !Check(Mask(521, 7), 521, 7) ||
        !Check(Mask(7, 521), 7, 521)) return 1;
    return 0;
}
