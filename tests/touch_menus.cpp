// Tapping menu rows on a tablet: every page of the front end that can be drawn without game data is built and drawn by the
// game's own code, and fingers go in as SDL reports them. No window; letters are blocks of one width.
#include "port/types.h"
#include "Input.h"
#include "Menu.h"
#include "Font.h"
#include "Frontend.h"
#include "FrontendDraw.h"
#include "GameInfo.h"
#include "Graphics.h"
#include "MenuTouch.h"
#include "Sprite.h"
#include "port/input.h"
#include "platform/testing.h"
#include <cstdio>
#include <initializer_list>
#include <cstdlib>
#include <cstring>

extern MenuScroller *FrontendScroller_GetMainScroller();
extern Menu *g_pMenu0x00818abc;
extern Menu *FrontendMenu_GetMain();
extern void FrontendMenu_BuildMain();
extern void InRaceMenu_DrawSliderRows(Menu *);
extern Texture *g_inRaceMenuUpArrowTexture, *g_inRaceMenuDownArrowTexture;

// The pages left out draw a car, a map or a loading picture first, and need the game's files.
#define PAGES(X) \
    X(FrontendMenu_BuildRallyProfile, (void), (), g_menu0x008212d8) \
    X(FrontendMenu_BuildOptions, (void), (), g_menu0x0081f118) \
    X(FrontendMenu_BuildTouchControls, (void), (), g_menuTouchControls) \
    X(FrontendMenu_BuildProfileBestStageTimes, (void), (), g_menu0x00822ef8) \
    X(FrontendMenu_BuildMultiplayerProfile, (void), (), g_menu0x008241b8) \
    X(FrontendMenu_BuildMultiplayerRaceSettings, (void), (), g_menu0x00823858) \
    X(FrontendMenu_BuildArcade, (void), (), g_menu0x008267e0) \
    X(FrontendMenu_BuildArcadeGameType, (char unused), (0), g_menu0x00826600) \
    X(FrontendMenu_BuildProfileActions, (void), (), g_menu0x0081c058) \
    X(FrontendMenu_BuildRallyModes, (void), (), g_menu0x00823a38) \
    X(FrontendMenu_BuildSingleRallyModes, (void), (), g_menu0x0081dc78) \
    X(FrontendMenu_BuildNetworkSessionBrowser, (void), (), g_menu0x00824c18) \
    X(FrontendMenu_BuildNetworkSessionDetails, (void), (), g_menu0x00821c38) \
    X(FrontendMenu_BuildGameOptions, (void), (), g_menu0x0081ef38) \
    X(FrontendMenu_BuildGraphicsOptions, (void), (), g_menu0x008210f8) \
    X(FrontendMenu_BuildRenderDeviceOptions, (void), (), g_menu0x0081de58) \
    X(FrontendMenu_BuildSoundOptions, (void), (), g_menu0x0081fa78) \
    X(FrontendMenu_BuildRecords, (void), (), g_menu0x00823c18) \
    X(FrontendMenu_BuildProfileRecords, (void), (), g_menu0x00820d38) \
    X(FrontendMenu_BuildStageRecords, (void), (), g_menu0x0081c418) \
    X(FrontendMenu_BuildBestStageTimes, (void), (), g_menu0x008223b8) \
    X(FrontendMenu_BuildTransmissionRecords, (void), (), g_menu0x008232b8) \
    X(FrontendMenu_BuildProfileStageRecords, (void), (), g_menu0x008201f8) \
    X(FrontendMenu_BuildProfileTransmissionRecords, (void), (), g_menu0x0081b518) \
    X(FrontendMenu_BuildQuitConfirmation, (void), (), g_menu0x00823df8) \
    X(FrontendMenu_BuildSingleRallyCarClass, (int unused), (0), g_menu0x0081d4f8) \
    X(FrontendMenu_BuildChampionshipCarClass, (int unused), (0), g_menu0x00824498) \
    X(FrontendMenu_BuildTimeTrialCarClass, (int unused), (0), g_menu0x00823fd8) \
    X(FrontendMenu_BuildMultiplayerCarClass, (void), (), g_menu0x0081ed58) \
    X(FrontendMenu_BuildMultiplayerStageSelection, (void), (), g_menu0x008203d8) \
    X(FrontendMenu_BuildProfileDateEntry, (void), (), g_menu0x0081bc98) \
    X(FrontendMenu_BuildNetworkPlayerSetup, (void), (), g_menu0x00824fd8) \
    X(FrontendMenu_BuildNetworkCarSetup, (void), (), g_menu0x0081fc58) \
    X(FrontendMenu_BuildNetworkRallySetup, (void), (), g_menu0x0081b338) \
    X(FrontendMenu_BuildNetworkStageSetup, (void), (), g_menu0x0081e998) \
    X(FrontendMenu_BuildNetworkExtendedStageSetup, (void), (), g_menu0x0081d138) \
    X(FrontendMenu_BuildNetworkLeaderboard, (void), (), g_menu0x0081bab8) \
    X(FrontendMenu_BuildArcadeCarClass, (int unused), (0), g_menu0x00828220) \
    X(FrontendMenu_BuildControls, (void), (), g_menu0x00828c80) \
    X(FrontendMenu_BuildDeviceBindings, (void), (), g_menu0x008288c0) \
    X(FrontendMenu_BuildDeviceCalibration, (void), (), g_menu0x00828aa0) \
    X(FrontendMenu_BuildPadSettings, (void), (), g_menu0x00828e60) \
    X(FrontendMenu_BuildDeviceConfiguration, (void), (), g_menu0x00829140)
#define DECLARE(build, params, args, menu) extern void build params; extern Menu menu;
PAGES(DECLARE)

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "touch menus: %s: line %d: %s\n", page, __LINE__, #x); exit(1); } } while (0)

static const char *page = "";
static Menu *shown, *next;
static Graphics gfx;

static void Frames(int n)
{
    while (n-- > 0 && !next) {
        Input_Update();
        unsigned bits = 0;
        const int keys[] = {INPUT_KEY_LEFT, INPUT_KEY_RIGHT, INPUT_KEY_UP, INPUT_KEY_DOWN, INPUT_KEY_RETURN, INPUT_KEY_ESCAPE};
        const unsigned menu[] = {MENU_INPUT_LEFT, MENU_INPUT_RIGHT, MENU_INPUT_UP, MENU_INPUT_DOWN, MENU_INPUT_SELECT, MENU_INPUT_BACK};
        for (int i = 0; i < 6; i++) if (Input_IsKeyDown(keys[i])) bits |= menu[i];
        next = Menu_Update(shown, bits);
        g_spriteCount1 = 0;
        if (!next) Menu_CallCallback2(shown);
    }
}
static void Tap(int x, int y, int frames)
{
    Input_TouchEvent(0, 7, (x + .5f) / 640, (y + .5f) / 480);
    Input_TouchEvent(2, 7, (x + .5f) / 640, (y + .5f) / 480);
    Frames(frames);
}
static void Open(Menu *menu)
{
    g_pMenu0x00818abc = shown = menu;
    next = nullptr;
    MenuScroller *line = FrontendScroller_GetMainScroller();
    line->pMenu = FrontendMenu_GetMain();
    line->spacing = 32;
    line->offset = 0;
    for (auto &w : line->widths) w = 32;
    if (menu->pfnCallback0) menu->pfnCallback0(menu, 0);
    Frames(2);
}
static bool Usable(const MenuItem &item) { return item.enabled && item.visible; }

static void Setup()
{
    static Texture arrow; arrow.width = arrow.height = 8;
    static char *texts[1024];
    static char names[1024][8];
    for (int i = 0; i < 1024; i++) { snprintf(names[i], 8, "T%d", i); texts[i] = names[i]; }
    static FontHeader header; header.glyphCount = 1; header.lineHeight = 16; header.spaceWidth = 4; header.charSpacing = 1;
    static FontGlyph glyph; glyph.width = 7; glyph.height = 16; glyph.field_0xa[0] = 8;
    static short map[256];
    static FontSlot fonts[4];
    for (auto &f : fonts) { f.loaded = 1; f.pHeader = &header; f.pGlyphs = &glyph; f.pCharMap = map; }
    g_fonts = fonts; g_fontCount = 4;
    g_pGraphics = &gfx; gfx.resX = 640; gfx.resY = 480;
    CFrontend::m_pAr640ATexture = CFrontend::m_pAr640DTexture = &arrow;
    CFrontend::m_textStrings = texts; CFrontend::m_textCount = 1024; CFrontend::m_textFirstId = 0;
    Platform_SetTestTabletScreen(640, 480);
    Input_SetTouchPicture(640, 480, FALSE);
}

// Every row that can be chosen is drawn where a finger finds it, and a tap on its name goes there and nowhere else.
static void EveryRow(const char *name, Menu &menu, bool switchesOff)
{
    page = name;
    Open(&menu);
    int usable = 0;
    for (int i = 0; i < menu.itemCount; i++) {
        if (!Usable(menu.items[i])) continue;
        int x, y;
        CHECK(MenuTouch_FindText(&menu, i, 0, &x, &y));
        const MenuItem keep = menu.items[i];
        menu.items[i].action = nullptr;                  // what it starts is not this test's business
        if (keep.type < 3) menu.items[i].type = 4;
        Tap(x, y, 30);
        // Two pages switch a row off while another one is set so; the game then moves on by itself.
        CHECK(menu.cursor == i || (switchesOff && !Usable(menu.items[i])));
        menu.items[i] = keep;
        next = nullptr;
        usable++;
    }
    CHECK(usable > 0);
}

static Menu list, line, target;
extern void OptionMenu_DrawResultsOptions(int);
extern void OptionMenu_DrawAnimatedScreenRows(short, short, short, short, short, int);
extern Menu *OptionMenu_GetControlSetupMenu();
extern Unk0x0082b2c0 g_optionRecordTransitions[8];
static int chosen = -1;
static void Choose(Menu *menu, MenuItem *) { chosen = menu->cursor; }
static void DrawList(Menu *menu) { FrontendDraw_MenuList(menu, NULL, -1, -1, 0, 1); }
static void DrawLine(Menu *menu) { FrontendDraw_Carousel(menu, 1, NULL); }

static void DrawInOtherSize(Menu *menu)
{
    gfx.resX = 1280; gfx.resY = 960;
    InRaceMenu_DrawSliderRows(menu);
    gfx.resX = 640; gfx.resY = 480;
}

// The service area: its tabs, and under Quit the two answers, drawn by the game's own code.
static void DrawService(Menu *menu)
{
    OptionMenu_DrawResultsOptions(0);
    if (menu->cursor == 2) OptionMenu_DrawAnimatedScreenRows(2, menu->items[2].max, 3, 0xf0, 0xd7, 0);
}

int main()
{
    Setup();
    FrontendMenu_BuildMain();
#define ENTRY(build, params, args, menu) build args; EveryRow(#build, menu, \
        &menu == &g_menu0x00823858 || &menu == &g_menu0x00821c38);
    PAGES(ENTRY)

    // A list: the row under the finger is chosen, once. Row i of four is drawn at 135 + 36 i + 24 (FrontendDraw_MenuList).
    page = "list";
    Menu_Init(&list, NULL, 1, 0, &target, NULL, 1, 0, 1);
    for (int i = 0; i < 4; i++) Menu_AddItemType4(&list, NULL, 20 + i, (MenuItemAction)Choose, -1);
    list.items[2].enabled = 0;
    Menu_SetCallbacks(&list, NULL, NULL, (MenuCallback)DrawList, NULL);
    Open(&list);
    const int top = (8 + 38 + 384) / 2 - 36 * 4 / 2;
    for (int i : {3, 0, 1, 3}) {
        chosen = -1;
        Tap(300, top + 24 + 36 * i, 12);                  // right of the name, on the row
        CHECK(chosen == i && list.cursor == i);
    }
    chosen = -1;
    Tap(140, top + 24 + 36 * 2, 12); CHECK(chosen == -1 && list.cursor == 3);   // switched off
    Tap(560, top + 24, 12); CHECK(chosen == -1 && list.cursor == 3);            // beside the list: nothing
    Tap(140, 460, 12); CHECK(chosen == -1 && list.cursor == 3);
    // Two fingers still go back, and so does a swipe from the left edge.
    Input_TouchEvent(0, 1, .4f, .5f); Input_TouchEvent(0, 2, .6f, .5f); Input_TouchEvent(2, 1, .4f, .5f); Input_TouchEvent(2, 2, .6f, .5f);
    Frames(4); CHECK(next == &target);
    Open(&list);
    Input_TouchEvent(0, 1, .01f, .5f); Input_TouchEvent(1, 1, .3f, .5f); Input_TouchEvent(2, 1, .3f, .5f);
    Frames(4); CHECK(next == &target);

    // The line at the bottom: a name in it is chosen, the picture above stands for the one shown.
    page = "line";
    Menu_Init(&line, NULL, 1, 0, &target, NULL, 1, 0, 0);
    for (int i = 0; i < 5; i++) Menu_AddItemType4(&line, NULL, 20 + i, (MenuItemAction)Choose, -1);
    Menu_SetCallbacks(&line, NULL, NULL, (MenuCallback)DrawLine, NULL);
    Open(&line);
    chosen = -1; Tap(105, 416, 12); CHECK(chosen == 0);
    chosen = -1; Tap(105 + 2 * 64, 416, 12); CHECK(chosen == 2);
    chosen = -1; Tap(320, 200, 12); CHECK(chosen == 2);
    // The same with all but one switched off, as the stages of a rally not driven yet.
    for (int i = 5; i < 12; i++) Menu_AddItemType4(&line, NULL, 20 + i, (MenuItemAction)Choose, -1);   // too many to go round
    for (int i = 0; i < 12; i++) line.items[i].enabled = i == 2;
    Open(&line);
    chosen = -1; Tap(320, 200, 12); CHECK(chosen == 2);

    // Choices side by side, on a page of the game: the word under the finger, and on the name the next one.
    page = "words";
    Menu &options = g_menu0x0081ef38;
    Open(&options);
    for (int i = 0; i < options.itemCount; i++) {
        if (options.items[i].type != 3) continue;
        const int count = options.items[i].min;
        for (int k = 2 * count - 1; k >= 0; k--) {
            int x, y;
            CHECK(MenuTouch_FindText(&options, i, k % count + 1, &x, &y));
            Tap(x, y, 30);
            CHECK(options.cursor == i && options.items[i].max == k % count);
        }
        for (int k = 1; k <= count; k++) {
            int x, y;
            CHECK(MenuTouch_FindText(&options, i, 0, &x, &y));
            Tap(x, y, 30);
            CHECK(options.items[i].max == k % count);
        }
    }

    // A number in the text: left half less, right half more, and neither goes round.
    page = "number";
    Menu &sound = g_menu0x0081fa78;
    Open(&sound);
    int nx, ny;
    CHECK(MenuTouch_FindText(&sound, 1, 0, &nx, &ny) && sound.items[1].min == 11);
    sound.items[1].max = 9;
    Tap(nx + 15, ny, 30); CHECK(sound.cursor == 1 && sound.items[1].max == 10);
    Tap(nx + 15, ny, 30); CHECK(sound.items[1].max == 10);
    Tap(nx - 15, ny, 30); CHECK(sound.items[1].max == 9);
    Tap(300, ny, 30); CHECK(sound.items[1].max == 10);

    // A bar, as the volumes in the pause menu have: straight to where the finger is.
    page = "bar";
    static Menu bar;
    Menu_Init(&bar, NULL, 1, 0, &target, NULL, 1, 0, 1);
    Menu_AddItemType4(&bar, NULL, 20, NULL, -1);
    Menu_AddItemType3(&bar, NULL, 21, 11, 5, 0, 0, NULL, 0);
    Menu_SetCallbacks(&bar, NULL, NULL, (MenuCallback)InRaceMenu_DrawSliderRows, NULL);
    g_inRaceMenuUpArrowTexture = g_inRaceMenuDownArrowTexture = CFrontend::m_pAr640ATexture;
    Open(&bar);
    // Row 1 is at 170 + 42, its bar 5 behind the longest name (16 wide at 134), a step 10 wide, the handle 23.
    for (int value : {0, 10, 3, 7}) {
        Tap(155 + 13 + 10 * value + 3, 212, 30);
        CHECK(bar.cursor == 1 && bar.items[1].max == value);
    }
    // The menus over a race are laid out in a size of their own, there only while they are drawn.
    page = "overlay";
    Menu_SetCallbacks(&bar, NULL, NULL, (MenuCallback)DrawInOtherSize, NULL);
    Open(&bar);
    chosen = -1; bar.items[0].action = (MenuItemAction)Choose; bar.cursor = 1;
    Tap(140, 170, 30); CHECK(chosen == 0);

    // Tabs: one with a list is only opened, a row of its list chosen by one tap and done by the next; one without is done.
    page = "service";
    Menu &service = *OptionMenu_GetControlSetupMenu();
    Menu_Init(&service, NULL, -1, 0, &service, NULL, 1, 0, 0);
    Menu_AddItemType3(&service, NULL, 20, 7, 0, 1, 0, (MenuItemAction)Choose, 1);
    Menu_AddItemType3(&service, NULL, 21, 1, 0, 0, 0, (MenuItemAction)Choose, 3);
    Menu_AddItemType3(&service, NULL, 22, 2, 1, 1, 0, (MenuItemAction)Choose, 5);
    Menu_SetCallbacks(&service, NULL, NULL, (MenuCallback)DrawService, NULL);
    for (int i = 0; i < 8; i++) g_optionRecordTransitions[i].field_0xc = 2;   // the texts have faded in
    Open(&service);
    int tx, ty, rx, ry;
    chosen = -1;
    CHECK(MenuTouch_FindText(&service, 2, 0, &tx, &ty) && ty == 0x2c);
    Tap(tx, ty, 30); CHECK(service.cursor == 2 && chosen == -1 && service.items[2].max == 1);
    Tap(0xf0 + 30, 0xd7 + 0x18 / 2, 30); CHECK(service.items[2].max == 0 && chosen == -1);            // the first answer
    Tap(0xf0 + 30, 0xd7 + 0x18 / 2 + 0x18, 30); CHECK(service.items[2].max == 1 && chosen == -1);     // the second
    Tap(0xf0 + 30, 0xd7 + 0x18 / 2 + 0x18, 30); CHECK(service.items[2].max == 1 && chosen == 2);      // and again: done
    chosen = -1;
    CHECK(MenuTouch_FindText(&service, 1, 0, &rx, &ry));
    Tap(rx, ry, 30); CHECK(chosen == 1);
    // A page that takes no presses while it moves: the tap waits for it.
    chosen = -1;
    Menu_SetFlags(&service, 0, 0, 0, 0);
    Tap(tx, ty, 40); CHECK(service.cursor == 1);
    Menu_SetFlags(&service, 1, 1, 1, 1);
    Frames(10); CHECK(service.cursor == 2 && chosen == -1);

    puts("touch menus: every row answers the finger on it");
    return 0;
}
