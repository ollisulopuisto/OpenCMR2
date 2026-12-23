#ifndef OPENCMR2_SCENERY_TREE_SHADE_H
#define OPENCMR2_SCENERY_TREE_SHADE_H
// Converted 3D trees take the lighting of the original card they replace (video.tree_match_lighting).
//
// The stage billboards are drawn with the lighting state that is current in the deferred object pass (their
// mesh flag 0x20 keeps it). Native readout on Sweden 3:0 and Kenya 5:2: lighting on, no light enabled,
// global ambient 0 and the emissive colour taken from the vertex diffuse. So a card shows exactly its
// per-vertex diffuse colour: the lighting the original game baked into the stage. That colour is not constant: Scene_RelightSector rewrites it per sector and object at run
// time, so the replacement multiplies the card's current colour in per draw (one colour per card: the relight
// writes one per object mesh), on top of a grey shade baked per vertex, a little darker inside and low in the
// crown (Occlusion), so the volume reads without real lights. The card's specular (fog factor) and normal are
// sampled over the card (Locate/Blend) once per fitted card. Per draw only Average and Scale run, over the
// card's few vertices; nothing allocates.
#include <cmath>
#include <cstddef>
#include <cstdint>
namespace SceneryTreeShade {

// Weights of a point in the card's UV space over one card triangle (indices into the card vertices).
struct Sample { int index[3] = {0, 0, 0}; float weight[3] = {1, 0, 0}; };

// Finds the card triangle under (u,v) and its barycentric weights. A point outside every triangle (crown
// tips just past an edge) takes the triangle it is least outside of, with negative weights clamped to zero,
// so it gets that edge's colour. uv: count pairs; tri: triangles*3 indices. False if no triangle is usable.
inline bool Locate(const float (*uv)[2], int count, const unsigned short *tri, int triangles, float u, float v, Sample &out) {
    if (!uv || !tri || count < 1 || triangles < 1 || !std::isfinite(u) || !std::isfinite(v)) return false;
    float best = -INFINITY; bool found = false;
    for (int t = 0; t < triangles; t++) {
        int a = tri[t * 3], b = tri[t * 3 + 1], c = tri[t * 3 + 2];
        if (a >= count || b >= count || c >= count) continue;
        float bu = uv[b][0] - uv[a][0], bv = uv[b][1] - uv[a][1], cu = uv[c][0] - uv[a][0], cv = uv[c][1] - uv[a][1];
        float det = bu * cv - bv * cu;
        if (!std::isfinite(det) || std::fabs(det) < 1e-9f) continue;
        float pu = u - uv[a][0], pv = v - uv[a][1];
        float wb = (pu * cv - pv * cu) / det, wc = (bu * pv - bv * pu) / det, wa = 1.f - wb - wc;
        float inside = std::fmin(wa, std::fmin(wb, wc));
        if (!std::isfinite(inside) || inside <= best) continue;
        best = inside; found = true;
        out.index[0] = a; out.index[1] = b; out.index[2] = c;
        out.weight[0] = wa; out.weight[1] = wb; out.weight[2] = wc;
    }
    if (!found) return false;
    if (best < 0) {
        // Outside: the nearest point on that triangle's edges, as weights of the edge's two corners.
        float bestDistance = INFINITY, weight[3] = {0, 0, 0};
        for (int e = 0; e < 3; e++) {
            const float *p0 = uv[out.index[e]], *p1 = uv[out.index[(e + 1) % 3]];
            float du = p1[0] - p0[0], dv = p1[1] - p0[1], length = du * du + dv * dv;
            float t = length > 0 ? ((u - p0[0]) * du + (v - p0[1]) * dv) / length : 0;
            t = std::fmin(std::fmax(t, 0.f), 1.f);
            float eu = p0[0] + du * t - u, ev = p0[1] + dv * t - v, distance = eu * eu + ev * ev;
            if (distance < bestDistance) {
                bestDistance = distance;
                weight[0] = weight[1] = weight[2] = 0; weight[e] = 1 - t; weight[(e + 1) % 3] = t;
            }
        }
        for (int k = 0; k < 3; k++) out.weight[k] = weight[k];
    }
    return true;
}

// Per byte channel interpolation of packed colours (ARGB or any other byte order).
inline uint32_t Blend(const uint32_t *colours, const Sample &s) {
    uint32_t out = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        float value = 0;
        for (int k = 0; k < 3; k++) value += float((colours[s.index[k]] >> shift) & 0xff) * s.weight[k];
        long rounded = std::lround(value);
        out |= uint32_t(rounded < 0 ? 0 : rounded > 255 ? 255 : rounded) << shift;
    }
    return out;
}

// Average of packed colours per byte channel: the fallback where no triangle locates the point.
inline uint32_t Average(const uint32_t *colours, int count) {
    if (!colours || count < 1) return 0xffffffffu;
    uint32_t out = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        unsigned sum = 0;
        for (int i = 0; i < count; i++) sum += (colours[i] >> shift) & 0xff;
        out |= ((sum + unsigned(count) / 2) / unsigned(count)) << shift;
    }
    return out;
}

// Scales the colour channels of an ARGB colour, each clamped to 255; alpha is kept.
inline uint32_t Scale(uint32_t argb, float factor) {
    factor = std::isfinite(factor) ? std::fmax(factor, 0.f) : 1.f;
    uint32_t out = argb & 0xff000000u;
    for (int shift = 0; shift < 24; shift += 8)
        out |= uint32_t(std::fmin(std::lround(float((argb >> shift) & 0xff) * factor), 255L)) << shift;
    return out;
}

// Crown shading, a cheap ambient-occlusion stand-in. Measured once over a tree's own vertices in its OBJ
// canvas (x across, y up, z depth): height from the lowest to the highest vertex, and for each of kBands
// height bands the farthest distance from the trunk axis (centre of the x/z bounds). Normalising per band
// keeps the narrow top of a conifer from reading as "inner".
struct Crown {
    static const int kBands = 8;
    float bottom = 0, top = 1, axisX = 0, axisZ = 0;
    float reach[kBands] = {};
    bool valid = false;
};
// Darkest value low in the crown and at the axis; 1 at the top and on the silhouette. The tree's mean shade is
// divided back out of the card colour (MeanOcclusion), so on average the tree is as bright as its card and
// the shading only redistributes it: top and silhouette a little brighter, inside and below a little darker.
const float kLowShade = 0.80f, kInnerShade = 0.88f;

inline int Band(const Crown &c, float y) {
    float h = (y - c.bottom) / (c.top - c.bottom);
    int band = int(std::floor(h * Crown::kBands));
    return band < 0 ? 0 : band >= Crown::kBands ? Crown::kBands - 1 : band;
}
// xyz: count points, stride floats apart (x, y, z first).
inline Crown Measure(const float *xyz, size_t count, size_t stride) {
    Crown c;
    if (!xyz || count < 1 || stride < 3) return c;
    float lo[3] = {INFINITY, INFINITY, INFINITY}, hi[3] = {-INFINITY, -INFINITY, -INFINITY};
    for (size_t i = 0; i < count; i++) {
        const float *p = xyz + i * stride;
        if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2])) return c;
        for (int k = 0; k < 3; k++) { lo[k] = std::fmin(lo[k], p[k]); hi[k] = std::fmax(hi[k], p[k]); }
    }
    if (!(hi[1] - lo[1] > 1e-6f)) return c;
    c.bottom = lo[1]; c.top = hi[1]; c.axisX = (lo[0] + hi[0]) * .5f; c.axisZ = (lo[2] + hi[2]) * .5f;
    for (size_t i = 0; i < count; i++) {
        const float *p = xyz + i * stride;
        float r = std::hypot(p[0] - c.axisX, p[2] - c.axisZ);
        float &reach = c.reach[Band(c, p[1])];
        reach = std::fmax(reach, r);
    }
    // Empty bands borrow the nearest filled one.
    for (int b = 0; b < Crown::kBands; b++) if (c.reach[b] <= 0)
        for (int d = 1; d < Crown::kBands; d++) {
            if (b - d >= 0 && c.reach[b - d] > 0) { c.reach[b] = c.reach[b - d]; break; }
            if (b + d < Crown::kBands && c.reach[b + d] > 0) { c.reach[b] = c.reach[b + d]; break; }
        }
    c.valid = true;
    return c;
}
// Shade factor in [kLowShade*kInnerShade, 1] for one vertex of the measured tree.
inline float Occlusion(const Crown &c, float x, float y, float z) {
    if (!c.valid || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return 1.f;
    float h = std::fmin(std::fmax((y - c.bottom) / (c.top - c.bottom), 0.f), 1.f);
    float reach = c.reach[Band(c, y)];
    float radial = reach > 1e-6f ? std::fmin(std::hypot(x - c.axisX, z - c.axisZ) / reach, 1.f) : 1.f;
    return (kLowShade + (1.f - kLowShade) * h) * (kInnerShade + (1.f - kInnerShade) * radial);
}

// Mean of Occlusion over the points Measure saw (1 for an invalid crown).
inline float MeanOcclusion(const Crown &c, const float *xyz, size_t count, size_t stride) {
    if (!c.valid || !xyz || count < 1 || stride < 3) return 1.f;
    double sum = 0;
    for (size_t i = 0; i < count; i++) { const float *p = xyz + i * stride; sum += Occlusion(c, p[0], p[1], p[2]); }
    return float(sum / double(count));
}

}
#endif
