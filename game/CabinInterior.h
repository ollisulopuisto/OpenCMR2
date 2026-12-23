#ifndef OPENCMR2_CABIN_INTERIOR_H
#define OPENCMR2_CABIN_INTERIOR_H
// Complete cockpit interior (video.cockpit_full_interior, default 0 = off).
//
// Every cockpit model has a door, a windscreen pillar and a roof rail on the
// driver's side only, and all of them stop close behind the steering wheel.
// Build() makes the missing pieces from the car's own interior:
//   1. the driver-side trim is mirrored across the car's centre line wherever
//      the passenger side has no surface of its own;
//   2. the open rear edges of doors, roof and floor are continued rearward.
// Every new vertex keeps the texture, colours and (mirrored) normal of the
// vertex it comes from, so it is lit exactly like the original.
//
// Pure helpers, no engine types; tests/cockpit_full_interior.cpp.
// Space: the interior root node's (x forward, y up, z lateral, centre z = 0).
#pragma push_macro("rand")
#undef rand
#include <algorithm>
#include <cmath>
#include <map>
#include <utility>
#include <vector>
#pragma pop_macro("rand")

namespace CabinInterior {

struct Vertex {
    float p[3], n[3], uv[2];
    unsigned diffuse, specular;
};
struct Tri {
    Vertex v[3];
    int texture;
    int vertexLit;      // lighting the source mesh asks for (kept with the triangle, see WindshieldGlass.cpp)
};

const float kOutboard = 0.6f;       // share of the half width that counts as side trim
const float kCovered = 0.06f;       // an existing surface this near makes a new piece redundant
const float kRoofStep = 0.08f, kRoofRise = 0.12f;   // the roof continues this much higher
const float kRearLength = 1.6f;     // how far behind the wheel the cabin is continued

// Node types (scene node flags, low byte) that are never cabin trim: wipers,
// the see-through sun strip (0x18), window glass, needles, the steering wheel and the lower driver's arm.
inline bool SkipNodeType(int type)
{
    return type == 0x16 || type == 0x17 || type == 0x18 || type == 0x19 || type == 0x1a || type == 0x1b ||
           type == 0x1c || type == 0x28 || type == 0x29;
}

// Parts gathered around the steering wheel (arms, dials) by their lateral
// extent. The arm's node type differs per car and is trim in others.
inline bool IsDriverPart(float zMin, float zMax, float wheelZ)
{
    return zMin > wheelZ - 0.36f && zMax < wheelZ + 0.36f && zMin * zMax >= -0.04f;
}

inline float PointTriangle2(const float *p, const Tri &t)
{
    // Ericson, closest point on triangle; squared distance.
    const float *a = t.v[0].p, *b = t.v[1].p, *c = t.v[2].p;
    auto dot = [](const float *u, const float *w) { return u[0] * w[0] + u[1] * w[1] + u[2] * w[2]; };
    float ab[3], ac[3], ap[3], bp[3], cp[3], q[3];
    for (int k = 0; k < 3; k++) { ab[k] = b[k] - a[k]; ac[k] = c[k] - a[k]; ap[k] = p[k] - a[k]; bp[k] = p[k] - b[k]; cp[k] = p[k] - c[k]; }
    const float d1 = dot(ab, ap), d2 = dot(ac, ap), d3 = dot(ab, bp), d4 = dot(ac, bp), d5 = dot(ab, cp), d6 = dot(ac, cp);
    const float vc = d1 * d4 - d3 * d2, vb = d5 * d2 - d1 * d6, va = d3 * d6 - d5 * d4;
    float s = 0, r = 0;     // q = a + s*ab + r*ac
    if (d1 <= 0 && d2 <= 0) { }
    else if (d3 >= 0 && d4 <= d3) s = 1;
    else if (d6 >= 0 && d5 <= d6) r = 1;
    else if (vc <= 0 && d1 >= 0 && d3 <= 0) s = d1 / (d1 - d3);
    else if (vb <= 0 && d2 >= 0 && d6 <= 0) r = d2 / (d2 - d6);
    else if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) { r = (d4 - d3) / ((d4 - d3) + (d5 - d6)); s = 1 - r; }
    else { const float den = va + vb + vc; if (den > 0) { s = vb / den; r = vc / den; } }
    float sum = 0;
    for (int k = 0; k < 3; k++) { q[k] = a[k] + s * ab[k] + r * ac[k]; sum += (p[k] - q[k]) * (p[k] - q[k]); }
    return sum;
}

inline bool Near(const std::vector<Tri> &tris, const float *p, float distance)
{
    for (const Tri &t : tris)
        if (PointTriangle2(p, t) < distance * distance) return true;
    return false;
}

inline bool Normal(const Tri &t, float *n)
{
    float u[3], w[3];
    for (int k = 0; k < 3; k++) { u[k] = t.v[1].p[k] - t.v[0].p[k]; w[k] = t.v[2].p[k] - t.v[0].p[k]; }
    n[0] = u[1] * w[2] - u[2] * w[1]; n[1] = u[2] * w[0] - u[0] * w[2]; n[2] = u[0] * w[1] - u[1] * w[0];
    const float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (!(l > 1e-7f)) return false;
    for (int k = 0; k < 3; k++) n[k] /= l;
    return true;
}

// Driver-side trim mirrored to the passenger side where that side is empty.
// Roof pieces count from much nearer the centre line than doors and pillars:
// headliners end short of the passenger's rail.
inline void Mirror(const std::vector<Tri> &shell, float side, float halfWidth, std::vector<Tri> &out)
{
    std::vector<Tri> passenger;
    float yMax = -1e9f;
    for (const Tri &t : shell) for (const Vertex &v : t.v) yMax = std::max(yMax, v.p[1]);
    for (const Tri &t : shell)
        if (t.v[0].p[2] * side < 0 || t.v[1].p[2] * side < 0 || t.v[2].p[2] * side < 0) passenger.push_back(t);
    for (const Tri &t : shell) {
        float zMin = 1e9f, yLow = 1e9f, cz = 0;
        for (const Vertex &v : t.v) { zMin = std::min(zMin, v.p[2] * side); yLow = std::min(yLow, v.p[1]); cz += v.p[2] * side / 3; }
        const bool roof = yLow > yMax - 0.2f;
        if (zMin <= (roof ? -0.35f * halfWidth : 0.0f) || cz < (roof ? 0.2f : kOutboard) * halfWidth) continue;
        Tri m = t;
        std::swap(m.v[1], m.v[2]);  // keep the winding facing the cabin
        for (Vertex &v : m.v) { v.p[2] = -v.p[2]; v.n[2] = -v.n[2]; }
        // Covered only when the middle and all three corner regions are.
        bool covered = true;
        for (int s = 0; s < 4 && covered; s++) {
            float p[3];
            for (int k = 0; k < 3; k++) {
                const float a = s == 1 ? 0.7f : s == 0 ? 1 / 3.0f : 0.15f, b = s == 2 ? 0.7f : s == 0 ? 1 / 3.0f : 0.15f;
                p[k] = m.v[0].p[k] * a + m.v[1].p[k] * b + m.v[2].p[k] * (1 - a - b);
            }
            covered = Near(passenger, p, kCovered);
        }
        if (!covered) out.push_back(m);
    }
}

// Open rear edges of the side, roof and floor surfaces continued to xRear.
inline void ExtendRear(const std::vector<Tri> &tris, float wheelX, float wheelY, float halfWidth, std::vector<Tri> &out)
{
    typedef std::pair<std::vector<int>, std::vector<int>> Edge;
    auto key = [](const Vertex &v) {
        std::vector<int> k(3);
        for (int i = 0; i < 3; i++) k[i] = (int)std::floor(v.p[i] * 500.0f + 0.5f);
        return k;
    };
    auto edgeKey = [&](const Vertex &a, const Vertex &b) { Edge e(key(a), key(b)); if (e.second < e.first) std::swap(e.first, e.second); return e; };
    std::map<Edge, int> uses;
    float yMin = 1e9f, yMax = -1e9f;
    for (const Tri &t : tris)
        for (int i = 0; i < 3; i++) {
            uses[edgeKey(t.v[i], t.v[(i + 1) % 3])]++;
            yMin = std::min(yMin, t.v[i].p[1]); yMax = std::max(yMax, t.v[i].p[1]);
        }
    const float xRear = wheelX - kRearLength;
    for (const Tri &t : tris) {
        float n[3];
        if (!Normal(t, n) || std::fabs(n[0]) > 0.5f) continue;      // faces fore/aft: nothing to continue
        for (int i = 0; i < 3; i++) {
            const Vertex &a = t.v[i], &b = t.v[(i + 1) % 3], &c = t.v[(i + 2) % 3];
            if (uses[edgeKey(a, b)] != 1) continue;
            const float mid[3] = { (a.p[0] + b.p[0]) / 2, (a.p[1] + b.p[1]) / 2, (a.p[2] + b.p[2]) / 2 };
            if (c.p[0] <= mid[0] || mid[0] > wheelX + 0.15f || std::max(a.p[0], b.p[0]) <= xRear) continue;
            const float len = std::hypot(std::hypot(a.p[0] - b.p[0], a.p[1] - b.p[1]), a.p[2] - b.p[2]);
            if (std::fabs(a.p[0] - b.p[0]) > 0.85f * len) continue;  // runs along the car
            const bool side = std::fabs(mid[2]) > kOutboard * halfWidth;
            // Above the window sill only the roof rail goes on: a pillar's sloping
            // edge would close the side window.
            if (mid[1] > wheelY + 0.14f && (std::fabs(a.p[1] - b.p[1]) > 0.07f || mid[1] < yMax - 0.25f)) continue;
            if (!side && mid[1] < yMax - 0.25f && mid[1] > yMin + 0.12f) continue;   // dash, seat, console
            bool continued = true;                                   // another panel takes over all of it
            for (int s = 0; s < 3 && continued; s++) {
                const float f = 0.15f + 0.35f * s;
                const float behind[3] = { std::min(a.p[0], b.p[0]) - 0.05f, a.p[1] + (b.p[1] - a.p[1]) * f, a.p[2] + (b.p[2] - a.p[2]) * f };
                continued = Near(tris, behind, 0.03f);
            }
            if (continued) continue;
            Tri q = t;
            auto quad = [&](const Vertex &v0, const Vertex &v1, const Vertex &v2, const Vertex &v3) {
                q.v[0] = v0; q.v[1] = v1; q.v[2] = v2; out.push_back(q);
                q.v[0] = v0; q.v[1] = v2; q.v[2] = v3; out.push_back(q);
            };
            Vertex fa = a, fb = b;
            if (mid[1] > yMax - 0.25f && std::fabs(n[1]) > 0.7f) {
                // Roof: some cameras sit so close under it that the near plane would cut a flat
                // panel open. Step it up first, with walls down to the rail at the outer ends.
                fa.p[0] -= kRoofStep; fb.p[0] -= kRoofStep; fa.p[1] += kRoofRise; fb.p[1] += kRoofRise;
                quad(b, a, fa, fb);
                for (int e = 0; e < 2; e++) {
                    const Vertex &low = e ? b : a, &high = e ? fb : fa;
                    if (std::fabs(low.p[2]) < 0.5f * halfWidth || std::fabs(low.p[2]) < std::fabs(mid[2])) continue;
                    Vertex lowRear = low, highRear = high;
                    lowRear.p[0] = highRear.p[0] = xRear;
                    quad(low, high, highRear, lowRear);
                }
            }
            Vertex ra = fa, rb = fb;
            ra.p[0] = rb.p[0] = xRear;
            quad(fb, fa, ra, rb);
        }
    }
}

// Window glass (node type 0x19). Side windows are mirrored like the trim and continued rearward: the
// original tinted pane ends beside the driver's head, as a hard edge across the open window.
inline bool IsSideGlass(const Tri &t, float halfWidth)
{
    float n[3];
    const float z = (t.v[0].p[2] + t.v[1].p[2] + t.v[2].p[2]) / 3;
    return Normal(t, n) && std::fabs(n[2]) > 0.6f && std::fabs(z) > kOutboard * halfWidth;
}

inline std::vector<Tri> SideGlass(const std::vector<Tri> &glass, float side, float halfWidth, float wheelX)
{
    std::vector<Tri> pane, passenger, out;
    for (const Tri &t : glass)
        if (IsSideGlass(t, halfWidth)) (t.v[0].p[2] * side > 0 ? pane : passenger).push_back(t);
    // The passenger side of some cars has a sliver of glass at the pillar: keep it, add the rest.
    for (size_t i = 0, count = pane.size(); i < count; i++) {
        Tri m = pane[i];
        std::swap(m.v[1], m.v[2]);
        float mid[3] = { 0, 0, 0 };
        for (Vertex &v : m.v) { v.p[2] = -v.p[2]; v.n[2] = -v.n[2]; for (int k = 0; k < 3; k++) mid[k] += v.p[k] / 3; }
        if (!Near(passenger, mid, kCovered)) out.push_back(m);
    }
    std::vector<Tri> all = pane;
    all.insert(all.end(), out.begin(), out.end());
    auto same = [](const Vertex &a, const Vertex &b) {
        return std::fabs(a.p[0] - b.p[0]) + std::fabs(a.p[1] - b.p[1]) + std::fabs(a.p[2] - b.p[2]) < 0.004f;
    };
    const float xRear = wheelX - kRearLength;
    for (const Tri &t : all)
        for (int i = 0; i < 3; i++) {
            const Vertex &a = t.v[i], &b = t.v[(i + 1) % 3], &c = t.v[(i + 2) % 3];
            const float len = std::hypot(std::hypot(a.p[0] - b.p[0], a.p[1] - b.p[1]), a.p[2] - b.p[2]);
            if (c.p[0] <= (a.p[0] + b.p[0]) / 2 || std::fabs(a.p[0] - b.p[0]) > 0.85f * len) continue;
            int uses = 0;
            for (const Tri &o : all)
                for (int k = 0; k < 3; k++) {
                    const Vertex &p = o.v[k], &q = o.v[(k + 1) % 3];
                    uses += (same(p, a) && same(q, b)) || (same(p, b) && same(q, a));
                }
            if (uses != 1) continue;
            Vertex ra = a, rb = b;
            ra.p[0] = rb.p[0] = xRear;
            Tri q = t;
            q.v[0] = b; q.v[1] = a; q.v[2] = ra; out.push_back(q);
            q.v[0] = b; q.v[1] = ra; q.v[2] = rb; out.push_back(q);
        }
    return out;
}

// The windscreen: the largest connected sheet of glass that faces fore and aft.
inline std::vector<Tri> Windscreen(const std::vector<Tri> &glass)
{
    std::vector<Tri> front, best;
    for (const Tri &t : glass) {
        float n[3];
        if (Normal(t, n) && std::fabs(n[2]) < 0.6f && std::fabs(n[0]) > 0.25f) front.push_back(t);
    }
    std::vector<int> sheet(front.size(), -1);
    float bestArea = 0;
    for (size_t s = 0; s < front.size(); s++) {
        if (sheet[s] >= 0) continue;
        std::vector<size_t> queue(1, s);
        sheet[s] = (int)s;
        std::vector<Tri> part;
        float area = 0;
        for (size_t h = 0; h < queue.size(); h++) {
            const Tri &t = front[queue[h]];
            part.push_back(t);
            const float *a = t.v[0].p, *b = t.v[1].p, *c = t.v[2].p;
            area += std::fabs((b[1] - a[1]) * (c[2] - a[2]) - (b[2] - a[2]) * (c[1] - a[1])) / 2;
            for (size_t o = 0; o < front.size(); o++) {
                if (sheet[o] >= 0) continue;
                bool touches = false;
                for (const Vertex &p : t.v)
                    for (const Vertex &q : front[o].v)
                        touches |= std::fabs(p.p[0] - q.p[0]) + std::fabs(p.p[1] - q.p[1]) + std::fabs(p.p[2] - q.p[2]) < 0.004f;
                if (touches) { sheet[o] = (int)s; queue.push_back(o); }
            }
        }
        if (area > bestArea) { bestArea = area; best = part; }
    }
    return bestArea > 0.1f ? best : std::vector<Tri>();
}

struct Result {
    std::vector<Tri> tris;      // mirrored first, then the rear continuation
    int mirrored = 0, extended = 0;
    std::vector<Tri> glass;     // see-through: side windows
};

inline Result Build(const std::vector<Tri> &shell, float wheelX, float wheelY, float wheelZ,
                    const std::vector<Tri> &glass = std::vector<Tri>())
{
    Result r;
    if (shell.empty() || !(std::fabs(wheelZ) > 0.05f) || !std::isfinite(wheelX + wheelY)) return r;     // no known driver's side
    const float side = wheelZ > 0 ? 1.0f : -1.0f;
    float halfWidth = 0;
    for (const Tri &t : shell)
        for (const Vertex &v : t.v) {
            for (float f : v.p) if (!std::isfinite(f)) return r;
            halfWidth = std::max(halfWidth, v.p[2] * side);
        }
    if (!(halfWidth > 0.3f)) return r;
    Mirror(shell, side, halfWidth, r.tris);
    r.mirrored = (int)r.tris.size();
    std::vector<Tri> all = shell, rear;
    all.insert(all.end(), r.tris.begin(), r.tris.end());
    ExtendRear(all, wheelX, wheelY, halfWidth, rear);
    r.extended = (int)rear.size();
    r.tris.insert(r.tris.end(), rear.begin(), rear.end());
    r.glass = SideGlass(glass, side, halfWidth, wheelX);
    return r;
}

} // namespace CabinInterior
#endif
