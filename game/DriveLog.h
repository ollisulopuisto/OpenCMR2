#ifndef OPENCMR2_DRIVE_LOG_H
#define OPENCMR2_DRIVE_LOG_H
// --drive-log 1 (diagnostics.drive_log): what the player's car did, a row for each physics step in drive.csv beside the settings, to
// compare one way of driving with another: a keyboard's with a touch screen's. Reads the car only.
#include <cmath>
#include <cstdio>
struct Car;
void DriveLog_Step(const Car *car);

struct DriveLogRow {
    double ms = 0;
    int country = 0, stage = 0, replay = 0, gear = 0;
    double speed = 0;               // world units a step of 40 ms
    double wheel = 0;               // front wheels, degrees, right is plus
    int steer = 0;                  // what the player asked for, -63..63, right is plus
    double gas = 0, brake = 0;      // what the engine and the brakes give, 0..1
    int hand = 0;
    double x = 0, z = 0;            // where the car is
    double slip = 0;                // degrees between where it points and where it goes, plus: it goes to the right of its nose
};
inline const char *DriveLog_Header() { return "ms,country,stage,replay,speed,wheel_deg,steer,gas,brake,hand,gear,x,z,slip_deg"; }
// Heading and velocity on the ground, any length. A car that hardly moves or goes backwards has no slip to speak of.
inline double DriveLog_Slip(double hx, double hz, double vx, double vz)
{
    const double ahead = hx * vx + hz * vz, side = hz * vx - hx * vz, size = std::sqrt(vx * vx + vz * vz), length = std::sqrt(hx * hx + hz * hz);
    if (size < 0.1 || length < 1e-6 || ahead <= 0)
        return 0;
    return std::atan2(side, ahead) * 57.29577951308232;
}
inline int DriveLog_Format(char *out, size_t size, const DriveLogRow &r)
{
    return std::snprintf(out, size, "%.0f,%d,%d,%d,%.4f,%.2f,%d,%.3f,%.3f,%d,%d,%.2f,%.2f,%.2f\n", r.ms, r.country, r.stage, r.replay, r.speed, r.wheel,
                         r.steer, r.gas, r.brake, r.hand, r.gear, r.x, r.z, r.slip);
}
#endif
