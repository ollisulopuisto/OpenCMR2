// StreamCapacity: the frame streaming buffers (cycled per frame in flight on SDL_GPU) must
// not double into gigabytes on a tree-heavy stage and must give the excess back afterwards.
#include "render/stream_capacity.h"
#include <cstdio>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)

using namespace StreamCapacity;

int main()
{
    const uint32_t MB = 1u << 20;
    // Growth never undershoots and small buffers still double.
    CHECK(Grow(0, 100) >= 100);
    CHECK(Grow(4 * MB, 5 * MB) == 8 * MB);
    CHECK(Grow(8 * MB, 4 * MB) == 8 * MB);           // enough already: unchanged
    // Large needs get a quarter of headroom, not twice the old capacity: the old rule took a
    // 260 MB tree frame after a 200 MB one to 400 MB, then 520 MB to 800 MB.
    uint32_t big = Grow(200 * MB, 260 * MB);
    CHECK(big >= 260 * MB && big <= 326 * MB);
    CHECK(Grow(400 * MB, 520 * MB) <= 651 * MB);
    CHECK(Grow(0, 0xfff00000u) >= 0xfff00000u);     // no overflow near the 32-bit limit

    // Shrink: a stage that peaked at 300 MB, then a menu needing 2 MB.
    Tracker t;
    uint32_t cap = Grow(0, 300 * MB);
    for (unsigned i = 0; i < kShrinkWindow; i++)
        CHECK(t.Note(cap, i == 10 ? 300 * MB : 50 * MB) == 0);   // peak inside the window: keep
    uint32_t shrink = 0;
    for (unsigned i = 0; i < kShrinkWindow && shrink == 0; i++)
        shrink = t.Note(cap, 2 * MB);
    CHECK(shrink != 0 && shrink >= 2 * MB && shrink <= 3 * MB);

    // Steady use near capacity never reallocates.
    Tracker steady;
    uint32_t c2 = Grow(0, 120 * MB);
    for (unsigned i = 0; i < 5 * kShrinkWindow; i++)
        CHECK(steady.Note(c2, (i % 7) ? 100 * MB : 120 * MB) == 0);

    // Small excess is not worth a reallocation.
    Tracker small;
    for (unsigned i = 0; i < 2 * kShrinkWindow; i++)
        CHECK(small.Note(12 * MB, 1 * MB) == 0);

    // Idle (no geometry) windows collapse to the minimum.
    Tracker idle;
    uint32_t r = 0;
    for (unsigned i = 0; i < kShrinkWindow; i++)
        r = idle.Note(64 * MB, 0);
    CHECK(r > 0 && r <= 1 * MB);
    puts("stream capacity: pass");
    return 0;
}
