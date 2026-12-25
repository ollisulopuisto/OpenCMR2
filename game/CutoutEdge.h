#ifndef OPENCMR2_CUTOUT_EDGE_H
#define OPENCMR2_CUTOUT_EDGE_H
// The outline of leaves, bushes and trunks in a doubled cut-out picture (--smooth-cutouts). The original pictures are fully
// there or fully clear, pixel by pixel; doubled and seen close up their outline runs in steps. Visual only.
//
// The outline is drawn anew through the middle of a slightly blurred copy, at the level that leaves as much of the
// picture covered as before. Colours stay; a pixel that was clear takes its colour from the covered ones next to it.
// libstdc++'s <algorithm> names std::rand: not under port/msvcrt.h's rand macro (see SceneryMip.h).
#pragma push_macro("rand")
#undef rand
#include <algorithm>
#include <cmath>
#include <vector>
#pragma pop_macro("rand")
namespace CutoutEdge {
constexpr int kRadius = 4;
constexpr float kBlur = 1.2f;      // pixels of the doubled picture; 1.8 lost thin branches
constexpr float kRamp = 2.6f;      // how steep the new edge is, so that filtering it stays sharp

// A picture whose source had no half clear pixels: doubling makes only a few levels of them.
inline bool Stepped(const unsigned char *rgba, int w, int h)
{
    bool seen[256] = {};
    int levels = 0;
    for (long i = 0; i < (long)w * h; i++) {
        const unsigned char a = rgba[i * 4 + 3];
        if (!seen[a]) { seen[a] = true; if (++levels > 16) return false; }
    }
    return levels > 1;
}

// Edges are clamped: these pictures do not repeat.
inline bool Smooth(unsigned char *rgba, int w, int h)
{
    if (w < 8 || h < 8 || !Stepped(rgba, w, h)) return false;
    float weight[2 * kRadius + 1], sum = 0;
    for (int i = -kRadius; i <= kRadius; i++) sum += weight[i + kRadius] = std::exp(-i * i / (2 * kBlur * kBlur));
    for (float &v : weight) v /= sum;
    const size_t n = (size_t)w * h;
    std::vector<float> across(n), blurred(n);
    size_t covered = 0;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        covered += rgba[((size_t)y * w + x) * 4 + 3] >= 128;
        float v = 0;
        for (int i = -kRadius; i <= kRadius; i++) v += weight[i + kRadius] * rgba[((size_t)y * w + std::min(w - 1, std::max(0, x + i))) * 4 + 3];
        across[(size_t)y * w + x] = v;
    }
    if (covered == 0 || covered == n) return false;
    for (int i = 0; i < h; i++) for (int x = 0; x < w; x++) {
        float v = 0;
        for (int k = -kRadius; k <= kRadius; k++) v += weight[k + kRadius] * across[(size_t)std::min(h - 1, std::max(0, i + k)) * w + x];
        blurred[(size_t)i * w + x] = v;
    }
    // The vertical pass has finished with the horizontal scratch. Reuse it
    // for selecting the coverage level, keeping blurred in pixel order.
    std::copy(blurred.begin(), blurred.end(), across.begin());
    std::nth_element(across.begin(), across.begin() + (n - covered), across.end());
    const float level = across[n - covered];
    const std::vector<unsigned char> was(rgba, rgba + n * 4);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        const size_t p = (size_t)y * w + x;
        rgba[p * 4 + 3] = (unsigned char)std::min(255.f, std::max(0.f, (blurred[p] - level) * kRamp + 128.f));
        if (was[p * 4 + 3] || !rgba[p * 4 + 3]) continue;
        float colour[3] = {}, total = 0;
        for (int j = -kRadius; j <= kRadius; j++) for (int i = -kRadius; i <= kRadius; i++) {
            const int nx = x + i, ny = y + j;
            if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
            const unsigned char *q = &was[((size_t)ny * w + nx) * 4];
            const float s = weight[i + kRadius] * weight[j + kRadius] * q[3];
            for (int c = 0; c < 3; c++) colour[c] += s * q[c];
            total += s;
        }
        if (total > 0) for (int c = 0; c < 3; c++) rgba[p * 4 + c] = (unsigned char)(colour[c] / total + .5f);
    }
    return true;
}
}
#endif
