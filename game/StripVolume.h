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
// Where the card stands (StripSite.h) shapes the body further: at a free end the
// layers draw in and foliage wraps round from the card to the back layer, at a
// shared post both bodies turn along the same line, and every foot follows the
// ground behind the card.
//
// Past a free end where nothing goes on, a narrow piece carries the row on: the
// card's own top edge turned on its side, so its ragged alpha is the outer edge
// instead of the straight side of the texture (ExpandFringe). One at the card
// and one at the back layer, turned away from the road. A post where the row bends
// back out of sight is such an outline too: one piece there, out of the bend, at
// the card or, where the bend is seen from behind, at the back layer.
//
// Memory stays small: one template per texture (u, v, offset space), per quad
// its ids, away direction, sizes and Body. The expanded vertices of a part are
// kept in one static vertex buffer and only rewritten when its card is relit.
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

// Offsets behind the card where the ground is known: the three layers, and
// blades that reach further than the back layer.
constexpr int kRowCount = 4, kBackRow = 2;
constexpr float kRows[3] = {1.f / 3, 2.f / 3, 1.f};
constexpr float kRound[3] = {0.06f, 0.25f, 0.75f};   // how far a layer draws in at a free end, in body depths
constexpr float kRoundWidth = 0.3f;    // but never more of the card than this
constexpr float kStretch = 0.25f;      // a foot that drops further than this takes the top down with it

constexpr float kLayerView = 45.0f;    // further than this many body depths away the layers in between are left out

constexpr float kFringeShare = 0.12f, kFringeMax = 1.5f;   // width of the ragged piece: share of the height, units
constexpr float kFringeEdge = 0.35f;   // a side cut straight over less of the height than this needs none
constexpr float kFringeTurn[2] = {0.25f, 1.f};   // how far the piece at the card / at the back layer turns away from the road
constexpr int kFringeRows = 4, kFringeMost = 2 * 2 * kFringeRows * 2;   // vertices of one card with both ends free
constexpr float kFringeAt[kFringeRows] = {0, 0.3f, 0.7f, 1};
constexpr float kFringeWidth[kFringeRows] = {0.15f, 0.8f, 1, 0.35f}, kFringeShade[kFringeRows] = {0.95f, 0.88f, 0.65f, 0.35f};   // crowns wide, trunks dark

enum Kind : unsigned char { kLayer = 0, kBlade = 1, kWrap = 2 };
enum Normal : unsigned char { kCard = 0, kUp = 1, kSide = 2 };
// kLayer: off = depth fraction. kBlade: off = card width fraction. kWrap: row of
// the layer it meets (0 = the card, 1..3), u = the end it closes.
struct TVertex { float u, v, off, s, t, shade; unsigned char kind, normal; };
struct Range { unsigned short first = 0, count = 0; };
// The strip of texture that makes a ragged end: columns s0..s1 of the top edge,
// from solid foliage (row inner) out to sky (row outer), and where the two sides
// of the card are cut straight (top..foot; foot 0: that side has its own outline).
struct Ragged { bool ok = false; float s0 = 0, s1 = 0, inner = 0, outer = 0, top[2] = {}, foot[2] = {}; };
struct Template {
    std::vector<TVertex> v;
    std::vector<unsigned short> i;   // one winding; Emit adds the other one where faces are culled
    Range back, layers, blades, wrap[2];
    bool dense = false;
    int trees = 0;   // sparse: tree segments found
    Ragged ragged;
};
// Shape of one card's body, from StripSite.h. The default is a plain box:
// straight back, feet at the card's own height, nothing at the ends.
struct Body {
    float reach[2][2] = {};            // x, z of the back layer's offset at each end
    float drop[2][kRowCount] = {};     // how far each row's foot goes down there
    bool open[2] = {false, false};     // a free end: rounded and closed
    bool placed = false;
    float fringe[2][2] = {};           // width of the ragged piece past a free end: at the card, at the back layer
    float fringeDir[2][2][2] = {};     // x, z: which way it goes
    float fringeDrop[2][2] = {};       // how far its outer foot goes down
};
struct Quad { unsigned short ids[4]; float away[3]; float depth, width; Body body; };

inline Ragged FindRagged(const unsigned char *alpha, int aw, int ah) {
    Ragged r;
    // Rows of sky over every column, and how they are spread: outer = nearly the highest crown,
    // inner = under nearly every dip.
    std::vector<int> sky(aw, ah), rows(ah + 1, 0);
    for (int x = 0; x < aw; x++) { for (int y = 0; y < ah; y++) if (alpha[y * aw + x] >= 128) { sky[x] = y; break; } rows[sky[x]]++; }
    int outer = 0, inner = 0, seen = 0;
    for (int y = 0; y <= ah; y++) {
        if (seen <= aw / 50) outer = y;
        if (seen < aw * 0.92f) inner = y;
        seen += rows[y];
    }
    r.outer = std::fmax(0.f, float(outer) / ah - 0.02f); r.inner = float(inner) / ah + 0.03f;
    // The longest run of columns that are solid there.
    for (int x = 0; x < aw;) {
        if (sky[x] > inner) { x++; continue; }
        const int x0 = x;
        while (x < aw && sky[x] <= inner) x++;
        if (float(x - x0) / aw > r.s1 - r.s0) { r.s0 = float(x0) / aw; r.s1 = float(x) / aw; }
    }
    r.ok = r.inner < 0.6f && r.s1 - r.s0 >= 0.25f;
    const int edge = aw / 32 > 0 ? aw / 32 : 1, gap = ah / 16;
    for (int e = 0; e < 2; e++) {
        int best0 = 0, best1 = 0, start = -1, last = 0;
        for (int y = 0; y < ah; y++) {
            bool on = false;
            for (int k = 0; k < edge; k++) on |= alpha[y * aw + (e ? aw - 1 - k : k)] >= 128;
            if (!on) continue;
            if (start < 0 || y - last > gap + 1) start = y;
            last = y;
            if (y + 1 - start > best1 - best0) { best0 = start; best1 = y + 1; }
        }
        if (best1 - best0 >= kFringeEdge * ah) { r.top[e] = float(best0) / ah; r.foot[e] = float(best1) / ah; }
    }
    return r;
}

inline bool BuildTemplate(const unsigned char *alpha, int aw, int ah, Template &out) {
    out = Template();
    if (!alpha || aw < 8 || ah < 8 || aw > 1024 || ah > 1024) return false;
    int best = -1, opaque = 0;
    for (int y = 0; y < ah; y++)
        for (int x = 0; x < aw; x++) {
            int a = alpha[y * aw + x];
            if (a > best) best = a;
            if (a >= 128) opaque++;
        }
    if (best < 128 || opaque < aw) return false;   // nearly empty card: nothing to give volume
    int bottomRows = ah / 4 > 0 ? ah / 4 : 1, bottom = 0;
    for (int y = ah - bottomRows; y < ah; y++)
        for (int x = 0; x < aw; x++) bottom += alpha[y * aw + x] >= 128;
    out.dense = bottom >= kDenseBottom * bottomRows * aw;
    out.ragged = FindRagged(alpha, aw, ah);

    auto vert = [&](float u, float v, float off, float s, float t, float shade, unsigned char kind, unsigned char nrm) {
        out.v.push_back({u, v, off, s, t, shade, kind, nrm});
        return (unsigned short)(out.v.size() - 1);
    };
    auto quad = [&](unsigned short a, unsigned short b, unsigned short c, unsigned short d) {
        unsigned short f[] = {a, b, c, a, c, d};
        out.i.insert(out.i.end(), f, f + 6);
    };
    auto card = [&](float off, float shade) {
        // In braces, not as arguments of quad(): their order is not fixed and Windows builds took them backwards.
        const unsigned short c[4] = {vert(0, 0, off, 0, 0, shade, kLayer, kCard), vert(1, 0, off, 1, 0, shade, kLayer, kCard),
                                     vert(1, 1, off, 1, 1, shade, kLayer, kCard), vert(0, 1, off, 0, 1, shade, kLayer, kCard)};
        quad(c[0], c[1], c[2], c[3]);
    };
    auto section = [&](Range &r, size_t first) { r.first = (unsigned short)first; r.count = (unsigned short)(out.i.size() - first); };
    card(1, kBackShade);
    section(out.back, 0);
    if (out.dense) {
        // Forest walls and hedge rows: two more textured layers between the
        // card and the back card. Every face samples the card's own texture,
        // so an oblique or low view shows layered foliage, never flat slabs
        // (single-texel caps read as grey concrete walls on tall forest strips).
        // The nearer layer first, so it hides the next one.
        const float shade[4] = {1, kMidShade, (kMidShade + kBackShade) * 0.5f, kBackShade};
        size_t first = out.i.size();
        card(kRows[0], shade[1]);
        card(kRows[1], shade[2]);
        section(out.layers, first);
        // Free ends: the card's own foliage carried round the corner to the back
        // layer, mirrored at the post so the texture runs on. s is set per quad.
        for (int end = 0; end < 2; end++) {
            first = out.i.size();
            unsigned short row[4][2];
            for (int r = 0; r < 4; r++) for (int v = 0; v < 2; v++) row[r][v] = vert(end, v, r, end, v, shade[r], kWrap, kSide);
            for (int r = 0; r < 3; r++) quad(row[r][0], row[r + 1][0], row[r + 1][1], row[r][1]);
            section(out.wrap[end], first);
        }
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
    const size_t firstBlade = out.i.size();
    for (int x = 0; x < aw;) {
        if (!tree[x]) { x++; continue; }
        int x0 = x;
        while (x < aw && tree[x]) x++;
        if (x - x0 < 2) continue;
        float u0 = float(x0) / aw, u1 = float(x) / aw, uc = (u0 + u1) * 0.5f, w = u1 - u0;
        // Blade perpendicular to the card through the tree's centre column,
        // reaching from the card plane straight away from the road.
        const unsigned short c[4] = {vert(uc, 0, 0, u0, 0, kBladeShade, kBlade, kSide), vert(uc, 0, w, u1, 0, kBladeShade, kBlade, kSide),
                                     vert(uc, 1, w, u1, 1, kBladeShade, kBlade, kSide), vert(uc, 1, 0, u0, 1, kBladeShade, kBlade, kSide)};
        quad(c[0], c[1], c[2], c[3]);
        out.trees++;
    }
    section(out.blades, firstBlade);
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
    for (int e = 0; e < 2; e++) { q.body.reach[e][0] = q.away[0] * q.depth; q.body.reach[e][1] = q.away[2] * q.depth; }
    out = q;
    return true;
}

// Drop of the foot at one end, `f` body depths behind the card.
inline float Drop(const Quad &q, int end, float f) {
    const float *d = q.body.drop[end], far = kDepthMax / q.depth;
    float x0 = 0, y0 = 0;
    for (int r = 0; r < kRowCount; r++) {
        const float x1 = r < 3 ? kRows[r] : far;
        if (f <= x1 && x1 > x0) return y0 + (d[r] - y0) * (f - x0) / (x1 - x0);
        if (x1 > x0) { x0 = x1; y0 = d[r]; }
    }
    return y0;
}
// How far layer row r (0..2) draws in at a free end, as a fraction of the card's width.
inline float DrawIn(const Quad &q, int end, int r) {
    if (!q.body.open[end]) return 0;
    const float len = std::sqrt(q.body.reach[end][0] * q.body.reach[end][0] + q.body.reach[end][1] * q.body.reach[end][1]);
    const float most = std::fmin(1.f, kRoundWidth * q.width / std::fmax(1e-3f, len * kRound[2]));
    return kRound[r] * len * most / q.width;
}

// Which part of the card's picture a layer shows at u. Behind a dense card each layer has its own way: mirrored, closer up, or
// both. All alike, seen from the side the same knob of the outline stood there four times in a row. The bare trees of a
// sparse card must stay where their blades are.
inline float LayerPicture(const Template &tpl, int row, float u) {
    if (!tpl.dense || row < 1 || row > 3) return u;
    constexpr float from[3] = {1.f, 0.14f, 0.92f}, to[3] = {0.f, 0.86f, 0.10f};
    return from[row - 1] + (to[row - 1] - from[row - 1]) * u;
}

// Expand one quad into `out` (tpl.v.size() vertices) from the LIVE source
// vertices, so runtime lighting/fog rewrites of the original colours show.
inline void Expand(const Template &tpl, const Quad &q, const MeshVertexF *live, GfxVertex *out) {
    const MeshVertexF *c[4] = {&live[q.ids[0]], &live[q.ids[1]], &live[q.ids[2]], &live[q.ids[3]]};
    const MeshVertexF &a = *c[0];
    float down[3] = {c[2]->x - a.x, c[2]->y - a.y, c[2]->z - a.z};
    float dl = std::sqrt(down[0] * down[0] + down[1] * down[1] + down[2] * down[2]);
    float up[3] = {0, 1, 0};
    if (dl > 1e-5f) for (int k = 0; k < 3; k++) up[k] = -down[k] / dl;
    float side[3] = {up[1] * q.away[2] - up[2] * q.away[1], up[2] * q.away[0] - up[0] * q.away[2], up[0] * q.away[1] - up[1] * q.away[0]};
    float card[3] = {-q.away[0], -q.away[1], -q.away[2]};
    const float *normals[3] = {card, up, side};
    const unsigned char *col[4];
    for (int k = 0; k < 4; k++) col[k] = (const unsigned char *)&c[k]->diffuseColour;
    // Where each layer meets a free end, and how much foliage the way round takes.
    float in[2][3], arc[2][4];
    for (int e = 0; e < 2; e++) {
        const float len = std::sqrt(q.body.reach[e][0] * q.body.reach[e][0] + q.body.reach[e][1] * q.body.reach[e][1]);
        arc[e][0] = 0;
        for (int r = 0; r < 3; r++) {
            in[e][r] = DrawIn(q, e, r);
            const float dx = (in[e][r] - (r ? in[e][r - 1] : 0)) * q.width, dz = len / 3;
            arc[e][r + 1] = std::fmin(1.f, arc[e][r] + std::sqrt(dx * dx + dz * dz) / q.width);
        }
    }
    for (size_t i = 0; i < tpl.v.size(); i++) {
        const TVertex &t = tpl.v[i];
        float u = t.u, f = t.off, s = t.s;
        const int end = t.u > 0.5f;
        if (t.kind == kBlade) f = std::fmin(kDepthMax, t.off * q.width) / q.depth;
        else {
            const int row = t.kind == kWrap ? int(t.off) : int(t.off * 3 + 0.5f);   // 0 = the card itself
            if (row > 0) u = end ? 1 - in[1][row - 1] : in[0][row - 1];
            if (t.kind == kWrap) { f = row / 3.f; s = end ? 1 - arc[1][row] : arc[0][row]; }
            else s = LayerPicture(tpl, row, u);
        }
        float w[4] = {(1 - u) * (1 - t.v), u * (1 - t.v), (1 - u) * t.v, u * t.v};
        GfxVertex &o = out[i];
        o.x = a.x * w[0] + c[1]->x * w[1] + c[2]->x * w[2] + c[3]->x * w[3];
        o.y = a.y * w[0] + c[1]->y * w[1] + c[2]->y * w[2] + c[3]->y * w[3];
        o.z = a.z * w[0] + c[1]->z * w[1] + c[2]->z * w[2] + c[3]->z * w[3];
        const float rx = q.body.reach[0][0] * (1 - u) + q.body.reach[1][0] * u, rz = q.body.reach[0][1] * (1 - u) + q.body.reach[1][1] * u;
        if (t.kind == kBlade) f = std::fmin(f, kDepthMax / std::fmax(1e-3f, std::sqrt(rx * rx + rz * rz)));
        o.x += rx * f; o.z += rz * f;
        for (int e = 0; e < 2; e++) {
            const float drop = Drop(q, e, f), share = e ? u : 1 - u;
            if (drop <= 0 || share <= 0) continue;
            const float topDrop = std::fmax(0.f, drop - kStretch * (c[e]->y - c[2 + e]->y));
            o.y -= share * (topDrop * (1 - t.v) + drop * t.v);
        }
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
        o.u0 = s; o.v0 = t.t; o.u1 = 0; o.v1 = 0;
    }
}

// Ground direction of the ragged piece past an end: on along the row (`on`, unit), turned away from the road.
inline void FringeDir(const float on[2], const float away[3], int layer, float out[2]) {
    for (int k = 0; k < 2; k++) out[k] = on[k] + kFringeTurn[layer] * away[k * 2];
    const float l = std::sqrt(out[0] * out[0] + out[1] * out[1]);
    if (l > 1e-5f) { out[0] /= l; out[1] /= l; }
}
inline bool HasFringe(const Template &tpl, const Quad &q, int end, int layer) {
    return tpl.ragged.ok && tpl.ragged.foot[end] > 0 && q.body.fringe[end][layer] > 0;
}
// Vertices ExpandFringe writes for this card; most cards have no free end and need none.
inline size_t FringeCount(const Template &tpl, const Quad &q) {
    size_t n = 0;
    for (int e = 0; e < 2; e++) for (int l = 0; l < 2; l++) if (HasFringe(tpl, q, e, l)) n += kFringeRows * 2;
    return n;
}
// The pieces at the card come first. Pairs of inner, outer from the top down.
inline void ExpandFringe(const Template &tpl, const Quad &q, const MeshVertexF *live, GfxVertex *out) {
    const Ragged &g = tpl.ragged;
    for (int l = 0; l < 2; l++) for (int e = 0; e < 2; e++) {
        if (!HasFringe(tpl, q, e, l)) continue;
        const MeshVertexF &top = live[q.ids[e]], &foot = live[q.ids[2 + e]], &topIn = live[q.ids[1 - e]], &footIn = live[q.ids[3 - e]];
        const float height = top.y - foot.y, width = q.body.fringe[e][l], inset = l ? DrawIn(q, e, 2) : 0;
        const float *dir = q.body.fringeDir[e][l];
        // Texels as large as on the card, from another place for every end.
        const float run = std::fmin(g.s1 - g.s0, height * (g.foot[e] - g.top[e]) / q.width), at = std::fabs(foot.x * 0.37f + foot.z * 0.73f) + l * 0.5f;
        const float s0 = g.s0 + (at - std::floor(at)) * (g.s1 - g.s0 - run);
        const unsigned char *ct = (const unsigned char *)&top.diffuseColour, *cf = (const unsigned char *)&foot.diffuseColour;
        const float stretch = kStretch * height, back = l ? Drop(q, e, 1) : 0;
        for (int r = 0; r < kFringeRows; r++) {
            const float v = g.top[e] + (g.foot[e] - g.top[e]) * kFringeAt[r], shade = kFringeShade[r] * (l ? kBackShade : 1);
            for (int side = 0; side < 2; side++) {
                GfxVertex &o = *out++;
                const float x = top.x * (1 - v) + foot.x * v, y = top.y * (1 - v) + foot.y * v, z = top.z * (1 - v) + foot.z * v;
                const float xi = topIn.x * (1 - v) + footIn.x * v, yi = topIn.y * (1 - v) + footIn.y * v, zi = topIn.z * (1 - v) + footIn.z * v;
                // The inner side starts a little inside the row, behind the card, so no crack shows.
                const float move = side ? width * kFringeWidth[r] : 0, tuck = side ? 0 : std::fmin(0.06f, 0.1f * q.width), drop = side ? q.body.fringeDrop[e][l] : back;
                o.x = x + (xi - x) * inset + (l ? q.body.reach[e][0] : 0) + dir[0] * (move - tuck) + q.away[0] * tuck * 0.5f;
                o.z = z + (zi - z) * inset + (l ? q.body.reach[e][1] : 0) + dir[1] * (move - tuck) + q.away[2] * tuck * 0.5f;
                o.y = y + (yi - y) * inset - (std::fmax(0.f, drop - stretch) * (1 - v) + drop * v);
                o.nx = -q.away[0]; o.ny = -q.away[1]; o.nz = -q.away[2];
                unsigned char *dc = (unsigned char *)&o.diffuse, *sc = (unsigned char *)&o.specular;
                for (int k = 0; k < 4; k++) {
                    dc[k] = (unsigned char)((ct[k] * (1 - v) + cf[k] * v) * (k < 3 ? shade : 1) + 0.5f);
                    sc[k] = (unsigned char)(ct[4 + k] * (1 - v) + cf[4 + k] * v + 0.5f);
                }
                o.u0 = s0 + run * kFringeAt[r]; o.v0 = side ? g.outer : g.inner; o.u1 = 0; o.v1 = 0;
            }
        }
    }
}
// `far`: only one piece an end.
template<class Indices> inline void EmitFringe(const Template &tpl, const Quad &q, size_t base, bool far, bool both, Indices &out) {
    for (int l = 0; l < 2; l++) for (int e = 0; e < 2; e++) {
        if (!HasFringe(tpl, q, e, l)) continue;
        if (far && l && HasFringe(tpl, q, e, 0)) { base += kFringeRows * 2; continue; }
        for (int r = 0; r + 1 < kFringeRows; r++, base += 2) {
            const unsigned short a = (unsigned short)base, f[6] = {a, (unsigned short)(a + 1), (unsigned short)(a + 3), a, (unsigned short)(a + 3), (unsigned short)(a + 2)};
            for (int k = 0; k < 6; k += 3) {
                out.push_back(f[k]); out.push_back(f[k + 1]); out.push_back(f[k + 2]);
                if (both) { out.push_back(f[k]); out.push_back(f[k + 2]); out.push_back(f[k + 1]); }
            }
        }
        base += 2;
    }
}

// Triangles of one expanded quad whose vertices start at `base`. Closer layers
// first. `far`: without the layers between card and back card. `both`: also the other winding,
// for callers whose faces are culled (strip meshes differ in cull mode).
template<class Indices> inline void Emit(const Template &tpl, const Quad &q, size_t base, bool far, bool both, Indices &out) {
    auto add = [&](const Range &r) {
        for (int k = r.first; k < r.first + r.count; k += 3) {
            const unsigned short f[3] = {(unsigned short)(base + tpl.i[k]), (unsigned short)(base + tpl.i[k + 1]), (unsigned short)(base + tpl.i[k + 2])};
            out.push_back(f[0]); out.push_back(f[1]); out.push_back(f[2]);
            if (both) { out.push_back(f[0]); out.push_back(f[2]); out.push_back(f[1]); }
        }
    };
    for (int e = 0; e < 2; e++) if (q.body.open[e]) add(tpl.wrap[e]);
    if (!far) add(tpl.layers);
    add(tpl.blades);
    add(tpl.back);
}
}
#endif
