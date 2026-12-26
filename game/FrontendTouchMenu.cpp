// PORT: touch controls settings submenu, opened from a literal row at the
// bottom of the main Options menu. Writes the int form of the input.touch_*
// settings (LoadTouchConfig accepts both ints and the original strings) and
// asks the input layer to re-read them. Labels are provisional English
// literals: localization lands with the settled touch design, like the rest
// of the placeholder visuals.
#include "Menu.h"
#include "port/sys.h"
#include "port/input.h"

#include <stdio.h>
#include <string.h>

Menu g_menuTouchControls;

static char s_touchMenuTitle[] = "Touch controls";
static char s_touchMenuRow[] = "Touch controls...";
static char s_modeRow[48];
static char s_handRow[48];
static char s_padsRow[48];
static char s_barRow[48];
static char s_travelRow[48];
static char s_curveRow[48];
static char s_responseRow[48];

extern Menu g_menu0x0081f118; // main Options menu
extern void FrontendMenu_ReturnToParent(Menu *pMenu, int param);
extern void FrontendScroller_UpdateMain(Menu *pMenu);
extern void FrontendMenu_DrawOptions(Menu *pMenu);

static const char *TouchModeText(int v) { return v == 1 ? "buttons" : v == 0 ? "rails" : v == 3 ? "flicks" : "sectors"; }
// Stored as the hand the layout is for: "left" (1) steers with the right thumb and has the pedals on the left.
static const char *TouchHandText(int v) { return v == 1 ? "right" : "left"; }
static const char *TouchPadsText(int v) { return v == 1 ? "on" : v == 2 ? "off" : "auto"; }
static const char *TouchBarText(int v) { return v == 1 ? "hide" : "clamp"; }

static const char *TouchTravelText(int v) { return v == 1 ? "medium" : v == 2 ? "long" : "short"; }
// Straight: half the way is half of lock. The stronger the curve, the gentler the middle and the steeper the end.
static const char *TouchCurveText(int v)
{
    static const char *const names[] = {"straight", "mild", "medium", "strong", "extreme"};
    return v >= 0 && v < 5 ? names[v] : names[2];
}
static const char *TouchResponseText(int v) { return v == 1 ? "eased" : "direct"; }

static void FrontendMenu_RefreshTouchRows(void)
{
    if (Sys_GetOption("input.touch_mode", 2) == 3) {   // the flicks steer by time: no travel and no curve
        static const char *const most[] = {"far", "medium", "small"};
        const int travel = Sys_GetOption("input.touch_travel", 1);
        sprintf(s_travelRow, "Farthest turn: %s", most[travel >= 0 && travel < 3 ? travel : 1]);
        sprintf(s_curveRow, "Steering curve: not with flicks");
    } else {
        sprintf(s_travelRow, "Steering travel: %s", TouchTravelText(Sys_GetOption("input.touch_travel", 1)));
        sprintf(s_curveRow, "Steering curve: %s", TouchCurveText(Sys_GetOption("input.touch_curve", 2)));
    }
    sprintf(s_responseRow, "Steering response: %s", TouchResponseText(Sys_GetOption("input.touch_response", 0)));
    sprintf(s_modeRow, "Pad style: %s", TouchModeText(Sys_GetOption("input.touch_mode", 2)));
    sprintf(s_handRow, "Steering thumb: %s", TouchHandText(Sys_GetOption("input.touch_handed", 1)));
    sprintf(s_padsRow, "Touch controls: %s", TouchPadsText(Sys_GetOption("input.touch_controls", 0)));
    sprintf(s_barRow, "Pads in black bars: %s", TouchBarText(Sys_GetOption("input.touch_bar_policy", 0)));
}

static void FrontendMenu_CycleTouchSetting(Menu *, MenuItem *item, const char *key, int count, int fallback = 0)
{
    int value = (Sys_GetOption(key, fallback) + 1) % count;
    Sys_SetOption(key, value);
    Input_ReloadTouchConfig();
    FrontendMenu_RefreshTouchRows();
    (void)item;
}

void FrontendMenu_CycleTouchMode(Menu *m, MenuItem *item) { FrontendMenu_CycleTouchSetting(m, item, "input.touch_mode", 4, 2); }
void FrontendMenu_CycleTouchTravel(Menu *m, MenuItem *item) { FrontendMenu_CycleTouchSetting(m, item, "input.touch_travel", 3, 1); }
void FrontendMenu_CycleTouchCurve(Menu *m, MenuItem *item)
{
    if (Sys_GetOption("input.touch_mode", 2) != 3)   // the flicks have no curve: nothing changes unseen
        FrontendMenu_CycleTouchSetting(m, item, "input.touch_curve", 5, 2);
}
void FrontendMenu_CycleTouchResponse(Menu *m, MenuItem *item) { FrontendMenu_CycleTouchSetting(m, item, "input.touch_response", 2); }
void FrontendMenu_CycleTouchHand(Menu *m, MenuItem *item) { FrontendMenu_CycleTouchSetting(m, item, "input.touch_handed", 2, 1); }
void FrontendMenu_CycleTouchPads(Menu *m, MenuItem *item) { FrontendMenu_CycleTouchSetting(m, item, "input.touch_controls", 3); }
void FrontendMenu_CycleTouchBar(Menu *m, MenuItem *item) { FrontendMenu_CycleTouchSetting(m, item, "input.touch_bar_policy", 2); }

void FrontendMenu_EnterTouchControls(Menu *, int)
{
    FrontendMenu_RefreshTouchRows();
}

void FrontendMenu_BuildTouchControls(void)
{
    Menu_Init(&g_menuTouchControls, s_touchMenuTitle, 0, 0, &g_menu0x0081f118, NULL, 1, 0, 1);
    // Type 4: a tap runs the action and the page stays. Type 1 goes back to the parent after it.
    Menu_AddItemType4(&g_menuTouchControls, s_modeRow, -1, (MenuItemAction)FrontendMenu_CycleTouchMode, -1);
    Menu_AddItemType4(&g_menuTouchControls, s_travelRow, -1, (MenuItemAction)FrontendMenu_CycleTouchTravel, -1);
    Menu_AddItemType4(&g_menuTouchControls, s_curveRow, -1, (MenuItemAction)FrontendMenu_CycleTouchCurve, -1);
    Menu_AddItemType4(&g_menuTouchControls, s_responseRow, -1, (MenuItemAction)FrontendMenu_CycleTouchResponse, -1);
    Menu_AddItemType4(&g_menuTouchControls, s_handRow, -1, (MenuItemAction)FrontendMenu_CycleTouchHand, -1);
    Menu_AddItemType4(&g_menuTouchControls, s_padsRow, -1, (MenuItemAction)FrontendMenu_CycleTouchPads, -1);
    Menu_AddItemType4(&g_menuTouchControls, s_barRow, -1, (MenuItemAction)FrontendMenu_CycleTouchBar, -1);
    Menu_AddItemType1(&g_menuTouchControls, 0, 0x67, (MenuItemAction)FrontendMenu_ReturnToParent, -1);
    Menu_SetCallbacks(&g_menuTouchControls, (MenuCallback)FrontendMenu_EnterTouchControls, (MenuCallback)FrontendScroller_UpdateMain,
                      (MenuCallback)FrontendMenu_DrawOptions, NULL);   // without a draw callback the page was blank
    Menu_ValidateCursor(&g_menuTouchControls, 0);
    FrontendMenu_RefreshTouchRows();
}

// The Options-menu row: literal text like the What's new row above it.
char *FrontendMenu_TouchControlsText(void)
{
    return s_touchMenuRow;
}
