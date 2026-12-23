// The Options menu and the quit question as the game builds them (game/FrontendMenus.cpp), driven through the
// real menu machine. No window, no game data.
#include "port/types.h"
#include "Input.h"
#include "Menu.h"
#include "FrontendDraw.h"
#include <cstdio>
#include <cstring>

extern void FrontendMenu_BuildOptions();
extern void FrontendMenu_BuildQuitConfirmation();
extern Menu *FrontendMenu_GetWhatsNew();
extern Menu *FrontendMenu_GetQuitTransition();
extern char *FrontendMenu_WhatsNewText();
extern MenuScroller *FrontendScroller_GetMainScroller();
extern Menu *g_pMenu0x00818abc;   // the menu on screen
extern Menu g_menu0x0081f118, g_menu0x0081d6d8, g_menu0x00823df8;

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
