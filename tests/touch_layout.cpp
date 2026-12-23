// The shared touch controls' settled semantics, off device. Every case
// here is a user-confirmed behavior (2026-11-01); tunable thresholds are
// not tested beyond the configured placeholders.

#include "TouchLayout.h"

#include <cmath>
#include <cstdio>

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

int SteeringIsGradualWithADeadZone()
{
    // Pushing up for the throttle with the thumb 6 degrees off drives straight.
    TouchControls t = Tablet();
    t.PointerDown(1, 0.25f, 0.6f);
    t.PointerMove(1, 0.25f + 1.5f * kMm / kPadW, 0.6f - 15.0f * kMm / kPadH);
    CHECK(Near(t.Input().steer, 0.0f) && t.Input().accelerate > 0.7f);
    // A little is a little, and more is more.
    t.PointerMove(1, 0.25f + 6.0f * kMm / kPadW, 0.6f);
    float little = t.Input().steer;
    t.PointerMove(1, 0.25f + 12.0f * kMm / kPadW, 0.6f);
    float more = t.Input().steer;
    CHECK(little > 0.05f && little < 0.4f && more > little + 0.2f && more < 1.0f);
    // Full lock is inside the drawn circle.
    CHECK(t.Config().steerFullDeflection < t.Config().circleRadius);
    t.PointerMove(1, 0.25f + t.Config().circleRadius * kPadH / kPadW, 0.6f);
    CHECK(Near(t.Input().steer, 1.0f));
    // The same distance counts the same sideways and upwards.
    t.PointerUp(1);
    t.PointerDown(1, 0.25f, 0.6f);
    t.PointerMove(1, 0.25f + 60.0f / kPadW, 0.6f - 60.0f / kPadH);
    CHECK(std::fabs(t.Input().steer - t.Input().accelerate) < 0.05f);
    return 0;
}

int CircleFollowsTheThumb()
{
    TouchControls t = Tablet();
    t.PointerDown(1, 0.2f, 0.6f);
    t.PointerMove(1, 0.2f + 40.0f * kMm / kPadW, 0.6f); // slid far past the edge
    CHECK(Near(t.Input().steer, 1.0f));
    t.PointerMove(1, 0.2f + 36.0f * kMm / kPadW, 0.6f); // 4 mm back eases at once
    CHECK(t.Input().steer < 0.9f);
    t.PointerMove(1, 0.2f + 18.0f * kMm / kPadW, 0.6f); // 22 mm back steers the other way
    CHECK(t.Input().steer < 0.0f);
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

int DrivingCircleSteersAcceleratesBrakes()
{
    TouchControls t;
    t.PointerDown(1, 0.25f, 0.6f); // driving side for a right-handed layout
    t.PointerMove(1, 0.36f, 0.6f);
    CHECK(Near(t.Input().steer, 1.0f));  // full right
    t.PointerMove(1, 0.1875f, 0.6f);     // halfway between the dead zone and full
    CHECK(Near(t.Input().steer, -0.5f)); // half left
    t.PointerMove(1, 0.25f, 0.49f);
    CHECK(Near(t.Input().steer, 0.0f));
    CHECK(Near(t.Input().accelerate, 1.0f)); // up = accelerate
    CHECK(Near(t.Input().brake, 0.0f));
    t.PointerMove(1, 0.25f, 0.661f);
    CHECK(Near(t.Input().brake, 0.5f));      // down = brake
    CHECK(Near(t.Input().accelerate, 0.0f));
    t.PointerUp(1);
    CHECK(Near(t.Input().steer, 0.0f) && Near(t.Input().brake, 0.0f));
    return 0;
}

int BrakeCircleStates()
{
    TouchControls t;
    t.PointerDown(1, 0.75f, 0.6f); // brake side
    CHECK(Near(t.Input().brake, 0.0f) && !t.Input().handbrake); // neutral at touch-down
    t.PointerMove(1, 0.75f, 0.68f);
    CHECK(t.Input().brake > 0.0f && !t.Input().handbrake);      // down = brake
    t.PointerMove(1, 0.75f, 0.80f);
    CHECK(t.Input().brake > 0.0f && t.Input().handbrake);       // farther = both
    t.PointerMove(1, 0.75f, 0.50f);
    CHECK(Near(t.Input().brake, 0.0f) && t.Input().handbrake);  // up = handbrake
    t.PointerUp(1);
    CHECK(Near(t.Input().brake, 0.0f) && !t.Input().handbrake); // lift releases all
    return 0;
}

int ReversalSwitchesBrakeToHandbrake()
{
    // User-confirmed: reversing direction up out of braking becomes the
    // handbrake without stopping in neutral.
    TouchControls t;
    t.PointerDown(1, 0.75f, 0.6f);
    t.PointerMove(1, 0.75f, 0.70f);           // braking
    CHECK(t.Input().brake > 0.0f && !t.Input().handbrake);
    t.PointerMove(1, 0.75f, 0.605f);          // back through the anchor: still braking, no neutral stop
    CHECK(t.Input().brake > 0.0f && !t.Input().handbrake);
    t.PointerMove(1, 0.75f, 0.54f);           // past the handbrake threshold: handbrake now
    CHECK(Near(t.Input().brake, 0.0f) && t.Input().handbrake);
    return 0;
}

int AggregateBrakeSurvivesOneRelease()
{
    // Settled invariant: both circles brake at once, the inputs add up,
    // and only the last release ends braking.
    TouchControls t;
    t.PointerDown(1, 0.25f, 0.6f);            // driving circle
    t.PointerMove(1, 0.25f, 0.68f);           // braking on the driving circle
    t.PointerDown(2, 0.75f, 0.6f);            // brake circle
    t.PointerMove(2, 0.75f, 0.70f);           // braking there too
    CHECK(t.Input().brake > 0.0f);
    t.PointerUp(1);                            // one source releases
    CHECK(t.Input().brake > 0.0f);             // the other still holds
    t.PointerUp(2);                            // the last release ends braking
    CHECK(Near(t.Input().brake, 0.0f));
    return 0;
}

int AllFourInputsCombine()
{
    TouchControls t;
    t.PointerDown(1, 0.25f, 0.6f);
    t.PointerMove(1, 0.30f, 0.55f);           // steer right + accelerate
    t.PointerDown(2, 0.75f, 0.6f);
    t.PointerMove(2, 0.75f, 0.80f);           // brake + handbrake
    TouchInput in = t.Input();
    CHECK(in.steer > 0.0f && in.accelerate > 0.0f && in.brake > 0.0f && in.handbrake);
    return 0;
}

int HandednessMirrors()
{
    TouchConfig cfg;
    cfg.hand = TOUCH_HAND_LEFT;
    TouchControls t(cfg);
    t.PointerDown(1, 0.75f, 0.6f);            // right side drives for left-handed
    t.PointerMove(1, 0.80f, 0.55f);
    CHECK(t.Input().steer > 0.0f && t.Input().accelerate > 0.0f);
    t.PointerDown(2, 0.25f, 0.6f);            // left side brakes
    t.PointerMove(2, 0.25f, 0.70f);
    CHECK(t.Input().brake > 0.0f);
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
    if (int r = DrivingCircleSteersAcceleratesBrakes()) return r;
    if (int r = BrakeCircleStates()) return r;
    if (int r = ReversalSwitchesBrakeToHandbrake()) return r;
    if (int r = AggregateBrakeSurvivesOneRelease()) return r;
    if (int r = AllFourInputsCombine()) return r;
    if (int r = HandednessMirrors()) return r;
    if (int r = ClassicModeStaysAvailable()) return r;
    if (int r = LeftHandedClassicMirrorsRegions()) return r;
    if (int r = ClassicRegionsExposeGeometry()) return r;
    if (int r = SteeringIsGradualWithADeadZone()) return r;
    if (int r = CircleFollowsTheThumb()) return r;
    if (int r = SmallButtons()) return r;
    printf("touch layout ok\n");
    return 0;
}
