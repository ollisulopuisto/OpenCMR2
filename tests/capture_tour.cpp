// --capture-tour: shot spacing along a route, heading, the road level kept under bridges, the shot sequence.
#include "CaptureTour.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
using namespace CaptureTour;
#define CHECK(x) do{if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;}}while(0)
static bool Near(double a, double b, double e = 1e-6) { return std::fabs(a - b) <= e; }

int main()
{
    // 1. Spacing: even steps between the margins, whatever the node spacing; a repeated node changes nothing.
    Route r;
    for (double z : {0.0, 1.0, 1.0, 3.0, 90.0, 100.0}) r.Add(5, z);   // 100 m towards +z
    r.Add(105, 100);                                                 // then 100 m towards +x
    CHECK(r.p.size() == 6 && Near(r.Length(), 200));
    std::vector<double> d = ShotDistances(r.Length(), 5);
    CHECK(d.size() == 5 && Near(d[0], 20) && Near(d[1], 60) && Near(d[2], 100) && Near(d[4], 180));
    CHECK(ShotDistances(200, 1) == std::vector<double>{100});
    CHECK(ShotDistances(200, 0).empty() && ShotDistances(0, 4).empty());
    d = ShotDistances(40, 3);   // a short route keeps its shots apart
    CHECK(Near(d[0], 10) && Near(d[1], 20) && Near(d[2], 30));
    CHECK(Near(r.At(50).x, 5) && Near(r.At(50).z, 50) && Near(r.At(150).x, 55) && Near(r.At(150).z, 100));
    CHECK(Near(r.At(-3).z, 0) && Near(r.At(999).x, 105));

    // 2. Heading: yaw = atan2(fx, fz); along +z it is 0, along +x a quarter turn; the last metres keep the end direction.
    CHECK(Near(PoseAt(r, 20, 0, 0).yaw, 0) && Near(PoseAt(r, 150, 0, 0).yaw, std::acos(0.0)));
    CHECK(Near(PoseAt(r, 200, 0, 0).yaw, std::acos(0.0)) && Near(PoseAt(r, 199.5, 0, 0).yaw, std::acos(0.0)));
    const double corner = PoseAt(r, 97, 0, 0).yaw;
    CHECK(corner > 0.5 && corner < 1.4);   // looks into the bend
    // Eye above the road, looking up on a climb and down on a drop, never steeply.
    CHECK(Near(PoseAt(r, 50, 7, 7).y, 7 + kEyeHeight) && Near(PoseAt(r, 50, 7, 7).x, 5));
    CHECK(PoseAt(r, 50, 0, 3).pitch > 0.03 && PoseAt(r, 50, 3, 0).pitch < -0.1 && PoseAt(r, 50, 0, 500).pitch <= 0.35);

    // 3. Heights: the road climbs 0.1 per metre and passes under a deck 6 m above it at 60..80 m; no ground at 30..35 m.
    Route s; s.Add(0, 0); s.Add(0, 100);
    auto ground = [](double, double z, double near_, double &y) {
        if (z >= 30 && z < 35) return false;
        const double road = z * 0.1, deck = road + 6;
        y = z >= 60 && z <= 80 && std::fabs(deck - near_) < std::fabs(road - near_) ? deck : road;
        return true;
    };
    std::vector<double> h = HeightProfile(s, 0, ground);
    CHECK(Near(HeightAt(h, 70), 7) && Near(HeightAt(h, 100), 10) && Near(HeightAt(h, 12.5), 1.25));
    CHECK(Near(HeightAt(h, 32), 2.9) && Near(HeightAt(h, 500), 10));
    h = HeightProfile(s, 50, [](double, double z, double, double &y) { y = 4; return z > 10; });
    CHECK(Near(HeightAt(h, 0), 4));   // a gap at the start takes the first height found
    CHECK(HeightProfile(s, 0, [](double, double, double, double &) { return false; }).empty());
    CHECK(HeightProfile(Route{}, 0, ground).empty());

    // 4. Sequence: settles before every picture, waits for the save, goes on after a lost one, ends.
    Sequence q; q.count = 3;
    int shoots = 0, saved = 0, missed = 0, frame = 0, sinceMove = 0;
    bool request = false;
    for (; frame < 5000; frame++, sinceMove++) {
        const int before = q.shot;
        const auto a = q.Step(request && before != 1);   // the picture of shot 1 never arrives
        request = false;
        if (a == Sequence::Shoot) { shoots++; request = true; CHECK(sinceMove >= Sequence::kSettle - 1); CHECK(q.shot == before); }
        if (a == Sequence::Saved) saved++;
        if (a == Sequence::Missed) missed++;
        if (q.shot != before) sinceMove = 0;
        if (a == Sequence::Done) break;
        if (q.pending && before == 0) request = true;
    }
    CHECK(shoots == 3 && saved == 2 && missed == 1 && q.shot == 3);
    CHECK(frame > Sequence::kFirstSettle + 2 * Sequence::kSettle + Sequence::kSaveTimeout && frame < 600);
    puts("capture tour ok");
    return 0;
}
