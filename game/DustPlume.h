#ifndef OPENCMR2_DUST_PLUME_H
#define OPENCMR2_DUST_PLUME_H
#include <cmath>
struct Texture;
#include "Particle.h"
// One extra particle template, using the existing400particle pool. Up to96
// cloud billboards; at least64pool slots stay free for original effects.
constexpr int DUST_PLUME_TYPE = 0x20;
constexpr int DUST_PLUME_MAX = 96;
constexpr int DUST_PLUME_LIFE = 150; // fixed particle simulation steps; wall time follows game stepping
inline void DustPlume_Step(Particle &p, const FixVector &wind) {
    // Fixed-step visual advection, deliberately independent of owner position.
    p.position.x += (wind.x/10-p.position.x)/32;
    p.position.z += (wind.z/10-p.position.z)/32;
    p.position.y += (0x500-p.position.y)/48;
    p.sourceVector.x += p.position.x;
    p.sourceVector.y += p.position.y;
    p.sourceVector.z += p.position.z;
    p.vector0x28 = p.sourceVector;
    int elapsed = DUST_PLUME_LIFE - (p.age >> 16);
    if (elapsed < 0) elapsed = 0;
    if (elapsed > DUST_PLUME_LIFE) elapsed = DUST_PLUME_LIFE;
    // Smooth fade-in avoids visible pop, fading tail retains the old bend.
    int fadeIn = elapsed < 12 ? elapsed : 12;
    int fadeOut = (DUST_PLUME_LIFE-elapsed);
    int alpha = 75 * fadeIn * fadeOut / (12*DUST_PLUME_LIFE);
    p.type0x52 = p.type0x56;
    p.type0x56 = (BYTE)alpha;
    p.size = 0x6000 + elapsed * 0x30000 / DUST_PLUME_LIFE;
}
inline bool DustPlume_Surface(bool dirt, bool gravel, bool water, bool snow, bool ice) {
    return (dirt || gravel) && !water && !snow && !ice;
}
// Rain lays the dust, as the original does with its own wheel particles: rain 0..0x10000 (the view's strength) thins the puffs,
// none from half strength up. `turn` spreads the ones left evenly over wheels and steps.
inline bool DustPlume_RisesInRain(int rain, unsigned turn) {
    if (rain <= 0) return true;
    return (int)((turn * 40503u >> 4) % 0x8000u) >= rain;
}
// The original tiny wheel particles use some green-dominant country dirt
// palettes. Do not amplify that grass-like tint into a whole soil cloud.
inline void DustPlume_SoilTint(float &r,float &g,float &b) {
    if(g>r){float green=g;r=green*1.12f;if(r>1.f)r=1.f;g=green*.84f;}
}
// Airborne soil is softer and less saturated than a thrown chip. Preserve
// the surface hue without turning an olive/red chip palette into grass or
// brick-coloured smoke. Used by BOTH cloud render paths, not paint deposits.
inline void DustPlume_CloudTint(float &r,float &g,float &b) {
    DustPlume_SoilTint(r,g,b);
    float grey=.30f*r+.59f*g+.11f*b;
    r=.45f*r+.55f*grey;g=.45f*g+.55f*grey;b=.45f*b+.55f*grey;
}
// video.dust_plume_amount (0..300, default 200) scales the live cloud cap:
// 100 = the original 96, 200 = 192, 300 = 288 (the hard ceiling).
inline int DustPlume_LiveCap(int amountPercent) {
    int a = amountPercent < 0 ? 0 : amountPercent > 300 ? 300 : amountPercent;
    int cap = DUST_PLUME_MAX * a / 100;
    return cap > DUST_PLUME_MAX * 3 ? DUST_PLUME_MAX * 3 : cap;
}
inline bool DustPlume_HasBudget(int active, int clouds, int capacity, int cloudCap) {
    return capacity > 64 && clouds < cloudCap && active < capacity-64;
}
// Wheel-thrown dust/chip specks (particle types 0x10..0x17): stretch the
// billboard along its screen-space motion so a speck reads as a soft wedge
// thrown off the wheel instead of a separate round blob (user: "make em more
// cloudlike, triangular? not separate blobs"). Pure maths, see
// tests/wheel_speck_streak.cpp. dr/du/dd is one simulation step of motion in
// the camera basis (world units); dd <= 0 means at/behind the camera plane.
// Returns false when the speck keeps its original round quad.
inline bool WheelSpeck_StreakParams(float dr, float du, float dd, int stretchPercent,
                                    int *angle12, float *lengthMul, float *alphaMul) {
    if (stretchPercent <= 0 || dd <= 0.f) return false;
    if (stretchPercent > 100) stretchPercent = 100;
    float len2 = dr * dr + du * du;
    if (len2 < 1e-8f) return false;   // no screen motion: nothing to align to
    const float tau = 6.2831853f;
    float turns = std::atan2(du, dr) / tau;
    if (turns < 0.f) turns += 1.f;
    *angle12 = (int)std::floor(turns * 4096.f + 0.5f) & 0xfff;
    float len = std::sqrt(len2);
    float f = len / 2.0f;             // full stretch at 2 world units per step
    if (f > 1.f) f = 1.f;
    *lengthMul = 1.f + (stretchPercent / 100.f) * (0.5f + 2.5f * f);   // 1.5x..4x at 100
    *alphaMul = 0.85f;                // stretched specks soften a touch
    return true;
}
struct BillboardDef; struct SceneNode;
void DustPlume_AdvanceWorld(int step16_16);
void DustPlume_Update(Particle *, ParticleType *, SceneNode *);
void DustPlume_Emit(FixVector *world, FixVector *velocity, BYTE *colour, BYTE shade, BYTE viewMask);
#endif
