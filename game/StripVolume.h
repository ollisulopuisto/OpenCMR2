#ifndef OPENCMR2_STRIP_VOLUME_H
#define OPENCMR2_STRIP_VOLUME_H
// Generic, visual-only volume for full-canvas forest-strip and hedge-row cards
// on any stage whose row enables StageGates::kGenericStrips. The original card
// is still drawn unchanged by the game; this only adds geometry BEHIND it, away
// from the stage route, so the road-facing edge, driving room, collision and
// contact are untouched.
//
// The shape comes from the hash-verified cutout's own alpha (64x32 grid):
//  - dense cards (opaque down to the ground: hedge rows, forest walls) get
//    three textured layers behind the card, each a little darker. A native
//    Sweden capture showed the Finland-style single-texel caps reading as a
//    grey wall above tall forest strips, so there are no caps here;
//  - sparse cards (separate trees with sky between them) are segmented into
//    individual trees by alpha column runs; each tree gets its own
//    perpendicular blade showing that tree, plus the back card. No caps, so no
//    solid slabs appear under crowns.
//
// Memory stays flat: one template per texture (u, v, offset space), and per
// quad only its four vertex ids, away direction and sizes. Vertices are
// expanded into a shared scratch each frame with live lighting/fog colours.
#include "MeshVertex.h"
#include "BrushRelief.h"
#include "port/gfx.h"
#include <cmath>
#include <vector>
namespace StripVolume {
constexpr float kDepthScale = 0.18f, kDepthMin = 0.8f, kDepthMax = 4.0f;   // as StripHedge
constexpr float kMinHeight = 0.9f;   // low hedge rows are about 1 unit tall
constexpr float kBackShade = 0.75f, kMidShade = 0.87f, kBladeShade = 0.9f;
constexpr float kDenseBottom = 0.55f;   // opaque fraction of the lowest quarter that makes a card "dense"
constexpr float kTreeColumn = 0.06f;    // column coverage that counts as part of a tree

enum Off : unsigned char { kOffDepth = 0, kOffWidth = 1 };
enum Normal : unsigned char { kCard = 0, kUp = 1, kSide = 2 };
struct TVertex { float u, v, off, s, t, shade; unsigned char offMode, normal; };
struct Template {
    std::vector<TVertex> v;
    std::vector<unsigned short> i;
    bool dense = false;
    int trees = 0;   // sparse: tree segments found
};
struct Quad { unsigned short ids[4]; float away[3]; float depth, width; };

inline bool BuildTemplate(const unsigned char *alpha, int aw, int ah, Template &out) {
    out = Template();
    if (!alpha || aw < 8 || ah < 8 || aw > 1024 || ah > 1024) return false;
    int best = -1, ax = 0, ay = 0, opaque = 0;
    for (int y = 0; y < ah; y++)
        for (int x = 0; x < aw; x++) {
            int a = alpha[y * aw + x];
            if (a > best) { best = a; ax = x; ay = y; }
            if (a >= 128) opaque++;
        }
    if (best < 128 || opaque < aw) return false;   // nearly empty card: nothing to give volume
    const float anchor[2] = {(ax + 0.5f) / aw, (ay + 0.5f) / ah};
    int bottomRows = ah / 4 > 0 ? ah / 4 : 1, bottom = 0;
    for (int y = ah - bottomRows; y < ah; y++)
        for (int x = 0; x < aw; x++) bottom += alpha[y * aw + x] >= 128;
    out.dense = bottom >= kDenseBottom * bottomRows * aw;

    auto vert = [&](float u, float v, float off, float s, float t, float shade, unsigned char mode, unsigned char nrm) {
        out.v.push_back({u, v, off, s, t, shade, mode, nrm});
        return (unsigned short)(out.v.size() - 1);
    };
    auto quad = [&](unsigned short a, unsigned short b, unsigned short c, unsigned short d) {
        // Both windings: strip meshes differ in cull mode, and the caller's state is not changed.
        unsigned short f[] = {a, b, c, a, c, d, a, c, b, a, d, c};
        out.i.insert(out.i.end(), f, f + 12);
    };
    auto card = [&](float off, float shade) {
        quad(vert(0, 0, off, 0, 0, shade, kOffDepth, kCard), vert(1, 0, off, 1, 0, shade, kOffDepth, kCard),
             vert(1, 1, off, 1, 1, shade, kOffDepth, kCard), vert(0, 1, off, 0, 1, shade, kOffDepth, kCard));
    };
    card(1, kBackShade);
    if (out.dense) {
        // Forest walls and hedge rows: two more textured layers between the
        // card and the back card. Every face samples the card's own texture,
        // so an oblique or low view shows layered foliage, never flat slabs
        // (single-texel caps read as grey concrete walls on tall forest strips).
        card(1.f / 3, kMidShade);
        card(2.f / 3, (kMidShade + kBackShade) * 0.5f);
        (void)anchor;
        return true;
    }
    // Sparse: segment into trees by column coverage, bridging single-column gaps.
    std::vector<char> tree(aw, 0);
    for (int x = 0; x < aw; x++) {
        int n = 0;
        for (int y = 0; y < ah; y++) n += alpha[y * aw + x] >= 128;
        tree[x] = n >= kTreeColumn * ah;
    }
    for (int x = 1; x + 1 < aw; x++) if (!tree[x] && tree[x - 1] && tree[x + 1]) tree[x] = 1;
    for (int x = 0; x < aw;) {
        if (!tree[x]) { x++; continue; }
        int x0 = x;
        while (x < aw && tree[x]) x++;
        if (x - x0 < 2) continue;
        float u0 = float(x0) / aw, u1 = float(x) / aw, uc = (u0 + u1) * 0.5f, w = u1 - u0;
        // Blade perpendicular to the card through the tree's centre column,
        // reaching from the card plane straight away from the road.
        quad(vert(uc, 0, 0, u0, 0, kBladeShade, kOffWidth, kSide), vert(uc, 0, w, u1, 0, kBladeShade, kOffWidth, kSide),
             vert(uc, 1, w, u1, 1, kBladeShade, kOffWidth, kSide), vert(uc, 1, 0, u0, 1, kBladeShade, kOffWidth, kSide));
        out.trees++;
    }
    return true;
}

// c[] in UV-corner slot order (u + 2v). Full-canvas, vertical, tall enough,
// with a route-decided away side (never from winding), or refused. The four
// corners need not be an affine parallelogram: many strips are trapezoids whose
// bottom edge follows the ground, or are bent a little in plan. The game draws
// those as two triangles; the body is the same four corners shifted away from
// the road, so it follows them. Both vertical edges must point down, and the
// bottom corners must stay within kBend of the card's width from the vertical
// plane through the top edge.
constexpr float kBend = 0.25f;
inline bool FitQuad(const MeshVertexF c[4], const unsigned short ids[4], const float *routeXZ, int nodes, Quad &out) {
    if (!c || !ids || !routeXZ || nodes < 2 || nodes > 100000) return false;
    for (int k = 0; k < 4; k++) {
        const float *p = (const float *)&c[k];
        for (int j = 0; j < 6; j++) if (!std::isfinite(p[j])) return false;
        if (c[k].textureCoordinates[0][0] != float(k & 1) || c[k].textureCoordinates[0][1] != float(k >> 1)) return false;
    }
    auto sub = [](const MeshVertexF &a, const MeshVertexF &b, float o[3]) { o[0] = a.x - b.x; o[1] = a.y - b.y; o[2] = a.z - b.z; };
    auto len = [](const float v[3]) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); };
    float down[3], down2[3], across[3];
    sub(c[2], c[0], down); sub(c[3], c[1], down2); sub(c[1], c[0], across);
    float height = len(down), height2 = len(down2), width = len(across);
    if (!std::isfinite(height) || !std::isfinite(height2) || !std::isfinite(width)) return false;
    if (std::fmin(height, height2) < kMinHeight || width < 0.5f) return false;
    if (down[1] > -0.9f * height || down2[1] > -0.9f * height2) return false;   // both vertical edges point down
    float hl = std::sqrt(across[0] * across[0] + across[2] * across[2]);
    if (!std::isfinite(hl) || hl < 0.5f * width) return false;   // the top edge runs along the ground
    float n[3] = {across[2] / hl, 0, -across[0] / hl};   // horizontal, = across x down for an upright card
    for (int k = 2; k < 4; k++) {
        float d[3];
        sub(c[k], c[0], d);
        if (std::fabs(d[0] * n[0] + d[2] * n[2]) > kBend * width + 0.05f) return false;   // twisted or folded card
    }
    float qa[3] = {c[0].x, c[0].y, c[0].z}, qb[3] = {c[1].x, c[1].y, c[1].z}, away[3] = {0, 0, 0};
    if (!BrushRelief::AwayFromRoadClear(qa, qb, n, routeXZ, nodes, away)) return false;
    float al = std::sqrt(away[0] * away[0] + away[1] * away[1] + away[2] * away[2]);
    if (!std::isfinite(al) || al < 0.5f) return false;
    Quad q;
    for (int k = 0; k < 4; k++) q.ids[k] = ids[k];
    for (int k = 0; k < 3; k++) q.away[k] = away[k] / al;
    q.depth = std::fmin(kDepthMax, std::fmax(kDepthMin, (height + height2) * 0.5f * kDepthScale));
    q.width = width;
    out = q;
    return true;
}

// Expand one quad into `out` (tpl.v.size() vertices) from the LIVE source
// vertices, so runtime lighting/fog rewrites of the original colours show.
inline void Expand(const Template &tpl, const Quad &q, const MeshVertexF *live, GfxVertex *out) {
    const MeshVertexF &a = live[q.ids[0]], &b = live[q.ids[1]], &c = live[q.ids[2]], &d = live[q.ids[3]];
    float down[3] = {c.x - a.x, c.y - a.y, c.z - a.z};
    float dl = std::sqrt(down[0] * down[0] + down[1] * down[1] + down[2] * down[2]);
    float up[3] = {0, 1, 0};
    if (dl > 1e-5f) for (int k = 0; k < 3; k++) up[k] = -down[k] / dl;
    float side[3] = {up[1] * q.away[2] - up[2] * q.away[1], up[2] * q.away[0] - up[0] * q.away[2], up[0] * q.away[1] - up[1] * q.away[0]};
    float card[3] = {-q.away[0], -q.away[1], -q.away[2]};
    const float *normals[3] = {card, up, side};
    const unsigned char *col[4] = {(const unsigned char *)&a.diffuseColour, (const unsigned char *)&b.diffuseColour,
                                   (const unsigned char *)&c.diffuseColour, (const unsigned char *)&d.diffuseColour};
    for (size_t i = 0; i < tpl.v.size(); i++) {
        const TVertex &t = tpl.v[i];
        float w[4] = {(1 - t.u) * (1 - t.v), t.u * (1 - t.v), (1 - t.u) * t.v, t.u * t.v};
        float off = t.offMode == kOffWidth ? std::fmin(kDepthMax, t.off * q.width) : t.off * q.depth;
        GfxVertex &o = out[i];
        o.x = a.x * w[0] + b.x * w[1] + c.x * w[2] + d.x * w[3] + q.away[0] * off;
        o.y = a.y * w[0] + b.y * w[1] + c.y * w[2] + d.y * w[3] + q.away[1] * off;
        o.z = a.z * w[0] + b.z * w[1] + c.z * w[2] + d.z * w[3] + q.away[2] * off;
        const float *n = normals[t.normal < 3 ? t.normal : 0];
        o.nx = n[0]; o.ny = n[1]; o.nz = n[2];
        unsigned char *dc = (unsigned char *)&o.diffuse, *sc = (unsigned char *)&o.specular;
        for (int k = 0; k < 4; k++) {
            float dv = 0, sv = 0;
            for (int j = 0; j < 4; j++) { dv += col[j][k] * w[j]; sv += col[j][4 + k] * w[j]; }
            if (k < 3) dv *= t.shade;   // BGRA: darken colour, keep alpha
            dc[k] = (unsigned char)(dv + 0.5f);
            sc[k] = (unsigned char)(sv + 0.5f);
        }
        o.u0 = t.s; o.v0 = t.t; o.u1 = 0; o.v1 = 0;
    }
}
}
#endif
