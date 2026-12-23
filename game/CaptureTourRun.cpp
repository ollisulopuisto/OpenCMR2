// --capture-tour N, the game side: shows the camera at N points of the loaded stage's route and saves a
// picture at each (CaptureTour.h has the geometry and the sequence). It only moves the shown view and reads
// the route, the collision ground and the drawn road's offset. The car stays parked at the start.
#include "port/types.h"
#include "AttractCapture.h"
#include "CaptureTour.h"
#include "Car.h"
#include "RallyRoute.h"
#include "RoadCrestDraw.h"
#include "RallyData.h"
#include "port/gfx.h"
#include "port/sys.h"
#pragma push_macro("rand")
#undef rand
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#pragma pop_macro("rand")
bool Track_CameraGroundHeight(FixVector *point, int *height);
void View_SetTourPose(unsigned char view, const double pos[3], double yaw, double pitch, int start);

namespace {
struct Tour {
    bool ready = false;
    CaptureTour::Route route;
    std::vector<double> at, height;
    CaptureTour::Sequence sequence;
    unsigned serial = 0;
    std::string file;
} g_tour;

void Finish()
{
    AttractCapture::State &s = AttractCapture::S();
    s.done = true;
    if (s.manifest) fclose(s.manifest);
    s.manifest = NULL;
    Sys_RequestQuit();
}
bool Begin()
{
    Tour &t = g_tour;
    t = Tour{};
    t.ready = true;
    for (int i = 0; g_routeNodes && i < g_routeNodeCount; i++)
        t.route.Add(g_routeNodes[i].position.x / 65536.0, g_routeNodes[i].position.z / 65536.0);
    t.at = CaptureTour::ShotDistances(t.route.Length(), AttractCapture::TourShots());
    t.height = CaptureTour::HeightProfile(t.route, Car_Get(0)->position.y / 65536.0, [](double x, double z, double near_, double &y) {
        FixVector p = {(int)std::lround(x * 65536), (int)std::lround(near_ * 65536), (int)std::lround(z * 65536)};
        int h = 0;
        if (!Track_CameraGroundHeight(&p, &h)) return false;
        y = h / 65536.0;
        return true;
    });
    t.sequence.count = (int)t.at.size();
    if (t.at.empty() || t.height.empty()) {
        Sys_Log("capture tour: this stage has no route or no road under it (%d nodes); nothing captured", g_routeNodeCount);
        return false;
    }
    Sys_Log("capture tour: route of %d nodes, %.0f units long", g_routeNodeCount, t.route.Length());
    return true;
}
bool FileHasContent(const std::string &path)   // the capture serial also advances when saving failed
{
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    const long size = ftell(f);
    fclose(f);
    return size > 0;
}
}

// Once per rendered race frame, after the simulation step and the game's own camera update.
void CaptureTour_Frame(void)
{
    if (!AttractCapture::TourRunning()) return;
    Tour &t = g_tour;
    const bool start = !t.ready;
    if (start && !Begin()) { Finish(); return; }
    AttractCapture::State &s = AttractCapture::S();
    auto pose = [&](int shot, double &ground, double &offset) {
        const double d = t.at[shot];
        const CaptureTour::Point p = t.route.At(d);
        ground = CaptureTour::HeightAt(t.height, d);
        offset = RoadCrest_Fixed((int)std::lround(p.x * 65536), (int)std::lround(ground * 65536), (int)std::lround(p.z * 65536)) / 65536.0;
        return CaptureTour::PoseAt(t.route, d, ground + offset, CaptureTour::HeightAt(t.height, d + CaptureTour::kLookAhead));
    };
    double ground, offset;
    const int shown = t.sequence.shot;
    const auto action = t.sequence.Step(t.sequence.pending && Gfx_GetCaptureSerial() != t.serial);
    if (action == CaptureTour::Sequence::Shoot) {
        char name[32];
        snprintf(name, sizeof name, "tour-%03d.png", shown);
        t.file = std::string(s.dir) + "/" + name;
        t.serial = Gfx_GetCaptureSerial();
        Gfx_RequestCapture(t.file.c_str());
    } else if (action == CaptureTour::Sequence::Saved || action == CaptureTour::Sequence::Missed) {
        const bool ok = action == CaptureTour::Sequence::Saved && FileHasContent(t.file);
        if (!ok) Sys_Log("capture tour: shot %d was not saved (%s)", shown, t.file.c_str());
        const CaptureTour::Pose p = pose(shown, ground, offset);
        if (s.manifest) {
            fprintf(s.manifest, "%d,tour-%03d.png,%d,%d,%d,%.2f,%.2f,%.3f,%.3f,%.3f,%.2f,%.2f,%.3f,%.4f\n", shown, shown, ok ? 1 : 0,
                    (int)(BYTE)RallyDataCountryIndex(), (int)(BYTE)RallyDataStageIndex(), t.at[shown], t.route.Length(), p.x, p.y, p.z,
                    p.yaw * 57.29577951, p.pitch * 57.29577951, ground, offset);
            fflush(s.manifest);
        }
        s.next = t.sequence.shot;
    }
    if (t.sequence.shot >= t.sequence.count) {
        Sys_Log("capture tour: finished, %d shots", t.sequence.count);
        Finish();
        return;
    }
    const CaptureTour::Pose p = pose(t.sequence.shot, ground, offset);
    const double pos[3] = {p.x, p.y, p.z};
    View_SetTourPose(0, pos, p.yaw, p.pitch, start ? 1 : 0);
}
