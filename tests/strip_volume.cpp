// Behavioural test for the generic strip volume (game/StripVolume.h): dense
// hedge-style bodies vs per-tree blades from the cutout alpha, route-decided
// away side, away-only offsets within the probe depth, and live colours.
#include "port/types.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include "StripVolume.h"
#define CHECK(x) do{if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;}}while(0)

static MeshVertexF corner(float x, float y, float z, float u, float v, unsigned colour = 0xff808080u) {
    MeshVertexF m = {};
    m.x = x; m.y = y; m.z = z;
    m.diffuseColour = colour; m.specularColour = 0x40000000u;
    m.textureCoordinates[0][0] = u; m.textureCoordinates[0][1] = v;
    return m;
}
static float routeDistance(const float *route, int n, float x, float z) {
    float best = 1e30f;
    for (int i = 0; i + 1 < n; i++) {
        float ax = route[i * 2], az = route[i * 2 + 1], dx = route[i * 2 + 2] - ax, dz = route[i * 2 + 3] - az;
        float t = ((x - ax) * dx + (z - az) * dz) / (dx * dx + dz * dz);
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        float px = ax + dx * t - x, pz = az + dz * t - z;
        best = std::fmin(best, std::sqrt(px * px + pz * pz));
    }
    return best;
}

int main() {
    // Dense: opaque bottom half everywhere, uneven top.
    std::vector<unsigned char> dense(64 * 32, 0), sparse(64 * 32, 0), empty(64 * 32, 0);
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 64; x++) {
            if (y >= (x < 32 ? 4 : 12)) dense[y * 64 + x] = 255;
            // Sparse: three separate trees, crowns plus a 1-column trunk, sky between.
            for (int c : {10, 32, 54}) {
                if (y < 20 && std::abs(x - c) <= 5) sparse[y * 64 + x] = 255;
                if (y >= 20 && x == c) sparse[y * 64 + x] = 255;
            }
        }
    StripVolume::Template td, ts, te;
    CHECK(StripVolume::BuildTemplate(dense.data(), 64, 32, td) && td.dense && td.trees == 0);
    CHECK(StripVolume::BuildTemplate(sparse.data(), 64, 32, ts) && !ts.dense && ts.trees == 3);
    CHECK(!StripVolume::BuildTemplate(empty.data(), 64, 32, te));
    CHECK(!StripVolume::BuildTemplate(nullptr, 64, 32, te) && !StripVolume::BuildTemplate(dense.data(), 4, 32, te));
    for (auto *t : {&td, &ts}) {
        CHECK(!t->v.empty() && t->i.size() % 6 == 0 && t->v.size() < 65536);
        for (auto ix : t->i) CHECK(ix < t->v.size());
        for (auto &v : t->v) CHECK(v.off >= 0 && v.off <= (v.kind == StripVolume::kWrap ? 3 : 1) && v.u >= 0 && v.u <= 1 && v.v >= 0 && v.v <= 1 && v.s >= 0 && v.s <= 1 && v.t >= 0 && v.t <= 1);
    }
    // Sparse cards never get caps: every vertex is a card or a blade, nothing horizontal.
    for (auto &v : ts.v) CHECK(v.normal != StripVolume::kUp);
    // Dense: textured layers (back + two between) and the two wraps for free ends, no single-texel caps.
    for (auto &v : td.v) CHECK((v.kind == StripVolume::kWrap || v.normal == StripVolume::kCard) && v.s == v.u && v.t == v.v);
    CHECK(td.v.size() == 28 && td.back.count == 6 && td.layers.count == 12 && td.wrap[0].count == 18 && td.wrap[1].count == 18);

    // Vertical 8x4 card in the z=0 plane; the route runs along z=-10, so away is +z.
    const float route[] = {-50, -10, 0, -10, 50, -10};
    MeshVertexF c[4] = {corner(0, 4, 0, 0, 0), corner(8, 4, 0, 1, 0), corner(0, 0, 0, 0, 1), corner(8, 0, 0, 1, 1)};
    unsigned short ids[4] = {0, 1, 2, 3};
    StripVolume::Quad q;
    CHECK(StripVolume::FitQuad(c, ids, route, 3, q));
    CHECK(q.away[2] > 0.99f && std::fabs(q.depth - 0.8f) < 1e-4f && std::fabs(q.width - 8) < 1e-4f);
    // Same card with the route on the other side: away flips (winding never decides).
    const float other[] = {-50, 10, 0, 10, 50, 10};
    StripVolume::Quad q2;
    CHECK(StripVolume::FitQuad(c, ids, other, 3, q2) && q2.away[2] < -0.99f);
    // Far out in the scenery (100 units): still extruded, away from the road.
    const float far[] = {-50, -100, 50, -100};
    CHECK(StripVolume::FitQuad(c, ids, far, 2, q2) && q2.away[2] > 0.99f);
    // Side-on card (the road runs past its end, along its normal): the body runs
    // along the road and never comes nearer it.
    const float past[] = {20, -60, 20, 60};
    CHECK(StripVolume::FitQuad(c, ids, past, 2, q2) && std::fabs(q2.away[0]) < 1e-4f && std::fabs(std::fabs(q2.away[2]) - 1) < 1e-4f);
    // Roads close on both sides: each side approaches one of them, so it stays flat.
    const float both[] = {-50, -6, 50, -6, 50, 7, -50, 7};
    CHECK(!StripVolume::FitQuad(c, ids, both, 4, q2));
    // The route in the card's own plane (the card stands on the centreline): no away side.
    const float inPlane[] = {-50, 0, 50, 0};
    CHECK(!StripVolume::FitQuad(c, ids, inPlane, 2, q2));
    // Trapezoid (the bottom edge follows a slope; the four corners are on one
    // vertical plane but not an affine parallelogram): accepted, away side as the plain card.
    MeshVertexF trap[4] = {corner(0, 4, 0, 0, 0), corner(8, 4, 0, 1, 0), corner(0, 0, 0, 0, 1), corner(8, -1.5f, 0, 1, 1)};
    CHECK(StripVolume::FitQuad(trap, ids, route, 3, q2) && q2.away[2] > 0.99f);
    // Bent a little in plan (bottom corners 0.6 units off the top edge's plane): accepted.
    MeshVertexF bent[4] = {corner(0, 4, 0, 0, 0), corner(8, 4, 0, 1, 0), corner(0, 0, 0.6f, 0, 1), corner(8, 0, -0.6f, 1, 1)};
    CHECK(StripVolume::FitQuad(bent, ids, route, 3, q2) && q2.away[2] > 0.99f);
    // Folded (bottom corner 3 units off the plane) or with a leaning edge: refused.
    MeshVertexF fold[4] = {corner(0, 10, 0, 0, 0), corner(8, 10, 0, 1, 0), corner(0, 0, 0, 0, 1), corner(8, 0, 3, 1, 1)};
    CHECK(!StripVolume::FitQuad(fold, ids, route, 3, q2));
    MeshVertexF lean[4] = {corner(0, 4, 0, 0, 0), corner(8, 4, 0, 1, 0), corner(0, 0, 0, 0, 1), corner(12, 1, 0, 1, 1)};
    CHECK(!StripVolume::FitQuad(lean, ids, route, 3, q2));
    // A hedge row one unit tall is extruded; half a unit is not.
    MeshVertexF low[4] = {corner(0, 1, 0, 0, 0), corner(8, 1, 0, 1, 0), corner(0, 0, 0, 0, 1), corner(8, 0, 0, 1, 1)};
    CHECK(StripVolume::FitQuad(low, ids, route, 3, q2) && q2.away[2] > 0.99f && std::fabs(q2.depth - StripVolume::kDepthMin) < 1e-4f);
    // Refusals: cropped UVs, lying flat, too short, upside down.
    MeshVertexF bad[4];
    memcpy(bad, c, sizeof c); bad[1].textureCoordinates[0][0] = 0.5f; CHECK(!StripVolume::FitQuad(bad, ids, route, 3, q2));
    MeshVertexF flat[4] = {corner(0, 0, 0, 0, 0), corner(8, 0, 0, 1, 0), corner(0, 0, 4, 0, 1), corner(8, 0, 4, 1, 1)};
    CHECK(!StripVolume::FitQuad(flat, ids, route, 3, q2));
    MeshVertexF small[4] = {corner(0, 0.5f, 0, 0, 0), corner(8, 0.5f, 0, 1, 0), corner(0, 0, 0, 0, 1), corner(8, 0, 0, 1, 1)};
    CHECK(!StripVolume::FitQuad(small, ids, route, 3, q2));
    MeshVertexF flip[4] = {corner(0, 0, 0, 0, 0), corner(8, 0, 0, 1, 0), corner(0, 4, 0, 0, 1), corner(8, 4, 0, 1, 1)};
    CHECK(!StripVolume::FitQuad(flip, ids, route, 3, q2));
    CHECK(!StripVolume::FitQuad(c, ids, route, 1, q2) && !StripVolume::FitQuad(c, ids, nullptr, 3, q2));

    // Expansion: away-only, within the 4-unit probe depth, and inside the card's span.
    for (auto *t : {&td, &ts}) {
        std::vector<GfxVertex> out(t->v.size());
        StripVolume::Expand(*t, q, c, out.data());
        for (auto &o : out) {
            CHECK(std::isfinite(o.x) && std::isfinite(o.y) && std::isfinite(o.z));
            CHECK(o.z >= -1e-4f && o.z <= StripVolume::kDepthMax + 1e-4f);
            CHECK(o.x >= -1e-4f && o.x <= 8 + 1e-4f && o.y >= -1e-4f && o.y <= 4 + 1e-4f);
            CHECK(routeDistance(route, 3, o.x, o.z) >= 10 - 1e-3f);
            CHECK((o.diffuse >> 24) == 0xff && (o.specular >> 24) == 0x40);   // alpha and fog kept
        }
    }
    // Every accepted shape: no body vertex comes nearer the road than the card.
    struct Case { const MeshVertexF *q; const float *r; int n; };
    const Case cases[] = {{trap, route, 3}, {bent, route, 3}, {low, route, 3}, {c, far, 2}, {c, past, 2}};
    for (auto &k : cases) {
        StripVolume::Quad qq;
        CHECK(StripVolume::FitQuad(k.q, ids, k.r, k.n, qq));
        float card = 1e30f;
        for (int j = 0; j < 4; j++) card = std::fmin(card, routeDistance(k.r, k.n, k.q[j].x, k.q[j].z));
        for (auto *t : {&td, &ts}) {
            std::vector<GfxVertex> out(t->v.size());
            StripVolume::Expand(*t, qq, k.q, out.data());
            for (auto &o : out) CHECK(std::isfinite(o.y) && routeDistance(k.r, k.n, o.x, o.z) >= card - 1e-3f);
        }
    }
    // Wide sparse card: blades clamp at the probe depth.
    MeshVertexF wide[4] = {corner(0, 4, 0, 0, 0), corner(200, 4, 0, 1, 0), corner(0, 0, 0, 0, 1), corner(200, 0, 0, 1, 1)};
    StripVolume::Quad qw;
    const float longRoute[] = {-50, -10, 100, -10, 250, -10};
    CHECK(StripVolume::FitQuad(wide, ids, longRoute, 3, qw));
    std::vector<GfxVertex> outw(ts.v.size());
    StripVolume::Expand(ts, qw, wide, outw.data());
    for (auto &o : outw) CHECK(o.z <= StripVolume::kDepthMax + 1e-4f);
    // Live colours: a relit source corner changes the volume, shaded darker than the source.
    std::vector<GfxVertex> before(td.v.size()), after(td.v.size());
    StripVolume::Expand(td, q, c, before.data());
    MeshVertexF lit[4];
    memcpy(lit, c, sizeof c);
    for (auto &v : lit) v.diffuseColour = 0xffc0c0c0u;
    StripVolume::Expand(td, q, lit, after.data());
    bool changed = false;
    for (size_t i = 0; i < before.size(); i++) {
        changed |= before[i].diffuse != after[i].diffuse;
        CHECK((after[i].diffuse & 0xff) <= 0xc0);
    }
    CHECK(changed);
    // Placed bodies (StripSite.h). A joined end keeps the layers at the post; a free end draws them in
    // and closes them with foliage that starts at the card and ends at the back layer.
    {
        auto count = [&](const StripVolume::Template &t, const StripVolume::Quad &k, bool far, bool both) { std::vector<unsigned short> ix; StripVolume::Emit(t, k, 100, far, both, ix); for (auto i : ix) if (i < 100 || i >= 100 + t.v.size()) return size_t(0); return ix.size(); };
        CHECK(count(td, q, false, false) == 18 && count(td, q, false, true) == 36 && count(td, q, true, false) == 6);   // unknown place: no closing, as before
        StripVolume::Quad p = q; p.body.placed = true; p.body.open[1] = true;
        CHECK(count(td, p, false, false) == 18 + 18 && count(td, p, true, false) == 6 + 18);   // far away only the layers between go
        // Bare trees: the back card shows each where its blade stands.
        { std::vector<GfxVertex> bare(ts.v.size()); StripVolume::Expand(ts, q, c, bare.data()); CHECK(bare[0].u0 == 0 && bare[1].u0 == 1); }
        CHECK(count(ts, p, false, false) == count(ts, q, false, false));                       // separate trees: their blades already close them
        std::vector<GfxVertex> box(td.v.size()), round(td.v.size());
        StripVolume::Expand(td, q, c, box.data()); StripVolume::Expand(td, p, c, round.data());
        // Layers: free end drawn in, the further back the more; joined end untouched; texture not squeezed.
        for (int l = 0; l < 3; l++) {
            CHECK(std::fabs(round[l * 4].x - box[l * 4].x) < 1e-4f && round[l * 4 + 1].x < box[l * 4 + 1].x);
            const float left = box[l * 4].u0, right = box[l * 4 + 1].u0;
            CHECK(std::fabs(round[l * 4 + 1].u0 - (left + (right - left) * round[l * 4 + 1].x / 8)) < 1e-4f);
            CHECK(left >= 0 && left <= 1 && right >= 0 && right <= 1 && std::fabs(right - left) > 0.6f);
            // No two show the picture alike, nor as the card does: a knob of its outline must not stand there four times over.
            CHECK(std::fabs(left) + std::fabs(right - 1) > 0.2f);
            for (int m = 0; m < l; m++) CHECK(std::fabs(left - box[m * 4].u0) + std::fabs(right - box[m * 4 + 1].u0) > 0.15f);
        }
        CHECK(round[1].x < round[9].x && round[9].x < round[5].x);   // back, two thirds, one third
        // Wrap: from the card's own edge, foliage carried on from its last column, to the back layer's edge.
        const StripVolume::Range &w = td.wrap[1];
        const GfxVertex &from = round[td.i[w.first]], &to = round[td.i[w.first + w.count - 5]];
        CHECK(std::fabs(from.x - 8) < 1e-4f && std::fabs(from.z) < 1e-4f && from.u0 == 1);
        CHECK(std::fabs(to.x - round[1].x) < 1e-4f && std::fabs(to.z - round[1].z) < 1e-4f && to.u0 < 1 && to.u0 > 0.7f);
        for (auto &o : round) CHECK(o.x <= 8 + 1e-4f && o.z >= -1e-4f && o.y >= -1e-4f && o.y <= 4 + 1e-4f);
        // A narrow card never loses more than its share to the rounding.
        MeshVertexF thin[4] = {corner(0, 20, 0, 0, 0), corner(1, 20, 0, 1, 0), corner(0, 0, 0, 0, 1), corner(1, 0, 0, 1, 1)};
        StripVolume::Quad n; CHECK(StripVolume::FitQuad(thin, ids, route, 3, n)); n.body.open[0] = n.body.open[1] = true;
        CHECK(StripVolume::DrawIn(n, 0, 2) <= StripVolume::kRoundWidth + 1e-4f && StripVolume::DrawIn(n, 0, 2) > 0.1f);
        // Feet go down with the ground; the top follows only past a quarter of the height.
        for (int e = 0; e < 2; e++) { const float d[4] = {0.5f, 1.f, 3.f, 3.f}; for (int r = 0; r < 4; r++) p.body.drop[e][r] = d[r]; }
        p.body.open[1] = false; StripVolume::Expand(td, p, c, round.data());
        CHECK(std::fabs(round[3].y + 3) < 1e-4f && std::fabs(round[0].y - (4 - 2)) < 1e-4f);      // back layer
        CHECK(std::fabs(round[7].y + 0.5f) < 1e-4f && std::fabs(round[4].y - 4) < 1e-4f);         // first layer: stretched by an eighth only
    }
    // Ragged ends: past a free end the card's own top edge, turned on its side, is the outer edge.
    {
        using namespace StripVolume;
        CHECK(td.ragged.ok && td.ragged.outer < td.ragged.inner && td.ragged.inner < 0.6f && td.ragged.s1 - td.ragged.s0 > 0.9f);
        CHECK(td.ragged.top[0] > 0.1f && td.ragged.top[0] < 0.15f && td.ragged.foot[0] == 1 && td.ragged.top[1] > 0.35f && td.ragged.top[1] < 0.4f);
        CHECK(!ts.ragged.ok || (ts.ragged.foot[0] == 0 && ts.ragged.foot[1] == 0));   // the artist ended these with sky: left alone
        std::vector<GfxVertex> out(kFringeMost); std::vector<unsigned short> ix;
        CHECK(FringeCount(td, q) == 0);                                              // unknown place, or a joined end: nothing
        Quad p = q; p.body.placed = true; p.body.open[1] = true; CHECK(FringeCount(td, p) == 0);
        p.body.fringe[1][0] = 0.5f; p.body.fringe[1][1] = 0.4f; p.body.fringeDrop[1][0] = 0.2f;
        const float on[2] = {1, 0}; FringeDir(on, p.away, 0, p.body.fringeDir[1][0]); FringeDir(on, p.away, 1, p.body.fringeDir[1][1]);
        const float before[2] = {-1, 0}; FringeDir(before, p.away, 0, p.body.fringeDir[0][0]);
        CHECK(FringeCount(td, p) == 16 && FringeCount(ts, p) == 0 && kFringeMost == 32);
        ExpandFringe(td, p, c, out.data());
        float far0 = 0, far1 = 0;
        for (int i = 0; i < 16; i++) {
            const GfxVertex &o = out[i];
            CHECK(std::isfinite(o.y) && o.x > 8 - 1.f && o.x <= 8.5f + 1e-4f && o.z >= -1e-4f && o.y <= 4 * (1 - td.ragged.top[1]) + 1e-3f && o.y >= -0.2f - 1e-4f);
            CHECK(routeDistance(route, 3, o.x, o.z) >= 10 - 1e-3f && (o.diffuse >> 24) == 0xff && (o.specular >> 24) == 0x40);
            CHECK(o.u0 >= td.ragged.s0 - 1e-4f && o.u0 <= td.ragged.s1 + 1e-4f);
            CHECK(std::fabs(o.v0 - (i % 2 ? td.ragged.outer : td.ragged.inner)) < 1e-4f);   // ragged alpha outwards
            if (i < 8) far0 = std::fmax(far0, o.x); else far1 = std::fmax(far1, o.z);
        }
        CHECK(far0 > 8.4f && far1 > q.depth + 0.2f);   // the back piece turns away from the road, seen from beyond the end
        CHECK(out[1].x < out[5].x && (out[7].diffuse & 0xff) < (out[1].diffuse & 0xff));   // narrow at the top, dark at the trunks
        EmitFringe(td, p, 100, false, false, ix); CHECK(ix.size() == 36); for (auto i : ix) CHECK(i >= 100 && i < 116);
        ix.clear(); EmitFringe(td, p, 100, true, true, ix); CHECK(ix.size() == 36); for (auto i : ix) CHECK(i >= 100 && i < 108);   // far away the card's own only
        p.body.open[1] = false; p.body.fringe[1][0] = 0; ix.clear(); EmitFringe(td, p, 100, true, true, ix); CHECK(ix.size() == 36);   // a bend seen from behind has only the back piece: kept
        p.body.open[1] = true; p.body.fringe[1][0] = 0.5f;
        // The other end goes the other way; a card whose edge column is sky keeps the artist's end.
        p.body.open[0] = true; p.body.fringe[0][0] = 0.5f; CHECK(FringeCount(td, p) == 24);
        ExpandFringe(td, p, c, out.data()); CHECK(out[5].x < -0.4f && out[5].z > 0);
        auto ended = dense; for (int y = 0; y < 32; y++) for (int x = 0; x < 3; x++) ended[y * 64 + x] = 0;
        Template tn; CHECK(BuildTemplate(ended.data(), 64, 32, tn) && tn.dense && FringeCount(tn, p) == 16);
    }
    // Source vertices are never written.
    CHECK(c[0].x == 0 && c[3].y == 0 && c[1].diffuseColour == 0xff808080u);
    printf("strip volume: dense %zu verts, sparse %d trees %zu verts\n", td.v.size(), ts.trees, ts.v.size());
    return 0;
}
