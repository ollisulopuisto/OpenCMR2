#ifndef OPENCMR2_RENDER_STREAM_CAPACITY_H
#define OPENCMR2_RENDER_STREAM_CAPACITY_H
// Capacity policy of the per-frame streaming buffers (the frame's vertices, its indices and
// the upload buffer both are copied through). The SDL_GPU backend cycles these every frame,
// so the driver keeps one copy per frame in flight: every byte of capacity is held several
// times. The old rule doubled on growth and never shrank, so one tree-heavy stage could pin
// gigabytes for the rest of the process, menus included.
//
// Growth: small buffers still double (few reallocations while a stage warms up); large ones
// grow to the need plus a quarter, not to twice the previous capacity.
// Shrink: when the capacity has stayed above twice the largest need of the last
// kShrinkWindow frames (and the excess is worth a reallocation), it drops to that need plus
// a quarter. A stage's peak frames therefore keep their buffer, while leaving the stage
// releases it a few seconds later.
#include <algorithm>
#include <cstdint>

namespace StreamCapacity {

constexpr uint32_t kSmall = 16u << 20;        // below this, growth doubles
constexpr uint32_t kShrinkSlack = 16u << 20;  // excess smaller than this is not worth a reallocation
constexpr unsigned kShrinkWindow = 300;       // frames (about 2.5-5 s)

inline uint32_t WithHeadroom(uint32_t need)
{
    uint64_t n = (uint64_t)need + need / 4;
    n = (n + 0xffff) & ~(uint64_t)0xffff;   // 64 KiB granularity
    return (uint32_t)std::min<uint64_t>(n, 0xffff0000u);
}

// Capacity for `need` bytes given the current capacity (0 = none yet). Never below need.
inline uint32_t Grow(uint32_t capacity, uint32_t need)
{
    if (need <= capacity)
        return capacity;
    if (need < kSmall)
        return std::max<uint32_t>(need, capacity * 2);
    return WithHeadroom(need);
}

// Tracks the largest need over a sliding window of frames and says when to shrink.
struct Tracker {
    uint32_t windowMax = 0;   // largest need of the current window
    uint32_t lastMax = 0;     // largest need of the previous full window
    unsigned frames = 0;

    // Records one frame's need. Returns the capacity to reallocate to, or 0 to keep it.
    uint32_t Note(uint32_t capacity, uint32_t need)
    {
        windowMax = std::max(windowMax, need);
        if (++frames < kShrinkWindow)
            return 0;
        lastMax = windowMax;
        windowMax = 0;
        frames = 0;
        uint32_t target = WithHeadroom(std::max<uint32_t>(lastMax, 1));
        if (capacity > 2ull * lastMax && capacity > target && capacity - target > kShrinkSlack)
            return target;
        return 0;
    }
};

} // namespace StreamCapacity
#endif
