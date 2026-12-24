#include "MenuTouch.h"
#include "Graphics.h"
#include "Input.h"
#include "Menu.h"
#include "port/input.h"
#include <cstdlib>
#include <vector>

namespace {
struct Text { int left, right; };
struct Row { int item, y; std::vector<Text> texts; int barFrom = 0, barTo = 0; bool tab = false; int choice = -1; };
struct Drawn { Menu *menu; std::vector<Row> rows; int width, height; };

std::vector<Drawn> s_drawn;      // the last picture of each menu
Menu *s_drawing = nullptr;
std::vector<Row> s_rows;
bool s_rowOpen = false;

constexpr int kPatience = 90;    // frames a press may be refused: some pages take none while they move

// Where a tap is taking the menu.
Menu *s_menu = nullptr;
int s_item = 0, s_value = -1, s_steps = 0;   // s_value -1: none
int s_was = -1, s_refused = 0;               // the value before the last press, and how often it stayed
bool s_select = false;

// The size the rows were laid out for. The menus over a race have their own while they are drawn.
int s_width = 640, s_height = 480;
int ScaleX(int x) { return s_width * x / 640; }
int ScaleY(int y) { return s_height * y / 480; }
bool HasValue(const MenuItem &item) { return (item.type == 3 || item.type == 6) && item.min > 1; }
bool Usable(const Menu *menu, int i) { return menu->items[i].enabled && menu->items[i].visible; }

const Row *RowAt(const std::vector<Row> &rows, int x, int y)
{
    const Row *best = nullptr;
    int bestY = 0, bestX = 0;
    for (const Row &row : rows) {
        const int dy = std::abs(row.y - y);
        if (dy > ScaleY(24)) continue;             // rows are 36 to 54 apart
        const int left = row.texts.front().left - ScaleX(24), right = row.texts.back().right;
        const int dx = x < left ? left - x : x > right ? x - right : 0;
        if (!best || dy < bestY || (dy == bestY && dx < bestX)) { best = &row; bestY = dy; bestX = dx; }
    }
    // A list's rows are 282 wide however short their texts are.
    if (!best) return nullptr;
    const int left = best->texts.front().left - ScaleX(24);
    int right = (best->texts.back().right > best->barTo ? best->texts.back().right : best->barTo) + ScaleX(24);
    bool alone = true;
    for (const Row &row : rows) alone = alone && (&row == best || row.y != best->y);
    if (alone && right < left + ScaleX(282)) right = left + ScaleX(282);
    return x >= left && x <= right ? best : nullptr;
}

void Start(Menu *menu, const Row &row, int x)
{
    const MenuItem &item = menu->items[row.item];
    s_menu = menu;
    s_item = row.item;
    s_value = -1;
    s_select = true;
    s_steps = 0;
    s_was = -1;
    s_refused = 0;
    if (!HasValue(item)) return;
    const int count = item.min;
    if (row.tab) { s_select = false; return; }     // shows its list; the list's rows do things
    if (row.choice >= 0) {
        if (row.choice != item.max) { s_value = row.choice; s_select = false; }
        return;
    }
    const bool words = (int)row.texts.size() == count + 1, bar = row.barTo > row.barFrom;
    if (row.texts.size() == 1 && !bar && count > 5 && !item.action) {
        s_value = item.max + (x < (row.texts[0].left + row.texts[0].right) / 2 ? -1 : 1);
        if (s_value < 0) s_value = 0;
        if (s_value >= count) s_value = count - 1;
    } else if (x <= row.texts[0].right + ScaleX(4) || (row.texts.size() == 1 && !bar)) {
        if (item.action) return;                   // its name confirms the choice shown
        if (!bar) s_value = (item.max + 1) % count;
    } else if (bar) {
        const int at = (x - row.barFrom) * (count - 1) * 2 / (row.barTo - row.barFrom);
        s_value = x < row.barFrom ? 0 : at / 2 + at % 2;
        if (s_value > count - 1) s_value = count - 1;
    } else if (words) {
        s_value = 0;
        for (int i = 2; i <= count; i++)
            if (x >= (row.texts[i - 1].right + row.texts[i].left) / 2) s_value = i - 1;
        if (s_value == item.max && item.action) { s_value = -1; return; }
    } else {
        const int middle = (row.texts[1].left + row.texts.back().right) / 2;
        s_value = item.max + (x < middle ? -1 : 1);
        if (s_value < 0) s_value = item.flag2 ? count - 1 : 0;
        if (s_value >= count) s_value = item.flag2 ? 0 : count - 1;
    }
    s_select = false;
}
}

void MenuTouch_BeginDraw(Menu *pMenu)
{
    s_drawing = pMenu;
    s_rows.clear();
    s_rowOpen = false;
}

void MenuTouch_Row(Menu *pMenu, int item)
{
    s_rowOpen = pMenu == s_drawing && pMenu && item >= 0 && item < pMenu->itemCount;
    if (!s_rowOpen) return;
    s_rows.push_back(Row{item, 0, {}});
    s_width = (int)g_pGraphics->resX;
    s_height = (int)g_pGraphics->resY;
}

void MenuTouch_Tab(Menu *pMenu, int item)
{
    MenuTouch_Row(pMenu, item);
    if (s_rowOpen) s_rows.back().tab = true;
}

void MenuTouch_Choice(Menu *pMenu, int item, int value)
{
    MenuTouch_Row(pMenu, item);
    if (s_rowOpen) s_rows.back().choice = value;
}

void MenuTouch_Text(int left, int y, int width)
{
    if (!s_rowOpen) return;
    Row &row = s_rows.back();
    if (row.texts.empty()) row.y = y;
    else if (std::abs(row.y - y) > ScaleY(6)) return;   // a second line, or whatever is drawn after the rows
    row.texts.push_back(Text{left, left + width});
}

void MenuTouch_Bar(int from, int to)
{
    if (!s_rowOpen) return;
    s_rows.back().barFrom = from;
    s_rows.back().barTo = to;
}

void MenuTouch_EndDraw(void)
{
    if (!s_drawing) return;
    std::vector<Row> rows;
    for (Row &row : s_rows)
        if (!row.texts.empty() && Usable(s_drawing, row.item)) rows.push_back(std::move(row));
    Drawn *drawn = nullptr;
    for (Drawn &d : s_drawn) if (d.menu == s_drawing) drawn = &d;
    if (!drawn) { s_drawn.push_back(Drawn{s_drawing, {}, 0, 0}); drawn = &s_drawn.back(); }
    drawn->rows.swap(rows);
    drawn->width = s_width;
    drawn->height = s_height;
    s_drawing = nullptr;
    s_rowOpen = false;
}

void MenuTouch_Cancel(void)
{
    float x, y;
    s_menu = nullptr;
    Input_TakeTouchTap(&x, &y);
}

bool MenuTouch_FindText(const Menu *pMenu, int item, int text, int *x, int *y)
{
    for (const Drawn &d : s_drawn)
        if (d.menu == pMenu)
            for (const Row &row : d.rows)
                if (row.item == item && text < (int)row.texts.size()) {
                    *x = (row.texts[text].left + row.texts[text].right) / 2;
                    *y = row.y;
                    return true;
                }
    return false;
}

unsigned int MenuTouch_Input(Menu *pMenu, unsigned int input)
{
    if (!pMenu) return input;
    if (input || s_menu != pMenu) s_menu = nullptr;
    const std::vector<Row> *rows = nullptr;
    for (const Drawn &d : s_drawn)
        if (d.menu == pMenu) { rows = &d.rows; s_width = d.width; s_height = d.height; }
    if (!rows || rows->empty()) return input;          // no rows of its own: a tap anywhere selects, as before
    Input_WantTouchTaps();
    float tx, ty;
    if (Input_TakeTouchTap(&tx, &ty)) {
        const int x = (int)(tx * s_width), y = (int)(ty * s_height);
        s_menu = nullptr;
        if (const Row *row = RowAt(*rows, x, y)) {
            Start(pMenu, *row, x);
        } else {
            // Beside a list nothing happens. A page of pictures with its choices in a line below them: the picture is the
            // choice shown. So it is where there is only one.
            bool line = true;
            for (const Row &r : *rows) line = line && r.y == rows->front().y;
            if (line) return input | MENU_INPUT_SELECT;
        }
    }
    if (!s_menu) return input;
    if (s_item >= pMenu->itemCount || !Usable(pMenu, s_item) || ++s_steps > 600) { s_menu = nullptr; return input; }
    const bool vertical = pMenu->layout == 1;
    if (pMenu->cursor != s_item)
        return pMenu->cursor < s_item ? (vertical ? MENU_INPUT_DOWN : MENU_INPUT_RIGHT)
                                      : (vertical ? MENU_INPUT_UP : MENU_INPUT_LEFT);
    const int value = pMenu->items[s_item].max;
    if (s_value >= 0 && value != s_value) {
        if (value != s_was) s_refused = 0;
        else if (++s_refused > kPatience) { s_menu = nullptr; return input; }
        s_was = value;
        // Past the end only where the row itself goes round.
        const int count = pMenu->items[s_item].min;
        const bool round = pMenu->items[s_item].flag2 && std::abs(value - s_value) == count - 1;
        const bool more = (value < s_value) != round;
        return more ? (vertical ? MENU_INPUT_RIGHT : MENU_INPUT_DOWN) : (vertical ? MENU_INPUT_LEFT : MENU_INPUT_UP);
    }
    s_menu = nullptr;
    return s_select ? input | MENU_INPUT_SELECT : input;
}
