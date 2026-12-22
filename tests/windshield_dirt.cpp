// Windshield dirt map maths (game/WindshieldDirt.h): spatter locality and
// glass masking, wetness ramp, dry vs wet wipe behaviour, decay,
// determinism. Pure CPU, no renderer.
#include "WindshieldDirt.h"
#include "WindshieldGlassFrame.h"
#include <cstdio>
#include <cstring>
#include <cmath>

static int fails = 0;
#define CHECK(c) do{ if(!(c)){ std::printf("FAIL %d: %s\n", __LINE__, #c); ++fails; } }while(0)

int main()
{
    // Spatter: dirt lands only inside the glass mask, localised.
    WindshieldMap m;
    Windshield_Reset(&m, 42);
    Windshield_AddSpatter(&m, 24, 200, 0.5f);
    CHECK(Windshield_TotalDirt(&m) > 0);
    for (int y = 0; y < WINDSHIELD_MAP_H; y++)
        for (int x = 0; x < WINDSHIELD_MAP_W; x++) {
            float u = (x + 0.5f) / WINDSHIELD_MAP_W, v = (y + 0.5f) / WINDSHIELD_MAP_H;
            if (!Windshield_InsideGlass(u, v))
                CHECK(m.dirt[y * WINDSHIELD_MAP_W + x] == 0);
        }
    // Determinism: same seed, same map.
    WindshieldMap m2;
    Windshield_Reset(&m2, 42);
    Windshield_AddSpatter(&m2, 24, 200, 0.5f);
    CHECK(memcmp(m.dirt, m2.dirt, sizeof m.dirt) == 0);

    // Wetness: ramps up fast, down slow, clamps.
    WindshieldMap w;
    Windshield_Reset(&w, 7);
    for (int i = 0; i < 60; i++) Windshield_UpdateWetness(&w, 255);
    CHECK(w.wet == 255);
    for (int i = 0; i < 60; i++) Windshield_UpdateWetness(&w, 0);
    CHECK(w.wet < 255 && w.wet > 0);   // slow drying

    // Dry wipe: the arc clears almost fully, faint residue, no smear deposit.
    WindshieldMap d;
    Windshield_Reset(&d, 9);
    for (int i = 0; i < WINDSHIELD_MAP_W * WINDSHIELD_MAP_H; i++)
        d.dirt[i] = Windshield_InsideGlass((i % WINDSHIELD_MAP_W + 0.5f) / WINDSHIELD_MAP_W,
                                           (i / WINDSHIELD_MAP_W + 0.5f) / WINDSHIELD_MAP_H) ? 200 : 0;
    d.wet = 0;
    int cx = (int)(0.216f * WINDSHIELD_MAP_W), cy = (int)(0.536f * WINDSHIELD_MAP_H);   // on the blade at angle -0.25
    int before = d.dirt[cy * WINDSHIELD_MAP_W + cx];
    int removed = Windshield_Wipe(&d, 0.34f, 1.02f, 0.72f, -0.25f, 0.05f, 1);
    CHECK(before == 200 && removed > 0);
    CHECK(d.dirt[cy * WINDSHIELD_MAP_W + cx] <= 200 / 8 + 1);   // residue <= 12.5%
    // Off-arc cells untouched.
    CHECK(d.dirt[8] == 0 || Windshield_InsideGlass(0.5f, 0.1f));

    // Wet wipe: less removed, and a streak appears at the band rim.
    WindshieldMap s;
    Windshield_Reset(&s, 9);
    for (int i = 0; i < WINDSHIELD_MAP_W * WINDSHIELD_MAP_H; i++)
        s.dirt[i] = Windshield_InsideGlass((i % WINDSHIELD_MAP_W + 0.5f) / WINDSHIELD_MAP_W,
                                           (i / WINDSHIELD_MAP_W + 0.5f) / WINDSHIELD_MAP_H) ? 200 : 0;
    s.wet = 255;
    int removedWet = Windshield_Wipe(&s, 0.34f, 1.02f, 0.72f, -0.25f, 0.05f, 1);
    CHECK(removedWet < removed);   // wet glass keeps more dirt behind
    CHECK(s.dirt[cy * WINDSHIELD_MAP_W + cx] <= 200 / 8 + 1);


    // Glass-local frame: built from the glass vertices, u across Z, v down the
    // glass (top = 0), aspect from the raked surface height over the width.
    {
        // A raked windscreen: 1.2 wide (Z), 0.4 tall (Y), 0.3 deep (X).
        const float quad[12] = { 0.f, 1.0f, -0.6f,   0.f, 1.0f, 0.6f,
                                 0.3f, 0.6f, 0.6f,   0.3f, 0.6f, -0.6f };
        WsGlassFrame f = WsGlassFrame_FromVertices(quad, 4);
        CHECK(f.valid == 1);
        CHECK(std::fabs(f.widthUnits - 1.2f) < 1e-5f);
        CHECK(std::fabs(f.heightUnits - 0.5f) < 1e-5f);   // sqrt(0.4^2 + 0.3^2)
        CHECK(std::fabs(f.aspect - 0.5f / 1.2f) < 1e-5f);
        float u, v;
        WsGlassFrame_UV(&f, 1.0f, -0.6f, &u, &v);   // top edge, one side
        CHECK(std::fabs(u) < 1e-5f && std::fabs(v) < 1e-5f);
        WsGlassFrame_UV(&f, 0.6f, 0.6f, &u, &v);    // bottom edge, other side
        CHECK(std::fabs(u - 1.0f) < 1e-5f && std::fabs(v - 1.0f) < 1e-5f);
        // Every glass vertex maps inside [0,1]^2: dirt never leaves the pane.
        for (int i = 0; i < 4; i++) {
            WsGlassFrame_UV(&f, quad[i * 3 + 1], quad[i * 3 + 2], &u, &v);
            CHECK(u >= -1e-5f && u <= 1.00001f && v >= -1e-5f && v <= 1.00001f);
        }
        // Degenerate glass (no lateral or vertical extent) is rejected.
        const float flat[9] = { 0.f, 1.f, 0.f,  0.f, 1.f, 0.f,  0.f, 1.f, 0.f };
        CHECK(WsGlassFrame_FromVertices(flat, 3).valid == 0);
        CHECK(WsGlassFrame_FromVertices(nullptr, 0).valid == 0);
    }

    // Mask: only the thin rim of the glass bounds is excluded.
    CHECK(Windshield_InsideGlass(0.5f, 0.5f));
    CHECK(Windshield_InsideGlass(0.05f, 0.05f));
    CHECK(!Windshield_InsideGlass(0.0f, 0.5f));
    CHECK(!Windshield_InsideGlass(0.5f, 1.0f));

    // Wiper reach: the blade reaches every glass cell. Regression for the
    // upper-frame blobs the wipers never cleared (the old radius was 0.72 of
    // the glass HEIGHT vertically, ending at v ~ 0.3).
    {
        const float aspect = 0.42f, pivotV = 1.04f;
        for (int b = 0; b < 2; b++) {
            float pivotU = b == 0 ? 0.34f : 0.66f;
            float reach = Windshield_BladeReach(aspect, pivotU, pivotV);
            for (int c = 0; c < 4; c++) {
                float du = (c & 1 ? 1.0f : 0.0f) - pivotU;
                float dv = ((c & 2 ? 1.0f : 0.0f) - pivotV) * aspect;
                CHECK(std::sqrt(du * du + dv * dv) <= reach + 1e-5f);
            }
        }
        // One wide sweep over the full blade range clears the top row on the
        // blade's own side (the old geometry never reached it).
        WindshieldMap a;
        Windshield_Reset(&a, 11);
        for (int i = 0; i < WINDSHIELD_MAP_W * WINDSHIELD_MAP_H; i++) a.dirt[i] = 200;
        a.wet = 0;
        float reach = Windshield_BladeReach(aspect, 0.34f, pivotV);
        int top = 2, col = (int)(0.20f * WINDSHIELD_MAP_W);   // upper frame, left of the left pivot
        CHECK(a.dirt[top * WINDSHIELD_MAP_W + col] == 200);
        Windshield_WipeSector(&a, aspect, 0.34f, pivotV, reach, -1.15f, 0.0f, 0.05f, 1);
        CHECK(a.dirt[top * WINDSHIELD_MAP_W + col] <= 200 / 8 + 1);
        // The old geometry (aspect 1, radius 0.72, pivot 1.02) misses that cell.
        WindshieldMap o;
        Windshield_Reset(&o, 11);
        for (int i = 0; i < WINDSHIELD_MAP_W * WINDSHIELD_MAP_H; i++) o.dirt[i] = 200;
        Windshield_WipeSector(&o, 1.0f, 0.34f, 1.02f, 0.72f, -1.15f, 0.0f, 0.05f, 1);
        CHECK(o.dirt[top * WINDSHIELD_MAP_W + col] == 200);
    }

    // Sector sweep: a fast blade (big angle step between frames) leaves no
    // uncleared stripe between the previous and the current angle.
    {
        WindshieldMap a;
        Windshield_Reset(&a, 13);
        for (int i = 0; i < WINDSHIELD_MAP_W * WINDSHIELD_MAP_H; i++) a.dirt[i] = 200;
        a.wet = 0;
        const float aspect = 0.42f, pivotV = 1.04f;
        float reach = Windshield_BladeReach(aspect, 0.34f, pivotV);
        Windshield_WipeSector(&a, aspect, 0.34f, pivotV, reach, -0.9f, -0.3f, 0.05f, 1);
        // A cell at angle -0.6 (mid-interval, well beyond halfWidth of either end), mid-radius.
        float r = reach * 0.6f, ang = -0.6f;
        float cu = 0.34f + std::sin(ang) * r, cv = pivotV - std::cos(ang) * r / aspect;
        int cx2 = (int)(cu * WINDSHIELD_MAP_W), cy2 = (int)(cv * WINDSHIELD_MAP_H);
        CHECK(cx2 >= 0 && cx2 < WINDSHIELD_MAP_W && cy2 >= 0 && cy2 < WINDSHIELD_MAP_H);
        CHECK(a.dirt[cy2 * WINDSHIELD_MAP_W + cx2] <= 200 / 8 + 1);
    }

    // Decay: a dirty map slowly cleans on the 64-frame sweep.
    WindshieldMap e;
    Windshield_Reset(&e, 3);
    Windshield_AddSpatter(&e, 24, 100, 0.5f);
    int t0 = Windshield_TotalDirt(&e);
    for (int f = 0; f < 64; f++) Windshield_Decay(&e, f);
    CHECK(Windshield_TotalDirt(&e) < t0);

    // Visibility regression: driving spatters at the real rate (11/s, amount 1)
    // must leave a readable map after ~20 s (old model: ~0% of glass >= 25%).
    WindshieldMap v;
    Windshield_Reset(&v, 5);
    int f = 0;
    for (int step = 0; step < 220; step++) {
        Windshield_AddSpatter(&v, 1, 111, 0.604f);
        for (int k = 0; k < 5; k++) Windshield_Decay(&v, f++ * 1);
    }
    int glass = 0, strong = 0;
    for (int y = 0; y < WINDSHIELD_MAP_H; y++)
        for (int x = 0; x < WINDSHIELD_MAP_W; x++)
            if (Windshield_InsideGlass((x + 0.5f) / WINDSHIELD_MAP_W, (y + 0.5f) / WINDSHIELD_MAP_H)) {
                glass++; if (v.dirt[y * WINDSHIELD_MAP_W + x] >= 64) strong++;
            }
    CHECK(strong * 100 >= glass * 5);

    // Broken-glass overlay suppression: the dirt overlay hides only when the
    // resolved front glass is BROKEN; intact, damaged and feature-off keep it.
    CHECK(Windshield_OverlayVisible(-1) == 1);
    CHECK(Windshield_OverlayVisible(0) == 1);
    CHECK(Windshield_OverlayVisible(1) == 1);
    CHECK(Windshield_OverlayVisible(2) == 0);
    // Cracked-glass fade (video.windshield_dirt_fade_cracked): half alpha on
    // cracked glass only when enabled; broken stays hidden; intact unchanged.
    CHECK(Windshield_DirtAlphaScale(-1, 1) == 255);
    CHECK(Windshield_DirtAlphaScale(0, 1) == 255);
    CHECK(Windshield_DirtAlphaScale(1, 0) == 255);
    CHECK(Windshield_DirtAlphaScale(1, 1) == 128);
    CHECK(Windshield_DirtAlphaScale(2, 1) == 0);
    CHECK(Windshield_DirtAlphaScale(2, 0) == 0);

    // Dry auto wipe hysteresis: idle when clean, start when dirty, park when clean again.
    int cells = WINDSHIELD_MAP_W * WINDSHIELD_MAP_H;
    CHECK(Windshield_DryWipeWantedForTotal(0, 0) == 0);
    CHECK(Windshield_DryWipeWantedForTotal(cells * (kDryWipeStart - 1), 0) == 0);
    CHECK(Windshield_DryWipeWantedForTotal(cells * kDryWipeStart, 0) == 1);
    CHECK(Windshield_DryWipeWantedForTotal(cells * (kDryWipeStop + 1), 1) == 1);
    CHECK(Windshield_DryWipeWantedForTotal(cells * (kDryWipeStop - 1), 1) == 0);

    // ---- real blade geometry (video.windscreen_wiper_geometry) ----
    // Blade from projected wiper vertices: farthest vertex is the tip, the
    // rubber starts at kBladeRubberStart of its length.
    {
        const float aspect = 0.5f;
        float pts[] = { 0.50f, 1.00f,  0.40f, 1.00f,  0.20f, 1.00f };   // pivot, arm, tip (pointing u-)
        WsBladeUV b = Windshield_BladeFromUV(pts, 3, 0.5f, 1.0f, aspect);
        CHECK(b.valid);
        CHECK(std::fabs(b.outer - 0.30f) < 1e-4f);
        CHECK(std::fabs(b.inner - 0.30f * kBladeRubberStart) < 1e-4f);
        CHECK(std::fabs(b.angle + 1.5707963f) < 1e-4f);   // straight toward u-
        float one[] = { 0.5f, 0.4f };
        WsBladeUV u = Windshield_BladeFromUV(one, 1, 0.5f, 1.0f, aspect);
        CHECK(!u.valid);                                    // one vertex is no blade
        float up2[] = { 0.5f, 1.0f, 0.5f, 0.4f };           // 0.6 v above = 0.3 width units at aspect 0.5
        u = Windshield_BladeFromUV(up2, 2, 0.5f, 1.0f, aspect);
        CHECK(u.valid && std::fabs(u.angle) < 1e-4f && std::fabs(u.outer - 0.3f) < 1e-4f);
        CHECK(Windshield_BladeUsable(&b, aspect));
        // Implausible projections fall back: a stub, a pivot far off the glass,
        // a tip pointing away from it.
        WsBladeUV stub = b; stub.outer = 0.02f;
        CHECK(!Windshield_BladeUsable(&stub, aspect));
        WsBladeUV far = b; far.pivotU = 3.0f;
        CHECK(!Windshield_BladeUsable(&far, aspect));
        WsBladeUV down = b; down.angle = 3.14159f; down.pivotV = 1.2f;   // pointing down, below the glass
        CHECK(!Windshield_BladeUsable(&down, aspect));
        // Angle unwrap across the +-pi seam.
        CHECK(std::fabs(Windshield_UnwrapAngle(3.1f, -3.1f) - (6.28318531f - 3.1f)) < 1e-4f);
        CHECK(std::fabs(Windshield_UnwrapAngle(-0.5f, 0.5f) - 0.5f) < 1e-6f);
    }

    // Twin tandem wipers, the layout measured offline on the original Subaru
    // cockpit (default probe car; glass aspect 0.670): pivots at uv
    // (0.833, 1.010) and (0.493, 0.970), both blades parked along the bottom
    // pointing u- (-1.44 / -1.56 rad) and sweeping up past vertical
    // (+0.10 / +0.36 rad), projected length 0.54..0.63 width units. The old
    // normalised-angle approximation (pivots 0.34 / 0.66 sweeping outward from
    // vertical) leaves the glass between its pivots dirty; the real sweep
    // cleans it.
    {
        const float aspect = 0.670f;
        const float piv[2][2] = { { 0.833f, 1.010f }, { 0.493f, 0.970f } };
        const float rest[2] = { -1.44f, -1.56f }, top[2] = { 0.10f, 0.36f };
        const float len[2] = { 0.60f, 0.58f };
        auto bladeAt = [&](int b, float a) {
            float pts[4] = { piv[b][0], piv[b][1],
                             piv[b][0] + std::sin(a) * len[b], piv[b][1] - std::cos(a) * len[b] / aspect };
            return Windshield_BladeFromUV(pts, 2, piv[b][0], piv[b][1], aspect);
        };
        auto fill = [](WindshieldMap *map) {
            Windshield_Reset(map, 21);
            for (int i = 0; i < WINDSHIELD_MAP_W * WINDSHIELD_MAP_H; i++) map->dirt[i] = 200;
            map->wet = 0;
        };
        auto cell = [](const WindshieldMap *map, float u, float v) {
            return (int)map->dirt[(int)(v * WINDSHIELD_MAP_H) * WINDSHIELD_MAP_W + (int)(u * WINDSHIELD_MAP_W)];
        };
        WindshieldMap real;
        fill(&real);
        // Coarse frames (~0.14 rad per step, the fast rain step): the sector
        // between consecutive blades must leave no stripes.
        for (int b = 0; b < 2; b++) {
            WsBladeUV prev = {};
            const int steps = 12;
            for (int k = 0; k <= steps; k++) {   // up stroke then back down
                WsBladeUV cur = bladeAt(b, rest[b] + (top[b] - rest[b]) * k / steps);
                Windshield_WipeBlade(&real, aspect, &prev, &cur, 0.05f);
                prev = cur;
            }
            for (int k = steps; k >= 0; k--) {
                WsBladeUV cur = bladeAt(b, rest[b] + (top[b] - rest[b]) * k / steps);
                Windshield_WipeBlade(&real, aspect, &prev, &cur, 0.05f);
                prev = cur;
            }
        }
        WindshieldMap old;
        fill(&old);
        for (int b = 0; b < 2; b++) {
            float pu = b == 0 ? 0.34f : 0.66f, sign = b == 0 ? -1.0f : 1.0f;
            float reach = Windshield_BladeReach(aspect, pu, 1.04f);
            float a = sign * 1.15f;
            Windshield_WipeSector(&old, aspect, pu, 1.04f, reach, a < 0 ? a : 0.0f, a < 0 ? 0.0f : a, 0.05f, 1);
        }
        // Between the two approximated pivots, mid glass: old misses, real cleans.
        const float mids[3][2] = { { 0.58f, 0.55f }, { 0.50f, 0.40f }, { 0.44f, 0.60f } };
        for (const auto &c : mids) {
            CHECK(cell(&old, c[0], c[1]) == 200);
            CHECK(cell(&real, c[0], c[1]) <= 200 / 8 + 1);
        }
        // Between the two REAL pivots, mid glass: the right blade's sweep covers it.
        CHECK(cell(&real, 0.66f, 0.55f) <= 200 / 8 + 1);
        // The blades really are arcs: right next to the pivot, inside the
        // rubber start, the glass keeps its dirt (as on a real car).
        CHECK(cell(&real, 0.83f, 0.95f) == 200);
        // The upper-left corner is beyond both blades' reach: geometry, not a
        // full-glass wipe.
        CHECK(cell(&real, 0.03f, 0.03f) == 200);
        int glassCells = 0, clean = 0;
        for (int y = 0; y < WINDSHIELD_MAP_H; y++)
            for (int x = 0; x < WINDSHIELD_MAP_W; x++)
                if (Windshield_InsideGlass((x + 0.5f) / WINDSHIELD_MAP_W, (y + 0.5f) / WINDSHIELD_MAP_H)) {
                    glassCells++;
                    if (real.dirt[y * WINDSHIELD_MAP_W + x] <= 200 / 8 + 1) clean++;
                }
        std::printf("tandem real sweep cleans %d%% of the glass\n", clean * 100 / glassCells);
        CHECK(clean * 100 >= glassCells * 45);
    }

    // Single central wiper (one wiper node): one long blade from the middle
    // of the bottom edge sweeping side to side cleans the centre and both
    // sides; nothing needs a second pivot.
    {
        const float aspect = 0.55f, pu = 0.5f, pv = 1.06f, len = 0.62f;
        WindshieldMap s;
        Windshield_Reset(&s, 23);
        for (int i = 0; i < WINDSHIELD_MAP_W * WINDSHIELD_MAP_H; i++) s.dirt[i] = 200;
        s.wet = 0;
        WsBladeUV prev = {};
        for (int k = 0; k <= 16; k++) {
            float a = -1.35f + 2.7f * k / 16;
            float pts[4] = { pu, pv, pu + std::sin(a) * len, pv - std::cos(a) * len / aspect };
            WsBladeUV cur = Windshield_BladeFromUV(pts, 2, pu, pv, aspect);
            CHECK(Windshield_BladeUsable(&cur, aspect));
            Windshield_WipeBlade(&s, aspect, &prev, &cur, 0.05f);
            prev = cur;
        }
        auto at = [&](float u, float v) { return (int)s.dirt[(int)(v * WINDSHIELD_MAP_H) * WINDSHIELD_MAP_W + (int)(u * WINDSHIELD_MAP_W)]; };
        CHECK(at(0.50f, 0.40f) <= 200 / 8 + 1);   // centre
        CHECK(at(0.25f, 0.70f) <= 200 / 8 + 1);   // left
        CHECK(at(0.75f, 0.70f) <= 200 / 8 + 1);   // right
        CHECK(at(0.50f, 0.95f) == 200);           // next to the pivot, inside the rubber start
    }

    // A blade crossing the +-pi seam (pointing down) sweeps the short way,
    // not a full turn the other way round.
    {
        WindshieldMap z;
        Windshield_Reset(&z, 29);
        for (int i = 0; i < WINDSHIELD_MAP_W * WINDSHIELD_MAP_H; i++) z.dirt[i] = 200;
        z.wet = 0;
        WsBladeUV p = {}, c = {};
        p.valid = c.valid = 1;
        p.pivotU = c.pivotU = 0.5f; p.pivotV = c.pivotV = 0.2f;
        p.inner = c.inner = 0.05f; p.outer = c.outer = 0.4f;
        p.angle = 3.0f; c.angle = -3.0f;
        Windshield_WipeBlade(&z, 1.0f, &p, &c, 0.02f);
        CHECK(z.dirt[(int)(0.5f * WINDSHIELD_MAP_H) * WINDSHIELD_MAP_W + (int)(0.5f * WINDSHIELD_MAP_W)] <= 200 / 8 + 1);   // below the pivot
        CHECK(z.dirt[(int)(0.1f * WINDSHIELD_MAP_H) * WINDSHIELD_MAP_W + (int)(0.5f * WINDSHIELD_MAP_W)] == 200);           // above it: untouched
    }

    std::printf(fails ? "FAILED\n" : "windshield dirt ok\n");
    return fails ? 1 : 0;
}
