// Particle light response (video.particle_light, game/ParticleLight.h): rain,
// dust plumes, wheel spray/splash and tyre chips brighten in car light beams
// from the shared light field. Pins the pool material map, the
// Henyey-Greenstein forward-scatter phase, the beam gain (inside vs outside,
// behind the lamp, past reach, tint, cap, determinism), and that the draw-time
// hook is an exact no-op when disabled or outside every beam.
#include "port/types.h"
#include "ParticleLight.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>

FogLightSource g_fogLightSources[LIGHT_FIELD_MAX];
int g_fogLightSourceCount = 0;

static int failures = 0;
static void check(bool ok, const char *msg) {
    if (!ok) { fprintf(stderr, "particle_light: FAIL %s\n", msg); ++failures; }
}

static void addLamp(float x, float y, float z, float dx, float dy, float dz, float intensity, float r, float g, float b) {
    FixVector pos = { (int)(x * 65536), (int)(y * 65536), (int)(z * 65536) };
    FixVector dir = { (int)(dx * 65536), (int)(dy * 65536), (int)(dz * 65536) };
    LightField_Add(&pos, &dir, (int)(intensity * 65536), (int)(r * 65536), (int)(g * 65536), (int)(b * 65536));
}

int main() {
    // Material map: the requested particle classes respond, everything else stays out.
    const int plume = 0x20;   // DUST_PLUME_TYPE (DustPlume.h)
    check(ParticleLight_PoolMaterial(plume, plume) == PARTICLE_LIGHT_DUST, "dust plume type is dust");
    check(ParticleLight_PoolMaterial(0x04, plume) == PARTICLE_LIGHT_DUST, "wheel trail cloud 0x04 is dust");
    check(ParticleLight_PoolMaterial(0x0d, plume) == PARTICLE_LIGHT_DUST, "wheel trail cloud 0x0d is dust");
    check(ParticleLight_PoolMaterial(0x0e, plume) == PARTICLE_LIGHT_SPRAY, "splash spray 0x0e is spray");
    check(ParticleLight_PoolMaterial(0x0f, plume) == PARTICLE_LIGHT_SPRAY, "splash spray 0x0f is spray");
    check(ParticleLight_PoolMaterial(0x18, plume) == PARTICLE_LIGHT_SPRAY, "splash drop 0x18 is spray");
    for (int t = 0x10; t <= 0x17; ++t) check(ParticleLight_PoolMaterial(t, plume) == PARTICLE_LIGHT_DEBRIS, "wheel chips are debris");
    check(ParticleLight_PoolMaterial(0x1d, plume) == PARTICLE_LIGHT_DEBRIS, "gravel 0x1d is debris");
    check(ParticleLight_PoolMaterial(0x1e, plume) == PARTICLE_LIGHT_DEBRIS, "gravel 0x1e is debris");
    const int excluded[] = { 0, 1, 2, 3, 0x19, 0x1a, 0x1b, 0x1c, 0x1f, 0x21, 0x22, 0x23 };   // 0x21 speed motes, 0x22 air motes, 0x23 snow glints
    for (int t : excluded) check(ParticleLight_PoolMaterial(t, plume) == PARTICLE_LIGHT_NONE, "exhaust/sparks/glass/motes/glints excluded");

    // Phase: isotropic at g = 0, forward > side > back for g > 0, floor and cap hold.
    check(std::fabs(ParticleLight_Phase(1.f, 0.f) - 1.f) < 1e-5f && std::fabs(ParticleLight_Phase(-1.f, 0.f) - 1.f) < 1e-5f,
          "g = 0 is isotropic");
    float fwd = ParticleLight_Phase(1.f, 0.6f), side = ParticleLight_Phase(0.f, 0.6f), back = ParticleLight_Phase(-1.f, 0.6f);
    check(fwd > side && side > back, "forward lobe: forward > side > back");
    check(back >= PARTICLE_LIGHT_PHASE_FLOOR, "back scatter keeps the isotropic floor");
    check(fwd <= PARTICLE_LIGHT_PHASE_MAX, "forward lobe capped");
    check(ParticleLight_Phase(2.f, 0.6f) == ParticleLight_Phase(1.f, 0.6f), "cosine clamped");

    // Light field: one warm-white headlight at the origin pointing +z.
    LightField_Clear();
    addLamp(0, 1, 0, 0, 0, 1, 1.f, 1.f, 0.9f, 0.8f);
    float g[3];
    // Eye behind the lamp (chase view of own headlights): back scatter, still lifts.
    bool lit = ParticleLight_Gain(0, 1, 8, 0, 2, -6, PARTICLE_LIGHT_RAIN, g_fogLightSources, g_fogLightSourceCount, g);
    check(lit && g[0] > 1.1f && g[1] > 1.1f && g[2] > 1.1f, "drop on the beam axis lifts from behind the lamp");
    check(g[0] > g[1] && g[1] > g[2], "warm headlight tint carries into the gain");
    float behindLamp = g[0];
    // Eye looking into the beam (oncoming): forward scatter lights the same drop more.
    ParticleLight_Gain(0, 1, 8, 0, 1, 25, PARTICLE_LIGHT_RAIN, g_fogLightSources, g_fogLightSourceCount, g);
    check(g[0] > behindLamp, "looking into the beam forward-scatters more than from behind");
    // Debris is isotropic: the view side does not matter.
    float d1[3], d2[3];
    ParticleLight_Gain(0, 1, 8, 0, 2, -6, PARTICLE_LIGHT_DEBRIS, g_fogLightSources, g_fogLightSourceCount, d1);
    ParticleLight_Gain(0, 1, 8, 0, 1, 25, PARTICLE_LIGHT_DEBRIS, g_fogLightSources, g_fogLightSourceCount, d2);
    check(d1[0] > 1.f && std::fabs(d1[0] - d2[0]) < 1e-5f, "opaque chips scatter evenly");
    // Outside the cone, behind the lamp, past reach: no change.
    check(!ParticleLight_Gain(6, 1, 8, 0, 2, -6, PARTICLE_LIGHT_DUST, g_fogLightSources, g_fogLightSourceCount, g) &&
          g[0] == 1.f && g[1] == 1.f && g[2] == 1.f, "outside the cone stays exactly 1");
    check(!ParticleLight_Gain(0, 1, -5, 0, 2, -6, PARTICLE_LIGHT_DUST, g_fogLightSources, g_fogLightSourceCount, g), "behind the lamp unlit");
    check(!ParticleLight_Gain(0, 1, 31, 0, 2, -6, PARTICLE_LIGHT_DUST, g_fogLightSources, g_fogLightSourceCount, g), "past 30 units unlit");
    // Nearer the lamp and on the axis is brighter (shared cone falloff).
    float nearG[3], farG[3];
    ParticleLight_Gain(0, 1, 4, 0, 2, -6, PARTICLE_LIGHT_DUST, g_fogLightSources, g_fogLightSourceCount, nearG);
    ParticleLight_Gain(0, 1, 20, 0, 2, -6, PARTICLE_LIGHT_DUST, g_fogLightSources, g_fogLightSourceCount, farG);
    check(nearG[0] > farG[0], "reach falloff");
    // NONE material, empty field: no change.
    check(!ParticleLight_Gain(0, 1, 8, 0, 2, -6, PARTICLE_LIGHT_NONE, g_fogLightSources, g_fogLightSourceCount, g), "NONE material ignored");
    check(!ParticleLight_Gain(0, 1, 8, 0, 2, -6, PARTICLE_LIGHT_RAIN, g_fogLightSources, 0, g), "empty field ignored");
    // Red rear lamp: red channel only.
    LightField_Clear();
    addLamp(0, 1, 0, 0, 0, -1, 0.7f, 1.f, 0.f, 0.f);
    ParticleLight_Gain(0, 1, -4, 0, 2, -12, PARTICLE_LIGHT_SPRAY, g_fogLightSources, g_fogLightSourceCount, g);
    check(g[0] > 1.f && g[1] == 1.f && g[2] == 1.f, "red rear lamp tints red only");
    // Many stacked lamps: capped.
    LightField_Clear();
    for (int i = 0; i < LIGHT_FIELD_MAX; ++i) addLamp(0, 1, 0, 0, 0, 1, 1.f, 1.f, 1.f, 1.f);
    ParticleLight_Gain(0, 1, 3, 0, 1, 25, PARTICLE_LIGHT_RAIN, g_fogLightSources, g_fogLightSourceCount, g);
    check(g[0] <= PARTICLE_LIGHT_GAIN_MAX && g[0] > 2.f, "stacked lamps capped");
    // Deterministic: same inputs, same bits (no state, no random numbers).
    float a1[3], a2[3];
    ParticleLight_Gain(0.3f, 1.2f, 7.f, 0, 2, -6, PARTICLE_LIGHT_DUST, g_fogLightSources, g_fogLightSourceCount, a1);
    ParticleLight_Gain(0.3f, 1.2f, 7.f, 0, 2, -6, PARTICLE_LIGHT_DUST, g_fogLightSources, g_fogLightSourceCount, a2);
    check(a1[0] == a2[0] && a1[1] == a2[1] && a1[2] == a2[2], "deterministic");

    // Draw-time hook: disabled, NONE and out of beam leave the bytes alone; in beam lifts and saturates.
    LightField_Clear();
    addLamp(0, 1, 0, 0, 0, 1, 1.f, 1.f, 1.f, 1.f);
    FixVector inBeam = { 0, 0x10000, 8 * 0x10000 }, outBeam = { 8 * 0x10000, 0x10000, 8 * 0x10000 };
    unsigned char r = 100, gg = 90, b = 80;
    check(!ParticleLight_ShadeRGB(false, PARTICLE_LIGHT_DUST, &inBeam, 0, 2, -6, &r, &gg, &b) && r == 100 && gg == 90 && b == 80,
          "flag off: identical bytes");
    check(!ParticleLight_ShadeRGB(true, PARTICLE_LIGHT_NONE, &inBeam, 0, 2, -6, &r, &gg, &b) && r == 100, "NONE: identical bytes");
    check(!ParticleLight_ShadeRGB(true, PARTICLE_LIGHT_DUST, &outBeam, 0, 2, -6, &r, &gg, &b) && r == 100 && gg == 90 && b == 80,
          "outside the beam: identical bytes");
    check(ParticleLight_ShadeRGB(true, PARTICLE_LIGHT_DUST, &inBeam, 0, 2, -6, &r, &gg, &b) && r > 100 && gg > 90 && b > 80,
          "inside the beam: brighter");
    unsigned char sr = 250, sg = 250, sb = 250;
    ParticleLight_ShadeRGB(true, PARTICLE_LIGHT_DUST, &inBeam, 0, 2, -6, &sr, &sg, &sb);
    check(sr == 255 && sg == 255 && sb == 255, "saturates at 255");
    // ARGB variant keeps alpha.
    float lift[3] = { 2.f, 2.f, 2.f };
    check(ParticleLight_ShadeARGB(0x1e969696u, lift) == 0x1effffffu, "streak alpha kept, colour lifted and saturated");
    float one[3] = { 1.f, 1.f, 1.f };
    check(ParticleLight_ShadeARGB(0x1e969696u, one) == 0x1e969696u, "unit gain is identity");

    if (failures) return 1;
    printf("particle_light: ok\n");
    return 0;
}
