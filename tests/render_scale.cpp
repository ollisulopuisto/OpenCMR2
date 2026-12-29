#include "render/render_scale.h"
#include <cstdio>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expr); return 1; } } while (0)

int main() {
    // Clamp range: 50..100, default/invalid out-of-range clamped cleanly.
    CHECK(RenderScale_Clamp(100) == 100);
    CHECK(RenderScale_Clamp(75) == 75);
    CHECK(RenderScale_Clamp(50) == 50);
    CHECK(RenderScale_Clamp(0) == 50);
    CHECK(RenderScale_Clamp(-20) == 50);
    CHECK(RenderScale_Clamp(150) == 100);

    // 100% leaves dimensions untouched.
    CHECK(RenderScale_Dim(2360, 100) == 2360);
    CHECK(RenderScale_Dim(1640, 100) == 1640);

    // iPad Air 2360x1640 at 75% -> 1770x1230 (~44% fewer pixels).
    CHECK(RenderScale_Dim(2360, 75) == 1770);
    CHECK(RenderScale_Dim(1640, 75) == 1230);

    // Rounds to even dimensions and never drops below 2.
    CHECK(RenderScale_Dim(1001, 75) % 2 == 0);
    CHECK(RenderScale_Dim(1, 50) == 2);
    CHECK(RenderScale_Dim(0, 75) == 2);

    // Out-of-range percents clamp internally too.
    CHECK(RenderScale_Dim(2360, 150) == 2360);
    CHECK(RenderScale_Dim(2360, 10) == 1180);

    std::puts("PASS: render_scale");
    return 0;
}
