// The Options menu and the quit question as the game builds them (game/FrontendMenus.cpp), driven through the
// real menu machine. No window, no game data.
#include "port/types.h"
#include "Input.h"
#include "Menu.h"
#include "FrontendDraw.h"
#include "platform/testing.h"
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <cstring>
#include "port/sys.h"

extern void FrontendMenu_BuildOptions();
extern void FrontendMenu_BuildQuitConfirmation();
extern Menu *FrontendMenu_GetWhatsNew();
extern Menu *FrontendMenu_GetQuitTransition();
extern char *FrontendMenu_WhatsNewText();
extern MenuScroller *FrontendScroller_GetMainScroller();
extern Menu *g_pMenu0x00818abc;   // the menu on screen
extern Menu g_menu0x0081f118, g_menu0x0081d6d8, g_menu0x00823df8, g_menuTouchControls;

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "frontend real menus: line %d: %s\n", __LINE__, #x); return 1; } } while (0)

// What opening the menu does in the game: it is the active one, and its cursor bar follows it.
static void Open(Menu *menu)
{
    g_pMenu0x00818abc = menu;
    FrontendScroller_GetMainScroller()->pMenu = menu;
    FrontendScroller_GetMainScroller()->current = -1;
}

int main()
{
    // The rows save what they change: into a folder of the test's own.
    const std::filesystem::path own = std::filesystem::temp_directory_path() / ("cmr-menus-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(own);
    struct Remove { std::filesystem::path dir; ~Remove() { std::error_code e; std::filesystem::remove_all(dir, e); } } remove{own};
    const std::string user = own.string() + "/";
    std::ofstream(user + "opencmr2.ini") << "[input]\n";
    Platform_SetTestUserDir(user.c_str());
    // Options > What's new opens the changelog. As a type 1 row its select went back to the parent instead,
    // so the screen never opened and Options closed.
    FrontendMenu_BuildOptions();
    Menu *options = &g_menu0x0081f118;
    int row = -1, rows = 0;
    for (int i = 0; i < options->itemCount; i++)
        if (options->items[i].text && !strcmp(options->items[i].text, FrontendMenu_WhatsNewText())) { row = i; rows++; }
    CHECK(rows == 1);
    CHECK(options->items[row].enabled && options->items[row].visible);
    Open(options);
    options->cursor = (char)row;
    Menu *screen = Menu_Update(options, MENU_INPUT_SELECT);
    CHECK(screen == FrontendMenu_GetWhatsNew());
    CHECK(Menu_Update(screen, 0) == nullptr);
    CHECK(Menu_Update(screen, MENU_INPUT_BACK) == options);

    // Every page a row of Options opens can be drawn. Touch controls had no draw callback: a blank screen on the iPad.
    for (int i = 0; i < options->itemCount; i++) {
        const Menu *page = options->items[i].type == 2 ? options->items[i].pSubMenu : nullptr;
        if (page && page->itemCount > 0) CHECK(page->pfnCallback2 != nullptr);
    }
    // Its rows change a setting and stay on the page; only Back leaves it. All four pad styles can be reached.
    Menu *touch = &g_menuTouchControls;
    CHECK(touch->itemCount == 8);
    Open(touch);
    Menu_Update(touch, 0);
    const char *styles[] = {"sectors", "flicks", "rails", "buttons", "sectors"};
    for (const char *style : styles) {
        CHECK(strstr(touch->items[0].text, style) != nullptr);
        touch->cursor = 0;
        CHECK(Menu_Update(touch, MENU_INPUT_SELECT) == nullptr);
    }
    // Flicks steer by time: their own row for how far, and a curve row that says it does nothing and does nothing.
    const auto tap = [&](int row) { touch->cursor = (char)row; CHECK(Menu_Update(touch, MENU_INPUT_SELECT) == nullptr); };
    CHECK(strcmp(touch->items[1].text, "Farthest turn: medium") == 0);
    tap(1);
    CHECK(strcmp(touch->items[1].text, "Farthest turn: small") == 0 && Sys_GetOption("input.touch_travel", 1) == 2);
    tap(1); tap(1);
    tap(2);
    CHECK(strcmp(touch->items[2].text, "Steering curve: not with flicks") == 0 && Sys_GetOption("input.touch_curve", 2) == 2);
    tap(0); tap(0); tap(0);
    CHECK(strstr(touch->items[0].text, "sectors") != nullptr);
    for (int i = 1; i < 7; i++) {
        char before[64];
        snprintf(before, sizeof before, "%s", touch->items[i].text);
        touch->cursor = (char)i;
        CHECK(Menu_Update(touch, MENU_INPUT_SELECT) == nullptr);
        CHECK(strcmp(before, touch->items[i].text) != 0);
    }
    tap(0);   // flicks again
    touch->cursor = 7;
    CHECK(Menu_Update(touch, MENU_INPUT_SELECT) == options);
    CHECK(Menu_Update(touch, MENU_INPUT_BACK) == options);
    std::ifstream file(own / "opencmr2.ini");
    const std::string saved((std::istreambuf_iterator<char>(file)), {});
    CHECK(saved.find("touch_mode = 3") != std::string::npos && saved.find("touch_curve = 3") != std::string::npos);   // and remembered

    // "Quit?": starts on No, and every arrow reaches the other answer.
    FrontendMenu_BuildQuitConfirmation();
    Menu *quit = &g_menu0x00823df8;
    Open(quit);
    Menu_Update(quit, 0);   // the first update runs what entering the menu does
    CHECK(quit->cursor == 1);
    const unsigned int prev[] = {MENU_INPUT_UP, MENU_INPUT_LEFT}, next[] = {MENU_INPUT_DOWN, MENU_INPUT_RIGHT};
    for (int i = 0; i < 2; i++) {
        CHECK(Menu_Update(quit, prev[i]) == nullptr);
        CHECK(quit->cursor == 0);
        CHECK(Menu_Update(quit, next[i]) == nullptr);
        CHECK(quit->cursor == 1);
    }
    // No goes back to the main menu, Yes leaves the game.
    CHECK(Menu_Update(quit, MENU_INPUT_SELECT) == &g_menu0x0081d6d8);
    Menu_Update(quit, 0);
    CHECK(quit->cursor == 1);
    CHECK(Menu_Update(quit, MENU_INPUT_UP) == nullptr);
    CHECK(Menu_Update(quit, MENU_INPUT_SELECT) == FrontendMenu_GetQuitTransition());
    puts("frontend real menus: What's new opens, quit question answers every arrow");
    return 0;
}
