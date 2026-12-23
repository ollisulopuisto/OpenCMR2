// Where strip bodies stand (game/StripSite.h): shared posts and free ends, the
// ground behind the cards, and what that does to the bodies of StripHedge.h and
// BrushRelief.h. Never nearer the road, source files never written.
#include "port/types.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include "FixedStrip.h"
#include "StripHedge.h"
#include "StripSite.h"
#define CHECK(x) do{if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;}}while(0)
using namespace StripSite;

static void put(std::vector<uint8_t> &b, size_t at, const void *p, size_t n) { if (b.size() < at + n) b.resize(at + n); memcpy(&b[at], p, n); }
static void u32(std::vector<uint8_t> &b, size_t at, uint32_t v) { put(b, at, &v, 4); }
static void u16(std::vector<uint8_t> &b, size_t at, uint32_t v) { uint16_t s = (uint16_t)v; put(b, at, &s, 2); }
struct T3 { int tex; MeshVertexF v[3]; };
static MeshVertexF mv(float x, float y, float z, float u = 0, float v = 0) { MeshVertexF m = {}; m.x = x; m.y = y; m.z = z; m.diffuseColour = 0xff808080u; m.textureCoordinates[0][0] = u; m.textureCoordinates[0][1] = v; return m; }
// A stage model with one mesh, laid out as the game's files are.
static std::vector<uint8_t> model(const std::vector<MeshVertexF> &v, const std::vector<unsigned short> &ix, const std::vector<int> &tex, uint32_t flags, std::vector<const char *> names) {
    std::vector<uint8_t> b(48 + 288, 0); memcpy(&b[0], "PP_F", 4); u16(b, 26, 1); u32(b, 20, (uint32_t)v.size()); u32(b, 32, (uint32_t)ix.size() / 3);
    const size_t ts = b.size(), vs = ts + ix.size() / 3 * 76;
    u32(b, 48 + 16, (uint32_t)v.size()); u32(b, 48 + 40, (uint32_t)ix.size() / 3); u32(b, 48 + 48, flags); b.resize(vs);
    for (size_t t = 0; t < ix.size() / 3; t++) { u32(b, ts + t * 76 + 4, tex[t]); for (int k = 0; k < 3; k++) u16(b, ts + t * 76 + 64 + k * 2, ix[t * 3 + k]); }
    for (size_t i = 0; i < v.size(); i++) put(b, vs + i * 48, &v[i], 48);
    const size_t end = b.size(); u32(b, 8, (uint32_t)end); u32(b, 12, (uint32_t)end); b.resize(end + 260 * names.size() + 1, 0);
    for (size_t i = 0; i < names.size(); i++) memcpy(&b[end + i * 260], names[i], strlen(names[i]));
    return b;
}
struct Cards { std::vector<MeshVertexF> v; std::vector<unsigned short> ix; std::vector<int> tex;
    int add(float x0, float z0, float x1, float z1, float foot0, float foot1, float h, int t = 0) {
        const unsigned short b = (unsigned short)v.size(); v.push_back(mv(x0, foot0 + h, z0, 0, 0)); v.push_back(mv(x1, foot1 + h, z1, 1, 0)); v.push_back(mv(x0, foot0, z0, 0, 1)); v.push_back(mv(x1, foot1, z1, 1, 1));
        for (int k : {0, 1, 3, 0, 3, 2}) ix.push_back(b + k); tex.push_back(t); tex.push_back(t); return b; } };
static float distance(const std::vector<float> &r, float x, float z) { return BrushRelief::RouteDistance(r.data(), (int)r.size() / 2, x, z); }

int main() {
    // Road along z = -10. A row of three cards: straight, then a 45 degree turn away; a gap;
    // one card alone; a fence that goes on from it does not count. Ground: flat to z = 0.5,
    // then falling 1 in 1, and a deck far below that must never be taken for it.
    const std::vector<float> route = {-60, -10, 0, -10, 60, -10};
    Cards c; c.add(-20, 0, -10, 0, 0, 0, 5); c.add(-10, 0, 0, 0, 0, 0, 5); c.add(0, 0, 7, 7, 0, -6.5f, 5); c.add(20, 0, 30, 0, 0, 0, 5); c.add(30, 0, 40, 0, 0, 0, 5, 1);
    c.add(20, 0, 30, 0, 5, 5, 5);   // a second row straight on top of the lone card
    const auto sht = model(c.v, c.ix, c.tex, 0x9f4, {"Game\\TRE_ab1.dds", "fence1.dds"});
    std::vector<MeshVertexF> g = {mv(-60, 0, -20), mv(60, 0, -20), mv(-60, 0, .5f), mv(60, 0, .5f), mv(-60, -29.5f, 30), mv(60, -29.5f, 30), mv(-60, -40, -20), mv(60, -40, -20), mv(-60, -40, 30), mv(60, -40, 30)};
    const auto road = model(g, {0, 1, 2, 1, 3, 2, 2, 3, 4, 3, 5, 4, 6, 7, 8, 7, 9, 8}, {0, 0, 0, 0, 0, 0}, 0x9f4, {"grass.dds"});
    const auto sht0 = sht, road0 = road;
    Site s; auto none = [](float, float, float) { return 0.f; };
    CHECK(!s.Load(nullptr, 0, nullptr, 0, none) && !s.Ready());
    { auto cut = sht; cut.resize(500); Site t; CHECK(!t.Load(road.data(), road.size(), cut.data(), cut.size(), none)); }
    CHECK(s.Load(road.data(), road.size(), sht.data(), sht.size(), none) && s.Strips().size() == 5);   // the fence is no strip
    const MeshVertexF *card = c.v.data(); StripVolume::Body b;
    CHECK(!s.Shape(card, 0.9f, true, route.data(), 3, b) && !b.placed);   // before Join nothing is known
    s.Join(route.data(), 3);
    auto shape = [&](int i, StripVolume::Body &o, float depth = 0.9f) { return s.Shape(card + i * 4, depth, true, route.data(), 3, o) && o.placed; };
    StripVolume::Body b0, b1, b2, b3, b5;
    CHECK(shape(0, b0) && shape(1, b1) && shape(2, b2) && shape(3, b3) && shape(5, b5));
    { MeshVertexF other[4]; memcpy(other, card, sizeof other); other[0].x += 0.25f; CHECK(!s.Shape(other, 0.9f, true, route.data(), 3, b)); }
    // Free only where the row really ends.
    CHECK(b0.open[0] && !b0.open[1] && !b1.open[0] && !b1.open[1] && !b2.open[0] && b2.open[1] && b3.open[0] && b3.open[1] && b5.open[0] && b5.open[1]);
    // Both bodies end on the same line at a shared post, also round a corner.
    for (int k = 0; k < 2; k++) CHECK(std::fabs(b0.reach[1][k] - b1.reach[0][k]) < 1e-4f && std::fabs(b1.reach[1][k] - b2.reach[0][k]) < 1e-4f);
    CHECK(std::fabs(b0.reach[0][0]) < 1e-4f && std::fabs(b0.reach[0][1] - 0.9f) < 1e-4f && b1.reach[1][0] < -0.1f);
    for (int r = 0; r < StripVolume::kRowCount; r++) CHECK(std::fabs(b0.drop[1][r] - b1.drop[0][r]) < 0.05f);
    // Every foot of every body reaches the ground, neither floating nor far below it.
    std::vector<unsigned char> alpha(64 * 32, 255); StripVolume::Template t; CHECK(StripVolume::BuildTemplate(alpha.data(), 64, 32, t));
    const unsigned short ids[4] = {0, 1, 2, 3};
    for (int i : {0, 1, 2, 3}) {
        StripVolume::Quad q; CHECK(StripVolume::FitQuad(card + i * 4, ids, route.data(), 3, q));
        std::vector<GfxVertex> flat(t.v.size()), o(t.v.size()); StripVolume::Expand(t, q, card + i * 4, flat.data());
        CHECK(s.Shape(card + i * 4, q.depth, true, route.data(), 3, q.body)); StripVolume::Expand(t, q, card + i * 4, o.data());
        float before = 0, nearest = 1e30f; for (int k = 0; k < 4; k++) nearest = std::fmin(nearest, distance(route, card[i * 4 + k].x, card[i * 4 + k].z));
        for (size_t k = 0; k < o.size(); k++) {
            CHECK(distance(route, o[k].x, o[k].z) >= nearest - 1e-3f);
            if (t.v[k].v != 1) continue;
            const float land = o[k].z <= 0.5f ? 0 : 0.5f - o[k].z;
            if (i != 2) CHECK(o[k].y <= land + 0.011f && o[k].y >= land - 0.35f);
            else CHECK(o[k].y <= land + 0.011f);
            before = std::fmax(before, flat[k].y - land);
        }
        CHECK(i == 2 || before > 0.3f);   // the plain box floated here
    }
    // Ragged foliage only past ends where nothing goes on, on the ground, and never nearer a close road.
    {
        CHECK(b0.fringe[0][0] > 0.4f && b0.fringe[0][0] <= StripVolume::kFringeMax && b0.fringe[0][1] > 0.4f && b0.fringe[1][0] == 0 && b0.fringe[1][1] == 0);
        CHECK(b1.fringe[0][0] == 0 && b1.fringe[1][0] == 0 && b2.fringe[0][0] == 0 && b2.fringe[1][0] > 0);
        CHECK(b3.fringe[0][0] > 0 && b2.fringeDrop[1][0] > 0.05f);
        // A row that bends away is an outline too, seen along the road: one piece at that post, by one of the
        // two cards, out of the bend and never close to the road. A straight post gets none.
        const std::vector<float> wide = {-60, -20, 0, -20, 60, -20}; Site w; CHECK(w.Load(road.data(), road.size(), sht.data(), sht.size(), none));
        StripVolume::Body w0, w1, w2; w.Join(wide.data(), 3);
        CHECK(w.Shape(card, 0.9f, true, wide.data(), 3, w0) && w.Shape(card + 4, 0.9f, true, wide.data(), 3, w1) && w.Shape(card + 8, 0.9f, true, wide.data(), 3, w2));
        CHECK(!w1.open[1] && w1.fringe[1][0] > 0.4f && w1.fringe[1][1] == 0 && w2.fringe[0][0] == 0 && w0.fringe[1][0] == 0 && w1.fringe[0][0] == 0);
        CHECK(w1.fringeDir[1][0][1] < -0.7f && w1.fringeDir[1][0][0] > 0.2f);
        // An upper row whose own cards hang over the ground: the piece hangs with them, not left out as at a cliff.
        Cards up; up.add(-10, 0, 0, 0, 7, 7, 5); up.add(0, 0, 7, 7, 7, 7, 5); const auto tier = model(up.v, up.ix, up.tex, 0x9f4, {"tre_a.dds"}); StripVolume::Body u0;
        const auto plain = model({mv(-90, 0, -90), mv(90, 0, -90), mv(-90, 0, 90), mv(90, 0, 90)}, {0, 1, 2, 1, 3, 2}, {0, 0}, 0x9f4, {"grass.dds"});
        CHECK(w.Load(plain.data(), plain.size(), tier.data(), tier.size(), none)); w.Join(wide.data(), 3);
        CHECK(w.Shape(up.v.data(), 0.9f, true, wide.data(), 3, u0) && u0.fringe[1][0] > 0.4f && u0.fringeDrop[1][0] < 0.1f);
        // A row that bends towards its road and is seen from behind, from another leg of it: at the back layer's corner.
        Cards hollow; hollow.add(-10, 0, 0, 0, 0, 0, 5); hollow.add(0, 0, 8, -6, 0, 0, 5); const auto rear = model(hollow.v, hollow.ix, hollow.tex, 0x9f4, {"tre_a.dds"});
        const std::vector<float> legs = {-60, -30, 60, -30, 120, 0, 120, 40, 40, 60, -60, 60}; Site h; CHECK(h.Load(road.data(), road.size(), rear.data(), rear.size(), none)); h.Join(legs.data(), 6);
        StripVolume::Body h0; CHECK(h.Shape(hollow.v.data(), 0.9f, true, legs.data(), 6, h0) && !h0.open[1]);
        CHECK(h0.fringe[1][0] == 0 && h0.fringe[1][1] > 0.4f && h0.fringeDir[1][1][1] > 0.7f);
        // The road bends round and passes just beyond the free end: the piece is left out there, not at the other end.
        const std::vector<float> bend = {-60, -10, 0, -10, 34, -10, 34, 60};
        Cards one; one.add(20, 0, 30, 0, 0, 0, 5); const auto file = model(one.v, one.ix, one.tex, 0x9f4, {"tre_a.dds"});
        Site e; CHECK(e.Load(road.data(), road.size(), file.data(), file.size(), none)); e.Join(bend.data(), 4); StripVolume::Body f;
        CHECK(e.Shape(one.v.data(), 0.9f, true, bend.data(), 4, f) && f.open[1] && f.fringe[1][0] == 0 && f.fringe[0][0] > 0);
        StripVolume::Quad q; CHECK(StripVolume::FitQuad(one.v.data(), ids, bend.data(), 4, q)); q.body = f;
        GfxVertex out[StripVolume::kFringeMost]; StripVolume::ExpandFringe(t, q, one.v.data(), out);
        for (size_t k = 0; k < StripVolume::FringeCount(t, q); k++) CHECK(distance(bend, out[k].x, out[k].z) >= 4 - 1e-3f);
        // Two rows with their bodies on opposite sides meet at a post: both open, nothing pokes through the other card.
        const std::vector<float> weave = {-60, -10, -1, -10, 1, 10, 60, 10};
        Cards two; two.add(-20, 0, 0, 0, 0, 0, 5); two.add(0, 0, 20, 0, 0, 0, 5); const auto pair = model(two.v, two.ix, two.tex, 0x9f4, {"tre_a.dds"});
        CHECK(e.Load(road.data(), road.size(), pair.data(), pair.size(), none)); e.Join(weave.data(), 4); StripVolume::Body l;
        CHECK(e.Shape(two.v.data(), 0.9f, true, weave.data(), 4, l) && l.open[1] && l.fringe[1][0] == 0 && l.fringe[1][1] == 0);
    }
    // A cliff right behind: the body gets thinner instead of growing legs, and what is left is bounded.
    {
        std::vector<MeshVertexF> cl = {mv(-60, 0, -20), mv(60, 0, -20), mv(-60, 0, .4f), mv(60, 0, .4f), mv(-60, -30, 3), mv(60, -30, 3)};
        const auto edge = model(cl, {0, 1, 2, 1, 3, 2, 2, 3, 4, 3, 5, 4}, {0, 0, 0, 0}, 0x9f4, {"grass.dds"});
        Site e; CHECK(e.Load(edge.data(), edge.size(), sht.data(), sht.size(), none)); e.Join(route.data(), 3); StripVolume::Body f; CHECK(e.Shape(card + 12, 2.0f, true, route.data(), 3, f));
        CHECK(f.reach[0][1] < 1.0f && f.reach[0][1] > 0.4f && f.drop[0][StripVolume::kBackRow] <= 5.0f && f.drop[0][StripVolume::kBackRow] > 1);
    }
    // No ground drawn behind the card: its own height is kept. Rounded crests: heights are the drawn ones.
    {
        const auto bare = model({mv(-60, 0, -20), mv(60, 0, -20), mv(-60, 0, .2f), mv(60, 0, .2f)}, {0, 1, 2, 1, 3, 2}, {0, 0}, 0x9f4, {"grass.dds"});
        Site e; CHECK(e.Load(bare.data(), bare.size(), sht.data(), sht.size(), none)); e.Join(route.data(), 3); StripVolume::Body f; CHECK(e.Shape(card + 12, 2.0f, true, route.data(), 3, f) && f.drop[0][2] <= kSink + 1e-4f && f.reach[0][1] == 2.0f);
        CHECK(e.Load(road.data(), road.size(), sht.data(), sht.size(), [](float, float, float) { return 0.2f; })); e.Join(route.data(), 3); StripVolume::Body lifted; CHECK(e.Shape(card, 0.9f, true, route.data(), 3, lifted));
        CHECK(std::fabs(lifted.drop[0][2] - b0.drop[0][2] - 0.2f) < 1e-3f);
    }
    // Finland hedge: sides only at free ends, made of the card's foliage and not one dark texel; back foot on the ground.
    {
        std::vector<FixedStrip::Vertex> plain, end, mid; const float away[3] = {0, 0, 1};
        CHECK(StripHedge::Build(card, ids, away, alpha.data(), 64, 32, plain) && StripHedge::Build(card, ids, away, alpha.data(), 64, 32, end, &b0) && StripHedge::Build(card + 4, ids, away, alpha.data(), 64, 32, mid, &b1));
        CHECK(mid.size() == plain.size() - 24 && end.size() == mid.size() + 36);
        float low = 1e30f, u0 = 1, u1 = 0; for (size_t i = mid.size(); i < end.size(); i++) { u0 = std::fmin(u0, end[i].source.textureCoordinates[0][0]); u1 = std::fmax(u1, end[i].source.textureCoordinates[0][0]); }
        for (auto &v : end) { low = std::fmin(low, v.source.y); CHECK(v.source.z >= -1e-4f && v.source.z <= 0.9f + 1e-3f && v.source.x >= -20 - 1e-4f && v.source.x <= -10 + 1e-4f); }
        CHECK(u0 == 0 && u1 > 0.09f && u1 < 0.3f && low < -0.39f && low > -0.7f);
    }
    // Greece1 wall: front layer untouched, layers behind stand on the ground, free ends closed.
    {
        const float away[3] = {0, 0, 1}; std::vector<BrushRelief::Vertex> v, w; std::vector<unsigned short> ix, jx; const size_t grid = (BrushRelief::kGridX + 1) * (BrushRelief::kGridY + 1);
        CHECK(BrushRelief::Build(card + 12, away, alpha.data(), 64, 32, 100, true, v, 4)); BrushRelief::Indices(true, ix, 4); w = v; jx = ix; StripVolume::Body f;
        FitWall(card + 12, away, f, 4, w, jx); CHECK(w.size() == v.size() && jx.size() == ix.size());   // place unknown: as it was
        CHECK(shape(3, f, 3.2f)); FitWall(card + 12, away, f, 4, w, jx);
        CHECK(w.size() == v.size() + 2 * 10 && jx.size() == ix.size() + 2 * 4 * 12); for (auto i : jx) CHECK(i < w.size());
        CHECK(!memcmp(w.data(), v.data(), grid * sizeof v[0]));
        for (size_t i = grid; i < w.size(); i++) {
            CHECK(w[i].z >= -1e-4f && w[i].z <= 3.2f + 1e-3f && w[i].x >= 20 - 1e-4f && w[i].x <= 30 + 1e-4f);
            const bool foot = i < v.size() ? int(i % grid) / (BrushRelief::kGridX + 1) == BrushRelief::kGridY : (i - v.size()) % 2 == 1;
            const float land = w[i].z <= 0.5f ? 0 : 0.5f - w[i].z; if (foot) CHECK(w[i].y <= land + 0.011f && w[i].y >= land - 0.4f);
        }
    }
    CHECK(sht == sht0 && road == road0);
    s.Clear(); CHECK(!s.Ready() && !s.Joined());
    puts("strip site: posts, free ends, ground, cliff, hedge and wall bodies pass");
    return 0;
}
