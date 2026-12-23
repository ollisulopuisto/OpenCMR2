#ifndef OPENCMR2_CAPTURE_TOUR_H
#define OPENCMR2_CAPTURE_TOUR_H
// --capture-tour N, the pure parts: N points spread evenly along a stage's route, the camera
// pose at each, the road height carried along the route, and the shot sequence. No game state:
// tests/capture_tour.cpp runs exactly this code. The game side is CaptureTourRun.cpp.
#pragma push_macro("rand")
#undef rand
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>
#pragma pop_macro("rand")

namespace CaptureTour {
constexpr double kEyeHeight = 1.8;   // above the drawn road
constexpr double kLookAhead = 12.0;  // the camera looks at the route this far ahead (metres)
constexpr double kEndMargin = 20.0;  // first and last shot: this far inside the route (the car is parked at the start)
constexpr double kProfileStep = 1.0; // road heights are read this often along the route

struct Point { double x, z; };

// The route in plan; repeated nodes are dropped so every segment has a direction.
struct Route {
    std::vector<Point> p;
    std::vector<double> at;   // distance along the route of each point
    void Add(double x, double z)
    {
        if (p.empty()) { p.push_back({x, z}); at.push_back(0); return; }
        const double l = std::hypot(x - p.back().x, z - p.back().z);
        if (l < 1e-6) return;
        at.push_back(at.back() + l); p.push_back({x, z});
    }
    bool Ready() const { return p.size() >= 2; }
    double Length() const { return at.empty() ? 0 : at.back(); }
    Point At(double d) const   // clamped to the route
    {
        if (p.empty()) return {0, 0};
        if (!(d > 0)) return p.front();
        if (d >= Length()) return p.back();
        const size_t i = (size_t)(std::upper_bound(at.begin(), at.end(), d) - at.begin());   // 1..size-1
        const double t = (d - at[i - 1]) / (at[i] - at[i - 1]);
        return {p[i - 1].x + (p[i].x - p[i - 1].x) * t, p[i - 1].z + (p[i].z - p[i - 1].z) * t};
    }
};

// Distances of `count` shots, equal steps from one margin to the other; one shot = the middle.
inline std::vector<double> ShotDistances(double length, int count, double margin = kEndMargin)
{
    std::vector<double> d;
    if (count < 1 || !(length > 0)) return d;
    if (count == 1) { d.push_back(length / 2); return d; }
    margin = std::max(0.0, std::min(margin, length / 4));
    for (int i = 0; i < count; i++) d.push_back(margin + (length - 2 * margin) * i / (count - 1));
    return d;
}

// Road height every kProfileStep along the route. `ground(x, z, near, y)` gives the surface height
// nearest to `near`; carrying it along keeps to the driven level under and on bridges. Gaps keep
// the last height, a gap at the start takes the first height found. Empty: no road found at all.
template <class Ground> std::vector<double> HeightProfile(const Route &r, double start, Ground ground)
{
    std::vector<double> h;
    if (!r.Ready()) return h;
    double last = start;
    bool any = false;
    const int n = (int)std::ceil(r.Length() / kProfileStep) + 1;
    for (int i = 0; i < n; i++) {
        const Point q = r.At(i * kProfileStep);
        double y = 0;
        if (ground(q.x, q.z, last, y)) {
            if (!any) std::fill(h.begin(), h.end(), y);
            last = y; any = true;
        }
        h.push_back(last);
    }
    if (!any) h.clear();
    return h;
}
inline double HeightAt(const std::vector<double> &h, double d)
{
    if (h.empty()) return 0;
    const double f = std::max(0.0, std::min(d / kProfileStep, (double)(h.size() - 1)));
    const size_t i = (size_t)f, j = std::min(i + 1, h.size() - 1);
    return h[i] + (h[j] - h[i]) * (f - (double)i);
}

struct Pose { double x, y, z, yaw, pitch; };   // yaw = atan2(fx, fz), pitch up is positive, as in FreeCam.h
// `eye`, `ahead`: road heights under the camera and under the point it looks at.
inline Pose PoseAt(const Route &r, double d, double eye, double ahead)
{
    const Point a = r.At(d);
    Point from = a, to = r.At(d + kLookAhead);
    // Too near the end to look ahead: the direction the route ends in.
    if (std::hypot(to.x - a.x, to.z - a.z) < kLookAhead / 4) { from = r.At(r.Length() - kLookAhead); to = r.At(r.Length()); ahead = eye; }
    Pose p = {a.x, eye + kEyeHeight, a.z, std::atan2(to.x - from.x, to.z - from.z), 0};
    // Half of the slope ahead, slightly down: the road stays in the picture on climbs and drops.
    p.pitch = std::atan2(0.5 * (ahead - eye), kLookAhead) - 0.06;
    p.pitch = std::max(-0.35, std::min(0.35, p.pitch));
    return p;
}

// One Step per rendered frame. The pose of shot `shot` is shown all the time until its picture is saved.
struct Sequence {
    static constexpr int kFirstSettle = 150, kSettle = 45, kSaveTimeout = 240;   // rendered frames
    enum Action { Wait, Shoot, Saved, Missed, Done };
    int count = 0, shot = 0, frames = 0;
    bool pending = false;
    Action Step(bool saved)
    {
        if (shot >= count) return Done;
        frames++;
        if (pending) {
            if (!saved && frames <= kSaveTimeout) return Wait;
            pending = false; frames = 0; shot++;
            return saved ? Saved : Missed;
        }
        if (frames < (shot == 0 ? kFirstSettle : kSettle)) return Wait;
        pending = true; frames = 0;
        return Shoot;
    }
};
}
#endif
