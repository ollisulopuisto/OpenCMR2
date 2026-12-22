// OpenCMR2: opt-in "dynamic" chase-camera shake (--camera-shake-style dynamic,
// [video] video.camera_shake_dynamic=1). Replaces the classic random jitter of
// the regular chase camera with camera-space motion that follows the car:
//  * a small, mostly vertical tremor that stays near zero on smooth ground and
//    grows with road roughness and speed (no random numbers, so it is steady
//    from frame to frame and reproducible);
//  * one short damped kick when a hit or hard landing raises the car's shake
//    level, instead of continuous wobble.
// It only offsets the camera position along the camera's own up/right axes: no
// yaw, roll, FOV, blur or HUD change, and the aim is untouched. Units are the
// 16.16 world units of the camera position; `amount` is the existing
// video.camera_shake_amount percent. Float maths, header only, unit-tested.
#pragma once
#include <cmath>

struct DynamicShakeState {
    float phase = 0.f;        // tremor phase, seconds
    float kick = 0.f;         // kick displacement (up)
    float kickVel = 0.f;      // kick velocity
    float rough = 0.f;        // smoothed roughness 0..1
    int lastLevel = 0;        // shake level seen last frame, to catch the rising edge
    float outUp = 0.f, outRight = 0.f;  // offset to apply this frame
    void Reset() { *this = DynamicShakeState(); }
};

namespace DynamicShake {
// One state per chase record, shared by setup/restart and matrix updates.
inline DynamicShakeState &RecordState(unsigned index)
{
    static DynamicShakeState states[8];
    return states[index & 7];
}

inline void ResetRecord(unsigned index)
{
    if (index < 8) RecordState(index).Reset();
}

constexpr float kTremorPeak = 0.035f;  // world units at full speed, full roughness, amount 100
constexpr float kKickPeak = 0.12f;     // world units for the hardest hit at amount 100
constexpr float kKickOmega = 22.f;     // rad/s, about 3.5 Hz
constexpr float kKickDamping = 0.45f;  // damping ratio: settles in about half a second
constexpr float kRightShare = 0.3f;    // sideways part of the tremor, the rest is vertical

inline float Clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

// speedRatio 0..1 (1 = full speed), roughness 0..1 (suspension movement),
// level 0..8 (the car's shake level this frame), amountPct 0..200, dt seconds.
inline void Step(DynamicShakeState &s, float dt, float speedRatio, float roughness, int level, int amountPct)
{
    if (!(dt > 0.f) || !std::isfinite(dt) || !std::isfinite(speedRatio) || !std::isfinite(roughness)) {
        s.outUp = s.outRight = 0.f;
        return;
    }
    if (dt > 0.1f) dt = 0.1f;
    float amount = Clamp(amountPct, 0, 200) / 100.f;
    speedRatio = Clamp(speedRatio, 0.f, 1.f);
    roughness = Clamp(roughness, 0.f, 1.f);

    // Roughness eases in and out so a single bumpy frame is not a spike.
    float follow = Clamp(dt * 8.f, 0.f, 1.f);
    s.rough += (roughness - s.rough) * follow;

    // Kick on the rising edge of the shake level, scaled by how hard the hit was.
    if (level > 0 && level > s.lastLevel) {
        float strength = Clamp(level / 8.f, 0.f, 1.f);
        s.kickVel -= strength * kKickPeak * kKickOmega * 1.6f;  // camera dips, then settles
    }
    s.lastLevel = level;

    // Damped spring, substepped so a long frame stays stable.
    int steps = (int)(dt / 0.004f) + 1;
    float h = dt / steps;
    for (int i = 0; i < steps; i++) {
        float acc = -kKickOmega * kKickOmega * s.kick - 2.f * kKickDamping * kKickOmega * s.kickVel;
        s.kickVel += acc * h;
        s.kick += s.kickVel * h;
    }
    s.kick = Clamp(s.kick, -kKickPeak * 1.5f, kKickPeak * 1.5f);

    s.phase += dt;
    if (s.phase > 1000.f) s.phase -= 1000.f;
    float tremor = kTremorPeak * s.rough * speedRatio;  // zero when still or on smooth ground
    float v = .6f * std::sin(s.phase * 37.f) + .4f * std::sin(s.phase * 57.f + 1.3f);
    float x = .6f * std::sin(s.phase * 31.f + .7f) + .4f * std::sin(s.phase * 49.f);
    s.outUp = amount * (tremor * v + s.kick);
    s.outRight = amount * tremor * kRightShare * x;
}
}  // namespace DynamicShake
