#ifndef OPENCMR2_PARTICLE_LIGHT_H
#define OPENCMR2_PARTICLE_LIGHT_H

#include "LightField.h"
#include "SnowGlint.h"
#include <cmath>

// Particle light response (video.particle_light, 0/1, default 0): rain streaks
// and splashes (original pool and the precipitation sidecar), dust plumes
// (fallback sheets and the GPU volume lobes), wheel spray/splash and tyre chips
// brighten inside car light beams. Same light field (game/LightField.h) and the
// same beam cone (SnowGlint_ConeBoost) the fog response, snow glints and air
// motes already use - no second light model. The only per-class difference is
// how the medium scatters light toward the eye: water drops and fine dust throw
// most of it forward (a Henyey-Greenstein lobe around the beam direction),
// opaque chips scatter about evenly. Tinted per light (warm headlights, red
// rear lamps). Colour only, applied at draw time from positions already on
// screen: no particle state, no random numbers, no time step - replays and
// frame rate cannot change it, and nothing feeds back into physics.
// Pure maths, covered by tests/particle_light.cpp.

enum ParticleLightMaterial {
    PARTICLE_LIGHT_NONE = 0,
    PARTICLE_LIGHT_RAIN,     // falling drops and their splashes
    PARTICLE_LIGHT_SPRAY,    // wheel water spray and splash drops
    PARTICLE_LIGHT_DUST,     // wheel dust/smoke/snow clouds and the dust plume
    PARTICLE_LIGHT_DEBRIS,   // tyre chips: gravel, leaf/grass/dirt specks
};

struct ParticleLightMaterialParams {
    float gain;        // scattered share at full cone on the axis, isotropic phase
    float anisotropy;  // Henyey-Greenstein g: 0 even, toward 1 forward-peaked
};

inline ParticleLightMaterialParams ParticleLight_Material(int material) {
    switch (material) {
    case PARTICLE_LIGHT_RAIN:   return {1.2f, 0.6f};   // drops: strong forward lobe
    case PARTICLE_LIGHT_SPRAY:  return {1.2f, 0.5f};
    case PARTICLE_LIGHT_DUST:   return {1.0f, 0.4f};   // fine dust: moderate forward lobe
    case PARTICLE_LIGHT_DEBRIS: return {0.8f, 0.0f};   // opaque chips: even
    default:                    return {0.f, 0.f};
    }
}

// Original particle pool type -> material. Exhaust, sparks, glass, paint,
// motes, glints and speed specks are not part of this response (motes and
// glints already have their own, sparks emit light).
inline int ParticleLight_PoolMaterial(int typeIndex, int dustPlumeType) {
    if (typeIndex == dustPlumeType) return PARTICLE_LIGHT_DUST;
    if (typeIndex >= 0x04 && typeIndex <= 0x0d) return PARTICLE_LIGHT_DUST;    // wheel trail clouds
    if (typeIndex == 0x0e || typeIndex == 0x0f || typeIndex == 0x18) return PARTICLE_LIGHT_SPRAY;
    if (typeIndex >= 0x10 && typeIndex <= 0x17) return PARTICLE_LIGHT_DEBRIS;  // wheel chips/specks
    if (typeIndex == 0x1d || typeIndex == 0x1e) return PARTICLE_LIGHT_DEBRIS;  // gravel spray
    return PARTICLE_LIGHT_NONE;
}

// Henyey-Greenstein phase relative to isotropic (1 everywhere at g = 0), with
// half an isotropic floor: real drops and dust also scatter some light back,
// so a beam seen from behind the lamp (the chase view of the own headlights)
// still lifts the particles in it, while looking into a beam (another car's
// lights, or the rear lamps from the chase camera) lights them most.
constexpr float PARTICLE_LIGHT_PHASE_FLOOR = 0.5f;
constexpr float PARTICLE_LIGHT_PHASE_MAX = 3.0f;
constexpr float PARTICLE_LIGHT_GAIN_MAX = 3.0f;   // per-channel colour multiplier cap

inline float ParticleLight_Phase(float cosTheta, float g) {
    if (cosTheta > 1.f) cosTheta = 1.f;
    if (cosTheta < -1.f) cosTheta = -1.f;
    if (g > 0.95f) g = 0.95f;
    if (g < -0.95f) g = -0.95f;
    float denom = 1.f + g * g - 2.f * g * cosTheta;
    float hg = (1.f - g * g) / (denom * std::sqrt(denom));
    float p = PARTICLE_LIGHT_PHASE_FLOOR + (1.f - PARTICLE_LIGHT_PHASE_FLOOR) * hg;
    return p > PARTICLE_LIGHT_PHASE_MAX ? PARTICLE_LIGHT_PHASE_MAX : p;
}

// Per-channel colour multipliers (>= 1) for a particle at world point p seen
// from eye e, lit by the light field sources. World units, floats. Returns
// true when any light reached the particle (gain[] stays 1 otherwise).
inline bool ParticleLight_Gain(float px, float py, float pz, float ex, float ey, float ez, int material,
                               const FogLightSource *lights, int count, float gain[3]) {
    gain[0] = gain[1] = gain[2] = 1.f;
    ParticleLightMaterialParams m = ParticleLight_Material(material);
    if (!(m.gain > 0.f) || !lights || count <= 0) return false;
    if (count > LIGHT_FIELD_MAX) count = LIGHT_FIELD_MAX;
    float vx = ex - px, vy = ey - py, vz = ez - pz;
    float vl = std::sqrt(vx * vx + vy * vy + vz * vz);
    if (vl > 1e-4f) { vx /= vl; vy /= vl; vz /= vl; } else { vx = vy = vz = 0.f; }
    bool lit = false;
    for (int i = 0; i < count; ++i) {
        const FogLightSource *L = &lights[i];
        float dx = L->dir.x / 65536.f, dy = L->dir.y / 65536.f, dz = L->dir.z / 65536.f;
        float cone = SnowGlint_ConeBoost(px, py, pz, L->pos.x / 65536.f, L->pos.y / 65536.f, L->pos.z / 65536.f,
                                         dx, dy, dz, L->intensity / 65536.f);
        if (!(cone > 0.f)) continue;
        float dl = std::sqrt(dx * dx + dy * dy + dz * dz);   // > 0: the cone is zero otherwise
        float cosTheta = (dx * vx + dy * vy + dz * vz) / dl;  // light travel vs toward the eye
        float s = cone * m.gain * ParticleLight_Phase(cosTheta, m.anisotropy);
        float tr = L->r / 65536.f, tg = L->g / 65536.f, tb = L->b / 65536.f;
        gain[0] += s * (tr > 0.f ? tr : 0.f);
        gain[1] += s * (tg > 0.f ? tg : 0.f);
        gain[2] += s * (tb > 0.f ? tb : 0.f);
        lit = true;
    }
    for (int c = 0; c < 3; ++c)
        if (gain[c] > PARTICLE_LIGHT_GAIN_MAX) gain[c] = PARTICLE_LIGHT_GAIN_MAX;
    return lit;
}

// Scales an 8-bit colour by the gains, saturating at 255.
inline void ParticleLight_ApplyRGB(unsigned char *r, unsigned char *g, unsigned char *b, const float gain[3]) {
    int c[3] = { (int)(*r * gain[0] + 0.5f), (int)(*g * gain[1] + 0.5f), (int)(*b * gain[2] + 0.5f) };
    *r = (unsigned char)(c[0] > 255 ? 255 : c[0]);
    *g = (unsigned char)(c[1] > 255 ? 255 : c[1]);
    *b = (unsigned char)(c[2] > 255 ? 255 : c[2]);
}

// The draw-time hook every game-side site calls: world position in 16.16, eye
// in world units, colour in place. enabled = video.particle_light. A no-op when
// disabled, for NONE materials and outside every beam, so off is bit-identical.
inline bool ParticleLight_ShadeRGB(bool enabled, int material, const FixVector *pos16, float ex, float ey, float ez,
                                   unsigned char *r, unsigned char *g, unsigned char *b) {
    if (!enabled || material == PARTICLE_LIGHT_NONE || !pos16) return false;
    float gain[3];
    if (!ParticleLight_Gain(pos16->x / 65536.f, pos16->y / 65536.f, pos16->z / 65536.f, ex, ey, ez, material,
                            g_fogLightSources, g_fogLightSourceCount, gain))
        return false;
    ParticleLight_ApplyRGB(r, g, b, gain);
    return true;
}

// ARGB vertex colour variant (rain streak quads): alpha untouched.
inline unsigned ParticleLight_ShadeARGB(unsigned argb, const float gain[3]) {
    unsigned char r = (unsigned char)(argb >> 16), g = (unsigned char)(argb >> 8), b = (unsigned char)argb;
    ParticleLight_ApplyRGB(&r, &g, &b, gain);
    return (argb & 0xff000000u) | ((unsigned)r << 16) | ((unsigned)g << 8) | b;
}

#endif
