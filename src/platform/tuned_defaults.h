#pragma once
// Defaults the owner tuned in the F10 panels (user screenshots, 3 Nov 2026; drone/corner/fog-light set confirmed 18 Nov 2026), used when a setting is
// neither in the ini nor on the command line. Explicit flags and saved settings always win.
// Only keys whose tuned value differs from the old built-in default are listed.
#include <cstring>
#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif
struct TunedDefault { const char *key; int value; };
static const TunedDefault kTunedDefaults[] = {
    {"video.speed_fov", 100}, {"video.dof_blur", 100}, {"video.dof_blur_max_px", 16},
    {"video.motion_blur", 0}, {"video.motion_blur_amount", 60}, {"video.vapor_trails", 1},
    {"video.speed_lines", 0}, {"video.speed_streak", 100}, {"video.tire_debris", 575},
    {"video.dust_plume_amount", 300}, {"video.spray_amount", 300}, {"video.exhaust_smoke_amount", 300},
    {"video.splash_amount", 300}, {"video.backfire_amount", 300}, {"video.sun_glare", 60},
    {"video.fog", 1}, {"video.fog_amount", 20}, {"video.fog_glow", 100}, {"video.fog_clear", 60}, {"video.fog_cull", 1},
    {"video.fog_spatial", 1}, {"video.fog_evolve", 60}, {"video.air_motes", 1},
    {"video.air_motes_amount", 500}, {"video.fog_lights", 200}, {"video.snow_glint", 100},
    {"video.camera_roll", 100}, {"video.drone_distance", 150}, {"video.drone_height", 60},
    {"video.drone_lateral", 70}, {"video.drone_spring", 150}, {"video.drone_speed_drop", 150},
};
// Visual upgrades that are on by default on macOS and Windows (owner, 23 Dec 2026) and on iPhone/iPad (24 Dec 2026: the owner's
// iPad ran smoothly without them). Android stays off until a build is known to work and its frame rate seen; Linux has not been looked at.
// Drawing only, each still has its own option. generic_strips also needs the prepared textures (--textures uprez).
static const TunedDefault kDesktopDefaults[] = {
    {"video.road_crest_rounding", 1}, {"video.bank_rounding", 1}, {"video.smooth_cutouts", 1}, {"video.cockpit_cabin_hull", 1}, {"video.cockpit_full_interior", 1},
    {"video.generic_strips", 1}, {"video.spectator_react", 1}, {"video.particle_light", 1},
    {"video.road_round", 1},   // --roads round; every other --roads turns it off
};
#if defined(_WIN32) || defined(__APPLE__)
constexpr bool kDesktopLook = true;
#else
constexpr bool kDesktopLook = false;
#endif
inline int TunedDefault_Or(const char *key, int fallback, bool desktop = kDesktopLook)
{
    if (desktop)
        for (const TunedDefault &d : kDesktopDefaults)
            if (std::strcmp(d.key, key) == 0) return d.value;
    for (const TunedDefault &d : kTunedDefaults)
        if (std::strcmp(d.key, key) == 0) return d.value;
    return fallback;
}
