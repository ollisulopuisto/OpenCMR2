#ifndef OPENCMR2_MENU_TOUCH_H
#define OPENCMR2_MENU_TOUCH_H
// PORT: tapping menu rows on a tablet. While a menu is drawn, its rows and the texts on them are noted; a tap is then turned
// into the same presses that swiping to the row would give, one per frame, so every page's own code runs as it always did.
//   a plain row: go there and select it
//   a row of choices ("Off  On"): go there and to the word under the finger; on its name, to the next choice
//   a row with a bar: go there and set it where the finger is
//   a row with one value beside its name: right of the value's middle more, left of it less
//   a row whose name and value are one text: the next value, after the last the first
//   the same with more than five values ("Music Volume 70"): its left half less, its right half more
struct Menu;

void MenuTouch_BeginDraw(Menu *pMenu);
void MenuTouch_EndDraw(void);
// The next texts belong to this item, until the next row. Rows of another menu than the one being drawn are left out.
void MenuTouch_Row(Menu *pMenu, int item);
// An item drawn as a tab, with its values as a list below: the tab shows the list, a row of it is chosen, and a tap on the
// one chosen already does what the item does.
void MenuTouch_Tab(Menu *pMenu, int item);
void MenuTouch_Choice(Menu *pMenu, int item, int value);
void MenuTouch_Text(int left, int y, int width);   // from Font_DrawText
void MenuTouch_Bar(int from, int to);              // the row's bar: where its handle is centred at the lowest and highest value
// The frame's menu input with a tap's presses in it. Presses made by the player win and end a tap.
unsigned int MenuTouch_Input(Menu *pMenu, unsigned int input);
void MenuTouch_Cancel(void);
// For tests: the middle of text number `text` on an item's row as last drawn, in game pixels.
bool MenuTouch_FindText(const Menu *pMenu, int item, int text, int *x, int *y);
#endif
