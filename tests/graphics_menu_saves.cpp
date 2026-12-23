// The advanced graphics menu shows the saved settings, saves what the player changed, and the renderer gets the
// saved settings from the menu and at startup. The real menu and startup code on a settings file of its own.
#include "port/types.h"
#include "Graphics.h"
#include "Menu.h"
#include "platform/testing.h"
#include "port/sys.h"
#include "capture_executor.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

extern void FrontendMenu_BuildAdvancedGraphicsOptions();
extern void FrontendMenu_EnterAdvancedGraphicsOptions(Menu *menu, int param);
extern Menu g_menu0x0081cd78;

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "graphics menu saves: line %d (row 0x%x): %s\n", __LINE__, row, #x); return 1; } } while (0)

static std::string Text(const std::string &path)
{
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

static int Run(const std::string &ini)
{
    static const struct { int row; const char *option; } switches[] = {
        {0x0f, "video.tree_break"}, {0x10, "video.camera_shake"}, {0x11, "video.animated_scenery"}, {0x12, "video.motion_blur"},
        {0x13, "video.bloom"}, {0x14, "video.particles"}, {0x15, "video.shadows"}, {0x16, "video.windscreen_wipers"},
        {0x18, "video.depth_of_field"}, {0x19, "video.god_rays"}, {0x1a, "video.color_grading"}, {0x1b, "video.speed_effects"},
        {0x1c, "video.vapor_trails"},
    };
    int row = 0;
    Capture *capture = Capture::Install();
    static Graphics graphics;
    g_pGraphics = &graphics;
    FrontendMenu_BuildAdvancedGraphicsOptions();
    Menu *menu = &g_menu0x0081cd78;
    CHECK(menu->pfnCallback0 == FrontendMenu_EnterAdvancedGraphicsOptions);
    CHECK(!strcmp(Menu_GetItem(menu, 0x1b)->text, "Speed Effects") && !strcmp(Menu_GetItem(menu, 0x1c)->text, "Air Vortices"));
    MenuItem *ok = &menu->items[menu->itemCount - 1];
    CHECK(ok->type == 1 && ok->action != nullptr);
    CHECK(Sys_SetOption("video.fog", 1) && Sys_SetOption("video.fog_amount", 33) && Sys_SetOption("video.bloom_amount", 80));
    // Neighbouring rows get opposite values, so a row wired to the wrong setting shows.
    for (int phase = 0; phase < 2; phase++) {
        int i = phase;
        for (const auto &s : switches) { row = s.row; CHECK(Sys_SetOption(s.option, i++ & 1)); }
        const std::string before = Text(ini);
        menu->pfnCallback0(menu, 0);
        CHECK(Text(ini) == before);   // looking saves nothing
        i = phase;
        for (const auto &s : switches) { row = s.row; CHECK(Menu_GetItem(menu, row)->max == (i++ & 1)); }
        for (const auto &s : switches) Menu_GetItem(menu, s.row)->max ^= 1;
        ok->action(menu, ok);
        i = phase + 1;
        for (const auto &s : switches) {
            row = s.row;
            CHECK(Sys_GetOption(s.option, -1) == (i & 1));
            const std::string line = std::string(s.option).substr(6) + " = " + std::to_string(i++ & 1);
            const std::string saved = Text(ini);
            CHECK(saved.find("\n" + line) != std::string::npos);
        }
        row = 0;
        // The renderer follows at once, with the amounts of the settings file and not the menu's own.
        CHECK(capture->bloom == Sys_GetOption("video.bloom", -1) && capture->blur == Sys_GetOption("video.depth_of_field", -1));
        CHECK(capture->rays == Sys_GetOption("video.god_rays", -1));
        CHECK(capture->bloomAmount == 80 * 255 / 100 && capture->fog == 1 && capture->fogAmount == 33);
    }
    // Starting the game: what was saved is what is drawn from the first frame.
    for (int on = 0; on < 2; on++) {
        CHECK(Sys_SetOption("video.bloom", on) && Sys_SetOption("video.fog", 1 - on));
        capture->bloom = capture->fog = -1;
        CHECK(CGraphics::CreateSelectedDisplayAndRenderDevice(640, 480, 32));
        CHECK(capture->bloom == on && capture->fog == 1 - on);
    }
    puts("graphics menu saves: rows show and save their settings, renderer follows from the menu and at startup");
    return 0;
}

int main()
{
    const auto dir = std::filesystem::temp_directory_path() /
        ("cmr-graphics-menu-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(dir);
    const std::string user = dir.string() + "/", ini = user + "opencmr2.ini";
    std::ofstream(ini, std::ios::binary) << "[video]\n";
    Platform_SetTestUserDir(user.c_str());
    const int result = Run(ini);
    Platform_SetTestUserDir("");
    std::filesystem::remove_all(dir);
    return result;
}
