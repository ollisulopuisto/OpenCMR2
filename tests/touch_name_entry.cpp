// Entering a name on a tablet: fingers go in as SDL reports them, through the touch input (Input_TouchEvent, Input_Update)
// and the game's own two name screens. A tap used to press Return on the selected letter wherever it landed: the name
// became AAA and "end" was out of reach. No window, no game data.
#include "port/types.h"
#include "Input.h"
#include "Menu.h"
#include "FrontendDraw.h"
#include "port/input.h"
#include "platform/testing.h"
#include <cstdio>
#include <cstring>
#include <string>

extern void FrontendMenu_BuildProfileNameEntry();
extern void FrontendMenu_BuildProfileRenameEntry();
extern void *RallyData_GetRecord(BYTE player);
extern void *RallyData_GetAssignedCategoryRecord(unsigned int player);
extern MenuScroller *FrontendScroller_GetMainScroller();
extern Menu *g_pMenu0x00818abc, *g_pProfileRenameMenu;
extern Menu g_menu0x00824a38, g_menu0x0081d8b8;

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "touch name entry: line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static int screenW = 1180, screenH = 820, pictureW = 1180, pictureH = 820;   // points and pixels
static Menu *shown, *next;

static void Frames(int n)
{
    while (n-- > 0 && !next) {
        Input_Update();
        unsigned bits = 0;
        const int keys[] = {INPUT_KEY_LEFT, INPUT_KEY_RIGHT, INPUT_KEY_UP, INPUT_KEY_DOWN, INPUT_KEY_RETURN};
        const unsigned menu[] = {MENU_INPUT_LEFT, MENU_INPUT_RIGHT, MENU_INPUT_UP, MENU_INPUT_DOWN, MENU_INPUT_SELECT};
        for (int i = 0; i < 5; i++) if (Input_IsKeyDown(keys[i])) bits |= menu[i];
        next = Menu_Update(shown, bits);
    }
}
static void Finger(float x0, float y0, float x1, float y1)
{
    Input_TouchEvent(0, 7, x0, y0);
    Input_TouchEvent(1, 7, x1, y1);
    Input_TouchEvent(2, 7, x1, y1);
    Frames(4);
}
// A place in the picture, as a fraction of the window: the picture is centred and keeps its shape.
static void Tap(float px, float py)
{
    const float sx = (float)screenW / pictureW, sy = (float)screenH / pictureH, s = sx < sy ? sx : sy;
    const float x = .5f + (px - .5f) * pictureW * s / screenW, y = .5f + (py - .5f) * pictureH * s / screenH;
    Finger(x, y, x, y);
}
static void Letter(char c)
{
    static const char *rows[] = {"abcdefghij", "klmnopqrst", "uvwxyz. <_"};
    for (int r = 0; r < 3; r++)
        if (const char *at = strchr(rows[r], c))
            // where the screens draw it, a little off its middle as a thumb is
            Tap((at - rows[r] + 2) / 14.f + 1 / 28.f + .015f, (r + 4) / 8.f - .03f);
}
static void Open(Menu *menu)
{
    g_pMenu0x00818abc = shown = menu;
    next = nullptr;
    FrontendScroller_GetMainScroller()->pMenu = menu;
    FrontendScroller_GetMainScroller()->current = -1;
    Frames(3);
}
static std::string First() { return (char *)RallyData_GetRecord(0); }
static std::string Second() { return (char *)RallyData_GetAssignedCategoryRecord(0); }

int main()
{
    FrontendMenu_BuildProfileNameEntry();
    FrontendMenu_BuildProfileRenameEntry();
    g_pProfileRenameMenu = &g_menu0x0081d8b8;   // set by whoever opens the first screen
    const int pictures[][2] = {{1180, 820}, {2360, 1640}, {640, 480}, {1920, 1080}};   // full screen, sharp, bars at the sides, above
    for (const auto &p : pictures) {
        Platform_SetTestTabletScreen(screenW, screenH);
        Input_SetTouchPicture(pictureW = p[0], pictureH = p[1], FALSE);

        Open(&g_menu0x00824a38);
        CHECK(First() == "");
        Letter('_');                       // no name yet: stays
        CHECK(next == nullptr && First() == "");
        Tap(.5f, .25f);                    // beside the letters: nothing, not an A
        CHECK(First() == "");
        Letter('o'); CHECK(First() == "o");
        Letter('z'); CHECK(First() == "oz");
        Letter('<'); CHECK(First() == "o");
        Letter('l'); Letter('j'); CHECK(First() == "olj");
        Letter('b'); CHECK(First() == "olj");   // three at most
        Letter('_');
        CHECK(next == &g_menu0x0081d8b8);

        Open(&g_menu0x0081d8b8);
        while (Second() != "") { const size_t before = Second().size(); Letter('<'); CHECK(Second().size() + 1 == before); }
        for (char c : std::string("olli s.")) Letter(c);
        CHECK(Second() == "olli s.");

        // Swiping still moves the selection by one; "end" leaves this screen as well.
        const int column = shown->items[0].max;
        shown->cursor = 0;
        Finger(.6f, .6f, .4f, .6f);
        CHECK(shown->cursor == 0 && shown->items[0].max == (column + 1) % 10 && Second() == "olli s.");
        Letter('_');
        CHECK(next != nullptr && Second() == "olli s.");
    }
    puts("touch name entry: every letter, delete and end answer the finger on them");
    return 0;
}
