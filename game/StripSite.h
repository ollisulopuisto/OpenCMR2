#ifndef OPENCMR2_STRIP_SITE_H
#define OPENCMR2_STRIP_SITE_H
// Where a strip card stands in its stage: which of its ends are free, how it
// turns at a post it shares with the next card, and where the drawn ground is
// behind it. Read once from the stage's own files (temp.c3d as it will be
// drawn, temp.sht), used only to shape the visual bodies of StripVolume.h,
// StripHedge.h and BrushRelief.h. Nothing here is ever written back, and
// collision, contact and the source cards are not involved.
#include "StripVolume.h"
#include "BrushRelief.h"
#include "MeshVertex.h"
#pragma push_macro("rand")
#undef rand
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>
#pragma pop_macro("rand")
namespace StripSite {
constexpr float kPost = 0.35f;        // ends this close in plan stand on the same post
constexpr float kReach = 8.0f;        // ground kept this far around the strips
constexpr float kSink = 0.03f;        // body feet end just under the ground
constexpr float kMiter = 1.5f;        // longest joint offset, times the body depth
constexpr float kMaxStep = 1.6f;      // steepest drop followed: units down per unit back
constexpr float kMaxDrop = 5.0f;      // deepest foot below the card's own
constexpr float kFringeClear = 12.0f; // from here on a ragged end may lie nearer the route than its post
constexpr float kBendMin = 0.12f;     // sine of the smallest bend that hides the next card like a cut
constexpr float kBendSeen = 250.0f;   // from this far along the road
constexpr float kNoGround = -1e30f;

inline uint32_t U32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
inline uint32_t U16(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }
inline float F32(const uint8_t *p) { float v; memcpy(&v, p, 4); return v; }
inline uint64_t Cell(double x, double z, double size) {
    return (uint64_t(uint32_t((int32_t)std::floor(x / size))) << 32) | uint32_t((int32_t)std::floor(z / size));
}

// Texture names of roadside vegetation, as in tools/scenery-patch/strip_inventory.py.
inline bool Vegetation(const char *name) {
    for (const char *p : {"tre", "bsh", "hdg", "tsh", "shr", "fir", "sap", "bush", "hed", "grs", "plt", "fol", "pal"})
        if (!strncmp(name, p, strlen(p))) return true;
    return false;
}

// Checked walk over the triangles of a "PP_F" stage model.
class Model {
    const uint8_t *b = nullptr;
    size_t meshes = 0, tris = 0, verts = 0, names = 0, size = 0;
public:
    size_t meshCount = 0;
    struct Part { size_t tri = 0, triCount = 0, vert = 0, vertCount = 0; uint32_t flags = 0; };
    bool Open(const uint8_t *data, size_t n) {
        if (!data || n < 48 || n > 64u * 1024 * 1024 || memcmp(data, "PP_F", 4)) return false;
        b = data; size = n; meshes = 48 + size_t(U16(b + 24)) * 396; meshCount = U16(b + 26) + size_t(U16(b + 28));
        tris = meshes + meshCount * 288 + size_t(U16(b + 28)) * 160 + size_t(U16(b + 30)) * 136 + size_t(U16(b + 40)) * 28;
        verts = tris + size_t(U32(b + 32)) * 76; names = U32(b + 12);
        return verts <= n;
    }
    bool Mesh(size_t i, Part &p) const {
        const uint8_t *m = b + meshes + i * 288;
        p.vert = verts + U32(m + 12); p.vertCount = U32(m + 16); p.tri = tris + U32(m + 36); p.triCount = U32(m + 40); p.flags = U32(m + 48);
        return p.vert <= size && p.vertCount <= (size - p.vert) / 48 && p.tri <= verts && p.triCount <= (verts - p.tri) / 76;
    }
    int Texture(const Part &p, size_t t) const { return (int)U32(b + p.tri + t * 76 + 4); }
    // False when a corner index leaves the mesh.
    bool Corner(const Part &p, size_t t, int k, uint32_t &id, MeshVertexF &v) const {
        id = U16(b + p.tri + t * 76 + 64 + k * 2);
        if (id >= p.vertCount) return false;
        memcpy(&v, b + p.vert + size_t(id) * 48, 48);
        return true;
    }
    std::vector<char> VegetationTextures() const {
        std::vector<char> r;
        for (size_t at = names; at + 260 <= size && b[at]; at += 260) {
            char s[261]; memcpy(s, b + at, 260); s[260] = 0;
            for (char *c = s; *c; c++) if (*c >= 'A' && *c <= 'Z') *c += 32;
            const char *leaf = strrchr(s, '\\'); r.push_back(Vegetation(leaf ? leaf + 1 : s));
        }
        return r;
    }
};

// The drawn ground near the strips.
class Ground {
    struct Tri { float x[3], y[3], z[3]; };
    std::vector<Tri> tris;
    std::unordered_map<uint64_t, std::vector<uint32_t>> grid;
    static constexpr double kCell = 8;
public:
    void Clear() { tris.clear(); tris.shrink_to_fit(); grid.clear(); }
    size_t Size() const { return tris.size(); }
    void Add(const float x[3], const float y[3], const float z[3], const std::unordered_map<uint64_t, char> *near) {
        const double x0 = std::min({x[0], x[1], x[2]}), x1 = std::max({x[0], x[1], x[2]}), z0 = std::min({z[0], z[1], z[2]}), z1 = std::max({z[0], z[1], z[2]});
        if (!(x1 - x0 < 2000) || !(z1 - z0 < 2000)) return;
        // Walls carry no foot.
        const double ax = x[1] - x[0], ay = y[1] - y[0], az = z[1] - z[0], bx = x[2] - x[0], by = y[2] - y[0], bz = z[2] - z[0];
        const double nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx;
        if (std::fabs(ny) < 0.02 * std::sqrt(nx * nx + ny * ny + nz * nz) || ny == 0) return;
        bool kept = false;
        for (double cx = std::floor(x0 / kCell) * kCell + kCell / 2; cx - kCell / 2 <= x1; cx += kCell)
            for (double cz = std::floor(z0 / kCell) * kCell + kCell / 2; cz - kCell / 2 <= z1; cz += kCell) {
                const uint64_t key = Cell(cx, cz, kCell);
                if (near && !near->count(key)) continue;
                if (!kept) { kept = true; tris.push_back({{x[0], x[1], x[2]}, {y[0], y[1], y[2]}, {z[0], z[1], z[2]}}); }
                grid[key].push_back(uint32_t(tris.size() - 1));
            }
    }
    static void Mark(std::unordered_map<uint64_t, char> &near, double x, double z) {
        for (double dx = -kReach; dx <= kReach; dx += kReach) for (double dz = -kReach; dz <= kReach; dz += kReach) near[Cell(x + dx, z + dz, kCell)] = 1;
    }
    // Ground height on the level nearest to y; false when none is drawn there.
    bool At(double x, double z, double y, double &h) const {
        auto it = grid.find(Cell(x, z, kCell));
        if (it == grid.end()) return false;
        bool any = false;
        for (uint32_t i : it->second) {
            const Tri &t = tris[i];
            const double ax = double(t.x[1]) - t.x[0], az = double(t.z[1]) - t.z[0], bx = double(t.x[2]) - t.x[0], bz = double(t.z[2]) - t.z[0], d = ax * bz - az * bx;
            if (std::fabs(d) < 1e-9) continue;
            const double px = x - t.x[0], pz = z - t.z[0], v = (px * bz - pz * bx) / d, w = (ax * pz - az * px) / d, u = 1 - v - w;
            if (u < -1e-4 || v < -1e-4 || w < -1e-4) continue;
            const double g = u * t.y[0] + v * t.y[1] + w * t.y[2];
            if (!any || std::fabs(g - y) < std::fabs(h - y)) { h = g; any = true; }
        }
        return any;
    }
};

struct Strip {
    MeshVertexF c[4];            // UV-corner order, as drawn (crest offsets included)
    float key[6];                // source corners 0 and 3
    float away[3] = {0, 0, 0}, depth = 0;
    int texture = -1; bool scene = false;   // texture index in temp.sht, or in temp.c3d
    bool body = false;           // gets a 3D body at all
    int next[2] = {-1, -1};      // strip * 2 + end sharing the post, -1: free
    float bend[2][2] = {};       // x, z out of the bend at a shared post the row turns out of sight at; the first of the two cards has it
    bool on[2] = {false, false}; // free, but another card goes on from there (or back along this one)
};

class Site {
    std::vector<Strip> strips;
    std::unordered_map<uint64_t, std::vector<int>> byPlace;
    Ground ground;
    bool joined = false;
    static uint64_t Place(const MeshVertexF *c) { return Cell(std::round((c[0].x + c[3].x) * 50), std::round((c[0].z + c[3].z) * 50), 1); }
    static void Post(const Strip &s, int end, float &x, float &z) { x = s.c[2 + end].x; z = s.c[2 + end].z; }
    static void Into(const Strip &s, int end, float d[2]) {
        d[0] = s.c[3 - end].x - s.c[2 + end].x; d[1] = s.c[3 - end].z - s.c[2 + end].z;
        const float l = std::sqrt(d[0] * d[0] + d[1] * d[1]); if (l > 1e-5f) { d[0] /= l; d[1] /= l; }
    }
public:
    // offset(x, y, z): what the drawn scenery is moved by there (rounded crests), or null.
    template<class Offset> bool Load(const uint8_t *scene, size_t sceneSize, const uint8_t *scenery, size_t scenerySize, Offset offset) {
        Clear();
        Model road, sht; const bool haveRoad = road.Open(scene, sceneSize);
        for (Model *m : {&sht, &road}) {
            if (m == &sht ? !m->Open(scenery, scenerySize) : !haveRoad) continue;
            const auto veg = m->VegetationTextures();
            for (size_t i = 0; i < m->meshCount; i++) {
                Model::Part p; if (!m->Mesh(i, p) || !(p.flags & 0x800) || (p.flags & 2)) continue;
                for (size_t t = 0; t + 1 < p.triCount;) {
                    const int tex = m->Texture(p, t); size_t end = t; while (end < p.triCount && m->Texture(p, end) == tex) end++;
                    if (tex >= 0 && size_t(tex) < veg.size() && veg[tex] && (end - t) % 2 == 0) for (; t < end; t += 2) AddQuad(*m, p, t, m == &road, offset);
                    t = end;
                }
            }
        }
        if (strips.empty() || !haveRoad) { const bool any = !strips.empty(); if (!any) Clear(); return any; }
        std::unordered_map<uint64_t, char> near;
        for (auto &s : strips) {
            const float dx = s.c[3].x - s.c[2].x, dz = s.c[3].z - s.c[2].z, l = std::sqrt(dx * dx + dz * dz); const int n = std::min(400, 1 + int(l / kReach));
            for (int i = 0; i <= n; i++) Ground::Mark(near, s.c[2].x + dx * i / n, s.c[2].z + dz * i / n);
        }
        const auto veg = road.VegetationTextures();
        for (size_t i = 0; i < road.meshCount; i++) {
            Model::Part p; if (!road.Mesh(i, p) || (p.flags & 2)) continue;
            for (size_t t = 0; t < p.triCount; t++) {
                const int tex = road.Texture(p, t); if (tex >= 0 && size_t(tex) < veg.size() && veg[tex]) continue;
                float x[3], y[3], z[3]; bool ok = true;
                for (int k = 0; k < 3 && ok; k++) { uint32_t id; MeshVertexF v; ok = road.Corner(p, t, k, id, v) && std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); if (ok) { x[k] = v.x; y[k] = v.y; z[k] = v.z; } }
                if (ok) ground.Add(x, y, z, &near);
            }
        }
        return true;
    }
    void Clear() { strips.clear(); strips.shrink_to_fit(); byPlace.clear(); ground.Clear(); joined = false; }
    bool Ready() const { return !strips.empty(); }
    const std::vector<Strip> &Strips() const { return strips; }
    const Ground &Land() const { return ground; }
    template<class Offset> void AddQuad(const Model &m, const Model::Part &p, size_t t, bool scene, Offset offset) {
        Strip s; s.texture = m.Texture(p, t); unsigned mask = 0; uint32_t ids[4];
        for (int k = 0; k < 6; k++) {
            uint32_t id; MeshVertexF v; if (!m.Corner(p, t + k / 3, k % 3, id, v)) return;
            const float u = v.textureCoordinates[0][0], w = v.textureCoordinates[0][1];
            if ((u != 0 && u != 1) || (w != 0 && w != 1)) return;
            const int slot = int(u) + 2 * int(w);
            if (mask & (1u << slot)) { if (ids[slot] != id) return; continue; }
            mask |= 1u << slot; ids[slot] = id; s.c[slot] = v;
        }
        s.scene = scene; if (mask == 15) Add(s, offset);
    }
    template<class Offset> void Add(Strip s, Offset offset) {
        for (auto &v : s.c) if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z)) return;
        const float key[6] = {s.c[0].x, s.c[0].y, s.c[0].z, s.c[3].x, s.c[3].y, s.c[3].z};
        std::copy(key, key + 6, s.key);
        byPlace[Place(s.c)].push_back((int)strips.size());
        for (auto &v : s.c) v.y += offset(v.x, v.y, v.z);
        strips.push_back(s);
    }
    void AddGround(const float x[3], const float y[3], const float z[3]) { ground.Add(x, y, z, nullptr); }

    // Which side every strip's body goes to, then which ends meet on one post.
    // Two strips are one row when they share a post and go different ways from it.
    void Join(const float *routeXZ, int nodes) {
        joined = true;
        const unsigned short ids[4] = {0, 1, 2, 3};
        std::unordered_map<uint64_t, std::vector<int>> posts;
        for (size_t i = 0; i < strips.size(); i++) {
            Strip &s = strips[i]; StripVolume::Quad q; s.next[0] = s.next[1] = -1;
            s.body = StripVolume::FitQuad(s.c, ids, routeXZ, nodes, q);
            if (!s.body) continue;
            for (int k = 0; k < 3; k++) s.away[k] = q.away[k];
            s.depth = q.depth;
            for (int e = 0; e < 2; e++) { float x, z; Post(s, e, x, z); posts[Cell(x, z, 1)].push_back(int(i) * 2 + e); }
        }
        struct Pair { float score; int a, b; };
        std::vector<Pair> pairs;
        for (size_t i = 0; i < strips.size(); i++) for (int e = 0; e < 2; e++) {
            const Strip &s = strips[i]; if (!s.body) continue;
            const int self = int(i) * 2 + e; float x, z, d[2]; Post(s, e, x, z); Into(s, e, d);
            for (int gx = -1; gx <= 1; gx++) for (int gz = -1; gz <= 1; gz++) {
                auto it = posts.find(Cell(double(x) + gx, double(z) + gz, 1)); if (it == posts.end()) continue;
                for (int other : it->second) {
                    if (other <= self || other / 2 == int(i)) continue;
                    const Strip &o = strips[other / 2]; float ox, oz, od[2]; Post(o, other & 1, ox, oz); Into(o, other & 1, od);
                    if ((ox - x) * (ox - x) + (oz - z) * (oz - z) > kPost * kPost) continue;
                    // One above the other (a bank with two rows): no shared post.
                    const float top = std::min(s.c[e].y, o.c[other & 1].y), foot = std::max(s.c[2 + e].y, o.c[2 + (other & 1)].y);
                    if (top - foot < 0.25f * std::min(s.c[e].y - s.c[2 + e].y, o.c[other & 1].y - o.c[2 + (other & 1)].y)) continue;
                    const float along = d[0] * od[0] + d[1] * od[1], sides = s.away[0] * o.away[0] + s.away[2] * o.away[2];
                    if (along > 0.7f || sides < -0.2f) continue;   // the same way back (a doubled card), or bodies on opposite sides
                    pairs.push_back({along - sides, self, other});
                }
            }
        }
        std::sort(pairs.begin(), pairs.end(), [](const Pair &p, const Pair &q) { return p.score != q.score ? p.score < q.score : p.a != q.a ? p.a < q.a : p.b < q.b; });
        for (auto &p : pairs) {
            int &a = strips[p.a / 2].next[p.a & 1], &b = strips[p.b / 2].next[p.b & 1];
            if (a < 0 && b < 0) { a = p.b; b = p.a; }
        }
        MarkOn(); MarkBends(routeXZ, nodes);
    }
    // Shared posts that are an outline from somewhere on the road: one card seen from its front, the other from behind.
    void MarkBends(const float *routeXZ, int nodes) {
        for (size_t i = 0; i < strips.size(); i++) for (int e = 0; e < 2; e++) {
            Strip &s = strips[i]; s.bend[e][0] = s.bend[e][1] = 0;
            if (!s.body || s.next[e] < int(i) * 2) continue;
            const Strip &o = strips[s.next[e] / 2]; float x, z, in[2], on[2]; Post(s, e, x, z); Into(s, e, in); Into(o, s.next[e] & 1, on);
            const float m[2] = {s.away[0] + o.away[0], s.away[2] + o.away[2]}, l = std::hypot(m[0], m[1]);
            const float ab = in[0] * o.away[0] + in[1] * o.away[2], ba = on[0] * s.away[0] + on[1] * s.away[2];
            if (l < 0.5f || std::min(std::fabs(ab), std::fabs(ba)) < kBendMin || ab * ba < 0) continue;   // straight on
            const float side = ab > 0 ? -1.f : 1.f;   // bends out towards the road, or away from it
            for (int n = 0; n < nodes; n++) {
                const float dx = routeXZ[n * 2] - x, dz = routeXZ[n * 2 + 1] - z, d = std::hypot(dx, dz); if (d > kBendSeen || d < 1) continue;
                const float a = (dx * s.away[0] + dz * s.away[2]) / d, b = (dx * o.away[0] + dz * o.away[2]) / d;
                if (std::min(a, b) < -0.02f && std::max(a, b) > 0) { s.bend[e][0] = side * m[0] / l; s.bend[e][1] = side * m[1] / l; break; }
            }
        }
    }
    // Free ends that some card, with or without a body, goes on from: nothing may stick out there.
    void MarkOn() {
        std::unordered_map<uint64_t, std::vector<int>> posts;
        for (size_t i = 0; i < strips.size(); i++) for (int e = 0; e < 2; e++) { float x, z; Post(strips[i], e, x, z); posts[Cell(x, z, 1)].push_back(int(i) * 2 + e); strips[i].on[e] = false; }
        for (size_t i = 0; i < strips.size(); i++) for (int e = 0; e < 2; e++) {
            Strip &s = strips[i]; if (!s.body || s.next[e] >= 0) continue;
            float x, z, d[2]; Post(s, e, x, z); Into(s, e, d);
            for (int gx = -1; gx <= 1; gx++) for (int gz = -1; gz <= 1; gz++) {
                auto it = posts.find(Cell(double(x) + gx, double(z) + gz, 1)); if (it == posts.end()) continue;
                for (int other : it->second) {
                    if (other / 2 == int(i)) continue;
                    const Strip &o = strips[other / 2]; const int f = other & 1; float ox, oz, od[2]; Post(o, f, ox, oz); Into(o, f, od);
                    if ((ox - x) * (ox - x) + (oz - z) * (oz - z) > kPost * kPost || d[0] * od[0] + d[1] * od[1] > 0.7f) continue;
                    if (std::min(s.c[e].y, o.c[f].y) - std::max(s.c[2 + e].y, o.c[2 + f].y) >= 0.25f * (s.c[e].y - s.c[2 + e].y)) s.on[e] = true;
                }
            }
        }
    }
    bool Joined() const { return joined; }
    const Strip *Find(const MeshVertexF c[4]) const {
        auto it = byPlace.find(Place(c)); if (it == byPlace.end()) return nullptr;
        for (int i : it->second) {
            const Strip &s = strips[i]; const float key[6] = {c[0].x, c[0].y, c[0].z, c[3].x, c[3].y, c[3].z};
            if (s.body && std::equal(key, key + 6, s.key)) return &s;
        }
        return nullptr;
    }

    // Ground walked outwards from a card's foot at (x, y, z) along `step`, one
    // level at a time so a bridge or a tunnel roof is never mistaken for it.
    // drop[i]: how far under y the ground is after rows[i] of the way.
    void Walk(double x, double y, double z, const float reach[2], const float *rows, int n, float *drop) const {
        double level = y, h = 0; if (ground.At(x, z, level, h)) level = h;
        float last = 0;
        for (int i = 0; i < n; i++) {
            const double from = i ? rows[i - 1] : 0; const double len = std::hypot(reach[0], reach[1]) * (rows[i] - from); const int steps = std::max(1, (int)std::ceil(len));
            for (int k = 1; k <= steps; k++) { const double f = from + (rows[i] - from) * k / steps; if (ground.At(x + reach[0] * f, z + reach[1] * f, level, h)) level = h, last = float(y - h); }
            drop[i] = last;
        }
    }

    // Shapes one card's body. `depth`: how far back this body's last layer is;
    // the whole result stays on the away side. False: the card is not known.
    bool Shape(const MeshVertexF source[4], float depth, bool matchNeighbour, const float *routeXZ, int nodes, StripVolume::Body &out) const {
        const Strip *found = joined ? Find(source) : nullptr; if (!found) return false;
        const Strip &s = *found; out = StripVolume::Body();
        out.placed = true;
        const float rows[StripVolume::kRowCount] = {StripVolume::kRows[0], StripVolume::kRows[1], StripVolume::kRows[2], std::max(1.f, StripVolume::kDepthMax / depth)};
        const float width = std::hypot(s.c[3].x - s.c[2].x, s.c[3].z - s.c[2].z);
        for (int e = 0; e < 2; e++) {
            float dir[2] = {s.away[0], s.away[2]}, d = depth; out.open[e] = s.next[e] < 0;
            if (s.next[e] >= 0) {
                const Strip &o = strips[s.next[e] / 2]; if (matchNeighbour) d = (depth + o.depth) * 0.5f;
                const float k = 1 / std::max(0.4f, 1 + s.away[0] * o.away[0] + s.away[2] * o.away[2]);
                float m[2] = {(s.away[0] + o.away[0]) * k, (s.away[2] + o.away[2]) * k};
                const float l = std::hypot(m[0], m[1]), most = std::min(kMiter, StripVolume::kDepthMax / d); if (l > most) { m[0] *= most / l; m[1] *= most / l; }
                dir[0] = m[0]; dir[1] = m[1];
                float px, pz; Post(s, e, px, pz);
                const float now = BrushRelief::RouteDistance(routeXZ, nodes, px, pz), moved = BrushRelief::RouteDistance(routeXZ, nodes, px + dir[0] * d, pz + dir[1] * d);
                if (moved < now - 1e-3f && moved < BrushRelief::kClearDist) { dir[0] = s.away[0]; dir[1] = s.away[2]; }
            }
            const MeshVertexF &top = s.c[e], &foot = s.c[2 + e]; const float height = top.y - foot.y, most = std::min(kMaxDrop, height);
            for (float shrink : {1.f, 0.7f, 0.45f, 0.25f}) {
                out.reach[e][0] = dir[0] * d * shrink; out.reach[e][1] = dir[1] * d * shrink;
                const float len = std::hypot(out.reach[e][0], out.reach[e][1]);
                Walk(foot.x, foot.y, foot.z, out.reach[e], rows, StripVolume::kRowCount, out.drop[e]);
                if (out.drop[e][StripVolume::kBackRow] <= std::min(most, 0.5f + kMaxStep * len)) break;
            }
        }
        // Between the posts the foot is a straight line; push it down where the ground sags.
        const int n = std::max(2, std::min(16, (int)std::ceil(width / 2)));
        float sag[StripVolume::kRowCount] = {};
        for (int i = 1; i < n; i++) {
            const float u = float(i) / n; float reach[2], g[StripVolume::kRowCount];
            for (int k = 0; k < 2; k++) reach[k] = out.reach[0][k] * (1 - u) + out.reach[1][k] * u;
            Walk(s.c[2].x * (1 - u) + s.c[3].x * u, s.c[2].y * (1 - u) + s.c[3].y * u, s.c[2].z * (1 - u) + s.c[3].z * u, reach, rows, StripVolume::kRowCount, g);
            for (int r = 0; r < StripVolume::kRowCount; r++) sag[r] = std::max(sag[r], g[r] - std::max(0.f, out.drop[0][r]) * (1 - u) - std::max(0.f, out.drop[1][r]) * u);
        }
        for (int e = 0; e < 2; e++) {
            const float most = std::min(kMaxDrop, s.c[e].y - s.c[2 + e].y);
            for (int r = 0; r < StripVolume::kRowCount; r++) out.drop[e][r] = std::max(0.f, std::min(most, std::max(0.f, out.drop[e][r]) + sag[r] + kSink));
        }
        for (int e = 0; e < 2; e++) if (out.open[e] ? !s.on[e] : s.bend[e][0] != 0 || s.bend[e][1] != 0) Fringe(s, e, depth, width, routeXZ, nodes, out);
        return true;
    }
    // Room for the ragged piece past a free end (StripVolume::ExpandFringe): narrower or left out
    // where it would come nearer a close road or hang over a steep fall.
    void Fringe(const Strip &s, int e, float depth, float width, const float *routeXZ, int nodes, StripVolume::Body &out) const {
        const MeshVertexF &foot = s.c[2 + e]; const float height = s.c[e].y - foot.y;
        float in[2], on[2]; Into(s, e, in); on[0] = -in[0]; on[1] = -in[1];
        StripVolume::Quad q = {}; q.body = out; q.depth = depth; q.width = std::max(width, 1e-3f);
        const float post = BrushRelief::RouteDistance(routeXZ, nodes, foot.x, foot.z), inset = StripVolume::DrawIn(q, e, 2) * width;
        for (int l = 0; l < 2; l++) {
            if (!out.open[e] && (l == 1) != (s.bend[e][0] * s.away[0] + s.bend[e][1] * s.away[2] > 0)) continue;
            const double x = foot.x + (l ? out.reach[e][0] + in[0] * inset : 0), z = foot.z + (l ? out.reach[e][1] + in[1] * inset : 0);
            const float back = l ? out.drop[e][StripVolume::kBackRow] : 0, row = 1; float *dir = out.fringeDir[e][l];
            if (out.open[e]) StripVolume::FringeDir(on, s.away, l, dir); else { dir[0] = s.bend[e][0]; dir[1] = s.bend[e][1]; }
            // Upper rows hang over the drawn ground with their own cards: their pieces hang as high, only a further fall counts.
            float hangs = 0; double land = 0;
            if (ground.At(x, z, foot.y - back, land) && foot.y - back - land > 0.5) hangs = float(foot.y - back - land);
            for (float shrink : {1.f, 0.6f, 0.35f}) {
                const float w = std::min(StripVolume::kFringeMax, StripVolume::kFringeShare * height) * shrink, reach[2] = {dir[0] * w, dir[1] * w};
                const float there = BrushRelief::RouteDistance(routeXZ, nodes, float(x + reach[0]), float(z + reach[1]));
                if (there < post - 1e-3f && there < kFringeClear) continue;
                float drop = 0; Walk(x, foot.y - back, z, reach, &row, 1, &drop);
                drop = std::max(0.f, back + drop - hangs + kSink);
                if (drop - back > 0.3f + kMaxStep * w || drop > std::min(kMaxDrop, height)) continue;
                out.fringe[e][l] = w; out.fringeDrop[e][l] = drop; break;
            }
        }
    }
};

// The Greece1 brush wall (BrushRelief::Build with volume slices) in its place:
// layers behind the wall turn with the next strip, draw in at free ends, stand
// on the ground instead of hanging at a fifth of their height, and foliage
// closes the free ends. The front layer is not touched.
inline void FitWall(const MeshVertexF c[4], const float away[3], const StripVolume::Body &body, int slices,
                    std::vector<BrushRelief::Vertex> &v, std::vector<unsigned short> &indices) {
    using namespace BrushRelief;
    StripVolume::Quad q = {}; q.body = body; q.depth = kVolumeStep * slices;
    for (int k = 0; k < 3; k++) q.away[k] = away[k];
    q.width = std::hypot(c[1].x - c[0].x, c[1].z - c[0].z);
    const size_t grid = size_t(kGridX + 1) * (kGridY + 1);
    if (!body.placed || slices < 1 || q.width < 0.5f || v.size() != grid * (2 + slices)) return;
    auto in = [&](int e, float f) {   // draw-in between the rows
        float x0 = 0, y0 = 0;
        for (int r = 0; r < 3; r++) { const float x1 = StripVolume::kRows[r], y1 = StripVolume::DrawIn(q, e, r); if (f <= x1 + 1e-4f) return y0 + (y1 - y0) * (f - x0) / (x1 - x0); x0 = x1; y0 = y1; }
        return y0;
    };
    auto place = [&](Vertex &o, float u, float t, float f, float scale) {
        const float topX = c[0].x * (1 - u) + c[1].x * u, topY = c[0].y * (1 - u) + c[1].y * u, topZ = c[0].z * (1 - u) + c[1].z * u;
        const float footX = c[2].x * (1 - u) + c[3].x * u, footY = c[2].y * (1 - u) + c[3].y * u, footZ = c[2].z * (1 - u) + c[3].z * u;
        o.x = topX * (1 - t) + footX * t + (body.reach[0][0] * (1 - u) + body.reach[1][0] * u) * f;
        o.z = topZ * (1 - t) + footZ * t + (body.reach[0][1] * (1 - u) + body.reach[1][1] * u) * f;
        o.y = (footY + (topY - footY) * scale) * (1 - t) + footY * t;
        for (int e = 0; e < 2; e++) {
            const float drop = StripVolume::Drop(q, e, f);
            o.y -= (e ? u : 1 - u) * (std::max(0.f, drop - StripVolume::kStretch * (c[e].y - c[2 + e].y)) * (1 - t) + drop * t);
        }
    };
    for (size_t i = grid; i < v.size(); i++) {
        const int layer = int(i / grid), at = int(i % grid); const float u = float(at % (kGridX + 1)) / kGridX, t = float(at / (kGridX + 1)) / kGridY;
        const float f = (layer == 1 ? kBackOffset : kVolumeStep * (layer - 1)) / q.depth, i0 = in(0, f), i1 = in(1, f);
        place(v[i], i0 + u * (1 - i0 - i1), t, f, layer == 1 ? kBackHeight : 1 + 0.05f * (layer - 1));
    }
    for (int e = 0; e < 2; e++) {
        if (!body.open[e]) continue;
        const float len = std::hypot(body.reach[e][0], body.reach[e][1]); float arc = 0, last = 0;
        const size_t first = v.size();
        for (int r = 0; r <= slices; r++) {
            const float f = float(r) / slices, inset = in(e, f), u = e ? 1 - inset : inset;
            if (r) arc = std::min(1.f, arc + std::hypot((inset - last) * q.width, len / slices) / q.width);
            last = inset;
            for (int t = 0; t < 2; t++) {
                Vertex o = {}; place(o, u, float(t), f, 1 + 0.05f * r);
                o.u = e ? 1 - arc : arc; o.v = float(t); o.shade = 0.95f - 0.07f * r;
                o.tri[0] = 0; o.tri[1] = 1; o.tri[2] = e ? 3 : 2;
                o.bary[0] = t ? 0 : 1 - u; o.bary[1] = t ? 0 : u; o.bary[2] = float(t);
                v.push_back(o);
            }
            if (r) { const unsigned short a = (unsigned short)(first + r * 2 - 2), f2[12] = {a, (unsigned short)(a + 2), (unsigned short)(a + 3), a, (unsigned short)(a + 3), (unsigned short)(a + 1), a, (unsigned short)(a + 3), (unsigned short)(a + 2), a, (unsigned short)(a + 1), (unsigned short)(a + 3)}; indices.insert(indices.end(), f2, f2 + 12); }
        }
    }
}
}
#endif
