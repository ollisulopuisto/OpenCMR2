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
        CHECK(!t->v.empty() && t->i.size() % 12 == 0 && t->v.size() < 65536);
        for (auto ix : t->i) CHECK(ix < t->v.size());
        for (auto &v : t->v) CHECK(v.off >= 0 && v.off <= 1 && v.u >= 0 && v.u <= 1 && v.v >= 0 && v.v <= 1 && v.s >= 0 && v.s <= 1 && v.t >= 0 && v.t <= 1);
    }
    // Sparse cards never get caps: every vertex is a card or a blade, nothing horizontal.
    for (auto &v : ts.v) CHECK(v.normal != StripVolume::kUp);
    // Dense: textured layers only (back + two between), no single-texel caps.
    for (auto &v : td.v) CHECK(v.normal == StripVolume::kCard && v.s == v.u && v.t == v.v);
    CHECK(td.v.size() == 12);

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
    // Refusals: route too far, cropped UVs, lying flat, too short, upside down.
    const float far[] = {-50, -100, 50, -100};
    CHECK(!StripVolume::FitQuad(c, ids, far, 2, q2));
    MeshVertexF bad[4];
    memcpy(bad, c, sizeof c); bad[1].textureCoordinates[0][0] = 0.5f; CHECK(!StripVolume::FitQuad(bad, ids, route, 3, q2));
    MeshVertexF flat[4] = {corner(0, 0, 0, 0, 0), corner(8, 0, 0, 1, 0), corner(0, 0, 4, 0, 1), corner(8, 0, 4, 1, 1)};
    CHECK(!StripVolume::FitQuad(flat, ids, route, 3, q2));
    MeshVertexF small[4] = {corner(0, 1, 0, 0, 0), corner(8, 1, 0, 1, 0), corner(0, 0, 0, 0, 1), corner(8, 0, 0, 1, 1)};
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
    // Source vertices are never written.
    CHECK(c[0].x == 0 && c[3].y == 0 && c[1].diffuseColour == 0xff808080u);
    printf("strip volume: dense %zu verts, sparse %d trees %zu verts\n", td.v.size(), ts.trees, ts.v.size());
    return 0;
}
