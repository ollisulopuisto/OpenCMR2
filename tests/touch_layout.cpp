// The shared touch controls' settled semantics, off device. Every case
// here is a user-confirmed behavior (2026-11-01, driving circles 2026-12-24); tunable thresholds are
// not tested beyond the configured placeholders.

#include "TouchLayout.h"

#include <cmath>
#include <cstdio>
#include <initializer_list>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)

namespace {

bool Near(float a, float b) { return std::fabs(a - b) < 1e-5f; }

// An 11-inch iPad on its side: 1180 x 820 points, 5.2 to the millimetre.
const float kPadW = 1180.0f, kPadH = 820.0f, kMm = 132.0f / 25.4f;
TouchControls Tablet(const TouchConfig &config = TouchConfig())
{
    TouchControls t(config);
    t.SetScreen(kPadW, kPadH, 0.0f, 0.0f, 1.0f, 1.0f);
    return t;
}

// Thumb positions in millimetres from where it landed: x right, y down.
void Thumb(TouchControls &t, int id, float x, float y, float dx, float dy)
{
    t.PointerMove(id, x + dx * kMm / kPadW, y + dy * kMm / kPadH);
}

int SteeringIsGentleAtFirst()
{
    TouchControls t = Tablet();
    t.PointerDown(1, 0.2f, 0.6f);
    auto at = [&](float mm) { Thumb(t, 1, 0.2f, 0.6f, mm, 0.0f); return t.Input().steer; };
    CHECK(Near(t.Input().steer, 0.0f) && Near(at(0.8f), 0.0f));   // a trembling thumb drives straight
    // Little at first, and every millimetre more than the one before, up to full lock at 17.5 mm: it never goes dead.
    // Halfway is a quarter of lock: at 38 % the car slid in the middle of the range (owner, on an iPad).
    CHECK(at(4) > 0.01f && at(4) < 0.05f && at(10) > 0.2f && at(10) < 0.3f && at(14) > 0.5f);
    for (float mm = 2; mm <= 16; mm += 1) CHECK(at(mm + 1) - at(mm) > at(mm) - at(mm - 1));
    CHECK(at(17) - at(15) > 0.15f && Near(at(18), 1.0f) && Near(at(40), 1.0f));
    float last = 0;
    for (float mm = 1; mm <= 21; mm += 0.5f) { CHECK(at(mm) >= last && at(mm) - last < 0.07f); last = at(mm); }
    CHECK(Near(at(-7), -at(7)) && Near(at(-20.5f), -1.0f));
    CHECK(Near(t.Input().accelerate, 0.0f) && Near(t.Input().brake, 0.0f));
    t.PointerUp(1);
    CHECK(Near(t.Input().steer, 0.0f));
    return 0;
}

int SteeringThumbBrakesDownAndNeverAccelerates()
{
    TouchControls t = Tablet();
    t.PointerDown(1, 0.2f, 0.6f);
    Thumb(t, 1, 0.2f, 0.6f, 20.0f, 4.0f);         // a thumb sweeping sideways sinks a little: no brake
    CHECK(t.Input().steer > 0.9f && Near(t.Input().brake, 0.0f));
    Thumb(t, 1, 0.2f, 0.6f, 20.0f, 9.0f);         // pulled down: brakes and keeps steering
    CHECK(t.Input().steer > 0.9f && t.Input().brake > 0.3f && t.Input().brake < 1.0f);
    Thumb(t, 1, 0.2f, 0.6f, 20.0f, 14.0f);
    CHECK(Near(t.Input().brake, 1.0f));
    Thumb(t, 1, 0.2f, 0.6f, 0.0f, 40.0f);         // slid far down: full until it is back near where it landed
    CHECK(Near(t.Input().brake, 1.0f));
    Thumb(t, 1, 0.2f, 0.6f, 0.0f, 9.0f);
    CHECK(t.Input().brake > 0.0f && t.Input().brake < 0.6f);
    Thumb(t, 1, 0.2f, 0.6f, 0.0f, -20.0f);        // up is nothing here
    CHECK(Near(t.Input().accelerate, 0.0f) && Near(t.Input().brake, 0.0f));
    Thumb(t, 1, 0.2f, 0.6f, 0.0f, -8.0f);         // nor on the way back down
    CHECK(Near(t.Input().brake, 0.0f));
    return 0;
}

int PedalThumbAcceleratesUpAndBrakesDown()
{
    TouchControls t = Tablet();
    t.PointerDown(1, 0.8f, 0.6f);
    CHECK(Near(t.Input().accelerate, 0.0f) && Near(t.Input().brake, 0.0f));
    Thumb(t, 1, 0.8f, 0.6f, 0.0f, -5.0f);
    CHECK(t.Input().accelerate > 0.3f && t.Input().accelerate < 0.7f);
    Thumb(t, 1, 0.8f, 0.6f, 0.0f, -10.0f);
    CHECK(Near(t.Input().accelerate, 1.0f));
    Thumb(t, 1, 0.8f, 0.6f, 0.0f, -40.0f);        // slid far: still full...
    CHECK(Near(t.Input().accelerate, 1.0f));
    Thumb(t, 1, 0.8f, 0.6f, 0.0f, -5.0f);         // ...and half where half always is
    CHECK(t.Input().accelerate < 0.5f);
    Thumb(t, 1, 0.8f, 0.6f, 0.0f, 10.0f);         // below where it landed is the brake
    CHECK(Near(t.Input().accelerate, 0.0f) && Near(t.Input().brake, 1.0f));
    CHECK(Near(t.Input().steer, 0.0f) && !t.Input().handbrake);
    t.PointerUp(1);
    CHECK(Near(t.Input().brake, 0.0f));
    return 0;
}

int PedalThumbPullsTheHandbrakeSideways()
{
    for (float side : {-1.0f, 1.0f}) {
        TouchControls t = Tablet();
        t.PointerDown(1, 0.8f, 0.6f);
        Thumb(t, 1, 0.8f, 0.6f, 3.0f * side, -10.0f); // pushing up a little askew is only throttle
        CHECK(Near(t.Input().accelerate, 1.0f) && !t.Input().handbrake);
        Thumb(t, 1, 0.8f, 0.6f, 8.0f * side, -10.0f); // sideways: handbrake, throttle kept
        CHECK(t.Input().handbrake && Near(t.Input().accelerate, 1.0f));
        Thumb(t, 1, 0.8f, 0.6f, 6.0f * side, -10.0f); // does not flutter at the edge
        CHECK(t.Input().handbrake);
        Thumb(t, 1, 0.8f, 0.6f, 30.0f * side, -10.0f);
        CHECK(t.Input().handbrake);
        Thumb(t, 1, 0.8f, 0.6f, 4.0f * side, -10.0f); // back near the rail lets go
        CHECK(!t.Input().handbrake && Near(t.Input().accelerate, 1.0f));
        Thumb(t, 1, 0.8f, 0.6f, 40.0f * side, -10.0f);
        CHECK(t.Input().handbrake);
        t.PointerUp(1);
        CHECK(!t.Input().handbrake);
        t.PointerDown(1, 0.8f, 0.6f);                  // a new touch starts without it
        CHECK(!t.Input().handbrake);
    }
    return 0;
}

// However far the thumbs slide, the same place on the screen gives the same input until they lift.
int PadsStayWhereTheThumbsLanded()
{
    TouchControls t = Tablet();
    t.PointerDown(1, 0.2f, 0.6f);
    t.PointerDown(2, 0.8f, 0.6f);
    auto place = [&](float x, float y) { Thumb(t, 1, 0.2f, 0.6f, x, y); Thumb(t, 2, 0.8f, 0.6f, x, y); return t.Input(); };
    for (float x : {8.0f, -8.0f}) for (float y : {6.0f, -6.0f}) {
        const TouchInput before = place(x, y);
        place(45 * (x > 0 ? 1 : -1), 45 * (y > 0 ? 1 : -1));
        const TouchInput after = place(x, y);
        CHECK(Near(before.steer, after.steer) && Near(before.brake, after.brake) && Near(before.accelerate, after.accelerate));
        CHECK(before.handbrake == after.handbrake);
        CHECK(Near(t.DrivePad().anchorX, 0.2f) && Near(t.DrivePad().anchorY, 0.6f) && Near(t.PedalPad().anchorX, 0.8f) && Near(t.PedalPad().anchorY, 0.6f));
    }
    const TouchInput middle = place(0, 0);
    CHECK(Near(middle.steer, 0.0f) && Near(middle.brake, 0.0f) && Near(middle.accelerate, 0.0f) && !middle.handbrake);
    t.PointerUp(1);
    t.PointerDown(1, 0.3f, 0.7f);                 // a new touch, a new place
    CHECK(Near(t.DrivePad().anchorX, 0.3f) && Near(t.Input().steer, 0.0f));
    return 0;
}

TouchControls SectorTablet(TouchHand hand = TOUCH_HAND_LEFT)
{
    TouchConfig cfg;
    cfg.mode = TOUCH_MODE_SECTORS;
    cfg.hand = hand;
    return Tablet(cfg);
}

int OneThumbOnlySteers()
{
    for (TouchHand hand : {TOUCH_HAND_LEFT, TOUCH_HAND_RIGHT}) {
        TouchControls t = SectorTablet(hand);
        // The helper is there before the first touch, whole on the screen and above the rev counter.
        CHECK(!t.SteerPad().active && t.SteerPad().anchorY < 0.74f);
        CHECK(t.SteerPad().anchorX * kPadW > 25 * kMm && t.SteerPad().anchorX * kPadW < kPadW - 25 * kMm);
        const float side = hand == TOUCH_HAND_LEFT ? 0.5f : 0.0f;
        for (float x : {0.2f, 0.35f}) for (float y : {0.3f, 0.6f, 0.85f}) {   // wherever it lands
            t.PointerDown(1, side + x, y);
            CHECK(Near(t.Input().steer, 0.0f) && t.SteerPad().active && Near(t.SteerPad().anchorX, side + x));
            Thumb(t, 1, side + x, y, 10, 0);
            const float half = t.Input().steer;
            CHECK(half > 0.2f && half < 0.3f);
            for (float up : {-40.0f, -9.0f, 9.0f, 40.0f}) {                    // up and down mean nothing
                Thumb(t, 1, side + x, y, 10, up);
                const TouchInput in = t.Input();
                CHECK(Near(in.steer, half) && Near(in.brake, 0.0f) && Near(in.accelerate, 0.0f) && !in.handbrake);
                CHECK(Near(t.SteerPad().currentY, y));
            }
            Thumb(t, 1, side + x, y, 20.5f, 0); CHECK(Near(t.Input().steer, 1.0f));
            Thumb(t, 1, side + x, y, -20.5f, 0); CHECK(Near(t.Input().steer, -1.0f));
            for (int k = 0; k < 30; k++) t.RememberPlaces();       // frames with the pads in them
            t.PointerUp(1);
            CHECK(Near(t.Input().steer, 0.0f) && !t.SteerPad().active);
            t.PointerDown(1, side + 0.1f, 0.5f); for (int k = 0; k < 10; k++) t.RememberPlaces(); t.PointerUp(1);   // a tap leaves them there
            CHECK(Near(t.SteerPad().anchorX, side + x) && Near(t.SteerPad().currentX, side + x) && Near(t.SteerPad().anchorY, y)); // and stays there
            TouchControls next = SectorTablet(hand);
            next.KeepPlaces(t);
            CHECK(Near(next.SteerPad().anchorX, side + x) && Near(next.SteerPad().anchorY, y) && !next.SteerPad().active);
        }
    }
    return 0;
}

int GasWithFourSectors()
{
    struct { float x, y; float gas, brake; bool hand; } sides[] = {
        {0, 1, 0, 1, false}, {-1, 0, 1, 1, false}, {0, -1, 0, 0, true}, {1, 0, 1, 0, true}};
    TouchControls t = SectorTablet();
    CHECK(Near(t.Input().accelerate, 0.0f));
    auto is = [&](float gas, float brake, bool hand) {
        const TouchInput in = t.Input();
        return Near(in.accelerate, gas) && Near(in.brake, brake) && in.handbrake == hand && Near(in.steer, 0.0f);
    };
    for (auto &side : sides) {
        t.PointerDown(1, 0.2f, 0.6f);
        CHECK(is(1, 0, false));                                             // thumb down: gas
        Thumb(t, 1, 0.2f, 0.6f, 6 * side.x, 6 * side.y); CHECK(is(1, 0, false));   // a trembling thumb stays there
        for (float mm : {10.0f, 20.0f, 45.0f}) {                             // however far out, and askew
            for (float askew : {-0.7f, 0.0f, 0.7f}) {
                Thumb(t, 1, 0.2f, 0.6f, mm * (side.x + askew * side.y), mm * (side.y + askew * side.x));
                CHECK(is(side.gas, side.brake, side.hand));
            }
        }
        CHECK(Near(t.SectorPad().anchorX, 0.2f) && Near(t.SectorPad().anchorY, 0.6f));
        Thumb(t, 1, 0.2f, 0.6f, 7.5f * side.x, 7.5f * side.y); CHECK(is(side.gas, side.brake, side.hand)); // no flutter at its inner edge
        Thumb(t, 1, 0.2f, 0.6f, 4 * side.x, 4 * side.y); CHECK(is(1, 0, false));
        t.PointerUp(1);
        CHECK(is(0, 0, false));                                             // off the screen: neutral
    }
    // Straight from brake to gas and brake; the border holds on for a few degrees either way.
    auto at = [&](float degrees) { const float a = degrees / 57.29578f; Thumb(t, 1, 0.2f, 0.6f, 15 * std::cos(a), 15 * std::sin(a)); };
    t.PointerDown(1, 0.2f, 0.6f);
    at(90);  CHECK(is(0, 1, false));
    at(140); CHECK(is(0, 1, false));
    at(146); CHECK(is(1, 1, false));
    at(130); CHECK(is(1, 1, false));
    at(120); CHECK(is(0, 1, false));
    // Steering at the same time.
    t.PointerDown(2, 0.8f, 0.6f);
    Thumb(t, 2, 0.8f, 0.6f, -20.5f, 0);
    CHECK(Near(t.Input().steer, -1.0f) && Near(t.Input().brake, 1.0f));
    return 0;
}

int SmallButtons()
{
    TouchConfig cfg;
    CHECK(!cfg.buttons);
    TouchControls::ButtonView b[TouchControls::BUTTON_COUNT];
    CHECK(Tablet().Buttons(b) == 0);
    cfg.buttons = true;
    TouchControls t(cfg);
    t.SetScreen(kPadW, kPadH, 0.0f, 0.1f, 1.0f, 0.9f); // black bars above and below
    CHECK(t.Buttons(b) == 2);
    for (int i = 0; i < 2; i++) // whole buttons on the picture
        CHECK(b[i].y - b[i].radius >= 0.1f && b[i].x * kPadW >= b[i].radius * kPadH);
    t.PointerDown(1, b[0].x, b[0].y);
    CHECK(t.Input().pause && !t.Input().camera);
    CHECK(t.Buttons(b) == 2 && b[0].pressed && !b[1].pressed);
    t.PointerMove(1, 0.5f, 0.5f); // sliding off a button never drives
    CHECK(Near(t.Input().steer, 0.0f) && Near(t.Input().accelerate, 0.0f));
    t.PointerUp(1);
    CHECK(!t.Input().pause);
    t.PointerDown(1, b[1].x, b[1].y);
    CHECK(t.Input().camera);
    t.PointerUp(1);
    // The gears come with the manual gearbox, and only then take touches.
    t.SetGears(true);
    CHECK(t.Buttons(b) == 4);
    float x = b[2].x, y = b[2].y;
    t.PointerDown(1, x, y);
    t.PointerDown(2, b[3].x, b[3].y);
    CHECK(t.Input().gearUp && t.Input().gearDown);
    t.PointerUp(1);
    t.PointerUp(2);
    t.SetGears(false);
    t.PointerDown(1, x, y);
    CHECK(!t.Input().gearUp);
    // Buttons change sides with the hands.
    cfg.hand = TOUCH_HAND_LEFT;
    TouchControls left(cfg);
    left.SetScreen(kPadW, kPadH, 0.0f, 0.0f, 1.0f, 1.0f);
    TouchControls::ButtonView m[TouchControls::BUTTON_COUNT];
    left.Buttons(m);
    CHECK(Near(m[0].x, b[1].x) && Near(m[1].x, b[0].x));
    return 0;
}

int AggregateBrakeSurvivesOneRelease()
{
    // Settled invariant: both thumbs brake at once, the inputs add up,
    // and only the last release ends braking.
    TouchControls t = Tablet();
    t.PointerDown(1, 0.2f, 0.6f);
    Thumb(t, 1, 0.2f, 0.6f, 0.0f, 9.0f);
    t.PointerDown(2, 0.8f, 0.6f);
    Thumb(t, 2, 0.8f, 0.6f, 0.0f, 9.0f);
    CHECK(t.Input().brake > 0.0f);
    t.PointerUp(1);
    CHECK(t.Input().brake > 0.0f);
    t.PointerUp(2);
    CHECK(Near(t.Input().brake, 0.0f));
    return 0;
}

int AllFourInputsCombine()
{
    // Steer and brake with one thumb, throttle and handbrake with the other.
    TouchControls t = Tablet();
    t.PointerDown(1, 0.2f, 0.6f);
    t.PointerDown(2, 0.8f, 0.6f);
    Thumb(t, 1, 0.2f, 0.6f, -21.0f, 14.0f);
    Thumb(t, 2, 0.8f, 0.6f, 9.0f, -10.0f);
    TouchInput in = t.Input();
    CHECK(Near(in.steer, -1.0f) && Near(in.brake, 1.0f) && Near(in.accelerate, 1.0f) && in.handbrake);
    // What the pads show: the arrow in use, and to which side the handbrake is pulled.
    CHECK(Near(t.DrivePad().cross, 1.0f) && Near(t.PedalPad().cross, 1.0f));
    CHECK(Near(t.DrivePad().travel, t.Config().steerFullDeflection));
    Thumb(t, 1, 0.2f, 0.6f, -21.0f, 0.0f);
    Thumb(t, 2, 0.8f, 0.6f, 0.0f, -10.0f);
    CHECK(Near(t.DrivePad().cross, 0.0f) && Near(t.PedalPad().cross, 0.0f));
    Thumb(t, 2, 0.8f, 0.6f, -9.0f, -10.0f);
    CHECK(Near(t.PedalPad().cross, -1.0f));
    return 0;
}

int HandednessMirrors()
{
    TouchConfig cfg;
    cfg.hand = TOUCH_HAND_LEFT;
    TouchControls t = Tablet(cfg);
    t.PointerDown(1, 0.8f, 0.6f);                 // the right thumb steers for a left-handed layout
    Thumb(t, 1, 0.8f, 0.6f, 20.5f, 0.0f);
    CHECK(Near(t.Input().steer, 1.0f));
    t.PointerDown(2, 0.2f, 0.6f);                 // the left one has the pedals
    Thumb(t, 2, 0.2f, 0.6f, 8.0f, -10.0f);
    CHECK(Near(t.Input().accelerate, 1.0f) && t.Input().handbrake);
    return 0;
}

int ClassicModeStaysAvailable()
{
    TouchConfig cfg;
    cfg.mode = TOUCH_MODE_CLASSIC;
    TouchControls t(cfg);
    t.PointerDown(1, 0.25f, 0.8f);            // steering pad
    t.PointerMove(1, 0.30f, 0.8f);
    CHECK(t.Input().steer > 0.0f);
    CHECK(Near(t.Input().accelerate, 0.0f));  // classic pad steers only
    t.PointerDown(2, 0.75f, 0.2f);            // accelerate button
    CHECK(Near(t.Input().accelerate, 1.0f));
    t.PointerDown(3, 0.8f, 0.55f);            // brake button
    CHECK(Near(t.Input().brake, 1.0f));
    t.PointerUp(2);                            // the brake button still holds
    CHECK(Near(t.Input().accelerate, 0.0f) && Near(t.Input().brake, 1.0f));
    t.PointerDown(4, 0.58f, 0.55f);           // handbrake button
    CHECK(t.Input().handbrake);
    return 0;
}

int LeftHandedClassicMirrorsRegions()
{
    TouchConfig cfg;
    cfg.mode = TOUCH_MODE_CLASSIC;
    cfg.hand = TOUCH_HAND_LEFT;
    TouchControls t(cfg);
    t.PointerDown(1, 0.75f, 0.8f);            // mirrored steering pad (right side)
    t.PointerMove(1, 0.70f, 0.8f);
    CHECK(t.Input().steer < 0.0f);
    CHECK(Near(t.Input().accelerate, 0.0f));
    t.PointerDown(2, 0.25f, 0.2f);            // mirrored accelerate button (left side)
    CHECK(Near(t.Input().accelerate, 1.0f));
    t.PointerDown(3, 0.2f, 0.55f);            // mirrored brake button
    CHECK(Near(t.Input().brake, 1.0f));
    t.PointerDown(4, 0.42f, 0.55f);           // mirrored handbrake button
    CHECK(t.Input().handbrake);
    return 0;
}

int ClassicRegionsExposeGeometry()
{
    TouchConfig cfg;
    cfg.mode = TOUCH_MODE_CLASSIC;
    TouchControls t(cfg);
    TouchControls::TouchRegion r[4];
    CHECK(t.ClassicRegions(r) == 4);
    CHECK(r[0].role == 1 && Near(r[0].x0, 0.0f) && Near(r[0].x1, 0.5f)); // steering pad, right-handed
    CHECK(r[1].role == 3 && Near(r[1].x0, 0.5f));                        // accelerate, right side
    CHECK(!r[1].pressed);
    t.PointerDown(7, 0.75f, 0.2f);                                       // hold accelerate
    CHECK(t.ClassicRegions(r) == 4);
    CHECK(r[1].pressed && Near(r[1].pressX, 0.75f) && Near(r[1].pressY, 0.2f));
    t.PointerUp(7);
    CHECK(t.ClassicRegions(r) == 4 && !r[1].pressed);

    TouchConfig left = cfg;
    left.hand = TOUCH_HAND_LEFT;
    TouchControls tl(left);
    CHECK(tl.ClassicRegions(r) == 4);
    CHECK(r[0].role == 1 && Near(r[0].x0, 0.5f) && Near(r[0].x1, 1.0f)); // steering mirrored right
    CHECK(r[1].role == 3 && Near(r[1].x0, 0.0f) && Near(r[1].x1, 0.5f)); // accelerate mirrored left

    // Floating mode exposes no fixed regions.
    TouchControls tf{TouchConfig()};
    CHECK(tf.ClassicRegions(r) == 0);
    return 0;
}

} // namespace

int main()
{
    if (int r = SteeringIsGentleAtFirst()) return r;
    if (int r = SteeringThumbBrakesDownAndNeverAccelerates()) return r;
    if (int r = PedalThumbAcceleratesUpAndBrakesDown()) return r;
    if (int r = PedalThumbPullsTheHandbrakeSideways()) return r;
    if (int r = AggregateBrakeSurvivesOneRelease()) return r;
    if (int r = AllFourInputsCombine()) return r;
    if (int r = HandednessMirrors()) return r;
    if (int r = ClassicModeStaysAvailable()) return r;
    if (int r = LeftHandedClassicMirrorsRegions()) return r;
    if (int r = ClassicRegionsExposeGeometry()) return r;
    if (int r = PadsStayWhereTheThumbsLanded()) return r;
    if (int r = OneThumbOnlySteers()) return r;
    if (int r = GasWithFourSectors()) return r;
    if (int r = SmallButtons()) return r;
    printf("touch layout ok\n");
    return 0;
}
