// The tuned defaults (src/platform/tuned_defaults.h) and the F10 panel row fallbacks must agree,
// and every listed key must be a panel row (so no stray default).
#include "platform/tuned_defaults.h"
#include "TuningPanel.h"
#include <cstdio>
#include <cstring>
#include <initializer_list>
int main()
{
    int fails = 0, count = 0;
    const TuningRow *rows = Tuning_Rows(count);
    for (const TunedDefault &d : kTunedDefaults) {
        bool found = false;
        for (int i = 0; i < count; ++i)
            if (!std::strcmp(rows[i].key, d.key)) { found = true; if (rows[i].fallback != d.value) { std::printf("FAIL %s row %d table %d\n", d.key, rows[i].fallback, d.value); ++fails; } }
        if (!found) { std::printf("FAIL %s not a panel row\n", d.key); ++fails; }
    }
    if (TunedDefault_Or("video.fog_amount", 65) != 20 || TunedDefault_Or("video.fog_cull", 0) != 1 || TunedDefault_Or("video.fog_lights", 100) != 200 || TunedDefault_Or("video.camera_roll", 0) != 100 || TunedDefault_Or("video.drone_distance", 50) != 150 || TunedDefault_Or("video.drone_height", 100) != 60 || TunedDefault_Or("video.drone_lateral", 100) != 70 || TunedDefault_Or("video.drone_spring", 100) != 150 || TunedDefault_Or("video.drone_speed_drop", 100) != 150 || TunedDefault_Or("video.unlisted_key", 7) != 7) { std::puts("FAIL lookup"); ++fails; }
    // The desktop look: on for macOS and Windows, untouched elsewhere; the ordinary table applies to both.
    for (const char *key : {"video.road_crest_rounding", "video.bank_rounding", "video.smooth_cutouts", "video.cockpit_cabin_hull", "video.cockpit_full_interior",
                            "video.generic_strips", "video.spectator_react", "video.particle_light", "video.road_round"})
        if (TunedDefault_Or(key, 0, true) != 1 || TunedDefault_Or(key, 0, false) != 0) { std::printf("FAIL desktop %s\n", key); ++fails; }
    if (TunedDefault_Or("video.fog_amount", 65, true) != 20 || TunedDefault_Or("video.unlisted_key", 7, true) != 7) { std::puts("FAIL desktop lookup"); ++fails; }
#if defined(_WIN32) || defined(__APPLE__)
    if (!kDesktopLook) { std::puts("FAIL desktop platform"); ++fails; }
#elif defined(__linux__)   // Android included
    if (kDesktopLook) { std::puts("FAIL not a desktop-look platform"); ++fails; }
#endif
    if (!fails) std::puts("tuned_defaults ok");
    return fails;
}
