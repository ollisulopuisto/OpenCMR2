// Complete cockpit interior (video.cockpit_full_interior), pure geometry on a made-up cabin:
// left-hand drive, x forward, half width 0.7, wheel at (0.2, 0.1, 0.35).
#include "CabinInterior.h"
#include <cstdio>
#include <cstdlib>
using namespace CabinInterior;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); std::exit(1); } } while (0)

static Vertex V(float x, float y, float z) { Vertex v = {}; v.p[0] = x; v.p[1] = y; v.p[2] = z; v.n[2] = -1; v.uv[0] = x; v.uv[1] = y; v.diffuse = 0xff112233u; return v; }
static void Quad(std::vector<Tri> &o, Vertex a, Vertex b, Vertex c, Vertex d, int tex)
{
    Tri t = {}; t.texture = tex;
    t.v[0] = a; t.v[1] = b; t.v[2] = c; o.push_back(t);
    t.v[0] = a; t.v[1] = c; t.v[2] = d; o.push_back(t);
}
static std::vector<Tri> Cabin(bool passengerDoor)
{
    std::vector<Tri> s;
    Quad(s, V(.8f, -.5f, .7f), V(.8f, .1f, .7f), V(-.1f, .1f, .7f), V(-.1f, -.5f, .7f), 1);          // driver's door
    Quad(s, V(.8f, .1f, .7f), V(.75f, .1f, .7f), V(.1f, .55f, .6f), V(.15f, .55f, .6f), 2);          // pillar
    Quad(s, V(.15f, .55f, .6f), V(.1f, .6f, .6f), V(-.1f, .6f, .6f), V(-.1f, .55f, .6f), 2);         // roof rail
    Quad(s, V(.2f, .6f, .6f), V(.2f, .6f, -.6f), V(-.1f, .6f, -.6f), V(-.1f, .6f, .6f), 3);          // roof
    Quad(s, V(.8f, -.5f, .7f), V(.8f, -.5f, -.7f), V(0, -.5f, -.7f), V(0, -.5f, .7f), 4);            // floor
    Quad(s, V(.8f, .1f, .7f), V(.8f, .1f, -.7f), V(.8f, -.5f, -.7f), V(.8f, -.5f, .7f), 5);          // dash face
    if (passengerDoor) Quad(s, V(.8f, -.5f, -.7f), V(.8f, .1f, -.7f), V(-.1f, .1f, -.7f), V(-.1f, -.5f, -.7f), 9);
    return s;
}
static bool Hit(const std::vector<Tri> &t, float x, float y, float z) { const float p[3] = { x, y, z }; return Near(t, p, .01f); }

int main()
{
    const std::vector<Tri> shell = Cabin(false);
    Result r = Build(shell, .2f, .1f, .35f);
    CHECK(r.mirrored > 0 && r.extended > 0 && (int)r.tris.size() == r.mirrored + r.extended);
    CHECK(Hit(r.tris, .3f, -.2f, -.7f));                    // passenger door
    CHECK(Hit(r.tris, .4f, .34f, -.65f));                   // passenger pillar
    CHECK(Hit(r.tris, -1, -.2f, .7f) && Hit(r.tris, -1, -.2f, -.7f));     // both doors go on
    CHECK(Hit(r.tris, -1, .6f + kRoofRise, 0) && Hit(r.tris, -1, -.5f, 0));   // roof (stepped up) and floor go on
    CHECK(!Hit(r.tris, -1, .6f, 0));                        // no flat panel right above the eye
    CHECK(Hit(r.tris, -1, .66f, .6f) && Hit(r.tris, -1, .66f, -.6f));     // the step is closed at the sides
    CHECK(!Hit(r.tris, -.3f, .3f, .65f) && !Hit(r.tris, -.3f, .3f, -.65f));   // side windows stay open
    CHECK(!Hit(r.tris, 0, 0, 0));                           // nothing inside the cabin
    for (const Tri &t : r.tris) {
        CHECK(t.texture >= 1 && t.texture <= 4);            // own textures; the dash face is not continued
        for (const Vertex &v : t.v) CHECK(v.diffuse == 0xff112233u && v.p[0] >= .2f - kRearLength - 1e-4f);
    }
    // Mirrored normals point into the cabin again, and so does the winding.
    float a[3], b[3];
    for (int i = 0; i < r.mirrored; i++)
        if (r.tris[i].texture == 1) CHECK(r.tris[i].v[0].n[2] == 1);
    CHECK(Normal(shell[0], a));
    for (int i = 0; i < r.mirrored; i++)
        if (r.tris[i].texture == 1) { CHECK(Normal(r.tris[i], b)); CHECK(a[2] * b[2] < 0); break; }

    // A door that is already there is kept, not doubled.
    Result own = Build(Cabin(true), .2f, .1f, .35f);
    for (int i = 0; i < own.mirrored; i++) CHECK(own.tris[i].texture != 1);

    // Right-hand drive: the same cabin reflected gives the same result, reflected.
    std::vector<Tri> rhd = shell;
    for (Tri &t : rhd) for (Vertex &v : t.v) v.p[2] = -v.p[2];
    Result q = Build(rhd, .2f, .1f, -.35f);
    CHECK(q.mirrored == r.mirrored && q.extended == r.extended && Hit(q.tris, .3f, -.2f, .7f));

    // Nothing to go by: nothing is made up.
    CHECK(Build({}, .2f, .1f, .35f).tris.empty());
    CHECK(Build(shell, .2f, .1f, 0).tris.empty());
    std::vector<Tri> bad = shell; bad[0].v[0].p[1] = NAN;
    CHECK(Build(bad, .2f, .1f, .35f).tris.empty());

    // Window glass: the side pane goes on rearward and gets a twin; the windscreen is one sheet, without the
    // side panes or a loose dial glass.
    std::vector<Tri> glass;
    Quad(glass, V(.7f, .1f, .7f), V(.1f, .55f, .6f), V(-.1f, .55f, .6f), V(-.1f, .1f, .7f), 6);
    const size_t sideCount = glass.size();
    Quad(glass, V(.8f, .1f, .65f), V(.8f, .1f, -.65f), V(.2f, .55f, -.55f), V(.2f, .55f, .55f), 7);
    Quad(glass, V(.55f, .02f, .4f), V(.55f, .02f, .3f), V(.54f, .12f, .3f), V(.54f, .12f, .4f), 8);
    const Result w = Build(shell, .2f, .1f, .35f, glass);
    CHECK(w.tris.size() == r.tris.size());
    CHECK(Hit(w.glass, -1, .3f, .655f) && Hit(w.glass, -1, .3f, -.655f) && Hit(w.glass, .1f, .3f, -.655f));
    CHECK(!Hit(w.glass, .1f, .3f, .655f));                  // the original pane is not drawn twice
    for (const Tri &t : w.glass) CHECK(t.texture == 6);
    const std::vector<Tri> screen = Windscreen(glass);
    CHECK(screen.size() == 2 && screen[0].texture == 7 && sideCount == 2);
    CHECK(Windscreen({}).empty());

    CHECK(IsDriverPart(.1f, .55f, .35f) && !IsDriverPart(-.7f, .7f, .35f) && !IsDriverPart(.1f, .8f, .35f));
    CHECK(SkipNodeType(0x18) && SkipNodeType(0x19) && SkipNodeType(0x1b) && !SkipNodeType(0x14) && !SkipNodeType(0x1d));
    std::printf("cockpit_full_interior ok\n");
}
