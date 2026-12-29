#ifndef OPENCMR2_RENDER_SCALE_H
#define OPENCMR2_RENDER_SCALE_H

// Internal render resolution scale percentage (50..100).
// Rounds each scaled dimension to an even pixel count >= 2 for clean GPU/scaler alignment.
inline int RenderScale_Clamp(int percent)
{
    if (percent < 50)
        return 50;
    if (percent > 100)
        return 100;
    return percent;
}

inline int RenderScale_Dim(int size, int percent)
{
    const int clamped = RenderScale_Clamp(percent);
    if (size <= 0)
        return 2;
    if (clamped == 100)
        return size;
    const int scaled = ((size * clamped + 50) / 100) & ~1;
    return scaled < 2 ? 2 : scaled;
}

#endif
