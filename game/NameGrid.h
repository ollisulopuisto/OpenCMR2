#ifndef OPENCMR2_NAME_GRID_H
#define OPENCMR2_NAME_GRID_H
// The letters of the two name screens: three rows of ten, as FrontendMenu_DrawProfileNameEntry and
// FrontendMenu_DrawProfileRenameEntry draw them. Letter (row, column) is centred at ((column + 2.5) / 14, (row + 4) / 8) of
// the picture; its cell reaches halfway to its neighbours. x and y are fractions of the picture.
inline bool NameGrid_CellAt(float x, float y, int *row, int *column)
{
    const float c = x * 14.0f - 2.0f, r = y * 8.0f - 3.5f;
    if (!(c >= 0.0f && c < 10.0f && r >= 0.0f && r < 3.0f)) return false;
    *row = (int)r;
    *column = (int)c;
    return true;
}
#endif
