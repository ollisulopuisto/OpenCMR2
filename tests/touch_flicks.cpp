// The flicks pad style with thumbs as they are: jumpy event times, creeping, a new grip in the middle of a bend. Runs the
// real TouchControls; millimetres on an 11-inch iPad.
#include "input/TouchLayout.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s (steer %.2f gas %.0f brake %.0f hand %d)\n", __LINE__, #x, \
    drive.t.Input().steer, drive.t.Input().accelerate, drive.t.Input().brake, (int)drive.t.Input().handbrake); std::exit(1); } } while (0)

struct Drive {
    TouchControls t;
    double ms = 1000;
    float at[2] = {60, 60};        // mm from the bottom, left and right thumb
    explicit Drive(TouchConfig c = TouchConfig())
    {
        c.mode = TOUCH_MODE_FLICKS;
        t.SetConfig(c);
        t.SetScreen(1180, 820, 0, 0, 1, 1);
        t.SetTime(ms);
    }
    float Y(int side) const { return 1 - at[side] * .0064f; }
    float X(int side) const { return side ? .93f : .07f; }
    void Down(int side) { t.SetTime(ms); t.PointerDown(side + 1, X(side), Y(side)); }
    void Up(int side) { t.SetTime(ms); t.PointerUp(side + 1); }
    void Wait(double time) { ms += time; t.SetTime(ms); }
    // Both thumbs at once, eased in and out as a hand moves, an event every 8 or 17 ms.
    void Move(float left, float right, double time)
    {
        const float from[2] = {at[0], at[1]}, by[2] = {left, right};
        const double start = ms;
        for (int i = 0; ms < start + time; i++) {
            ms = std::fmin(start + time, ms + (i % 3 ? 8 : 17));
            const float s = (float)((ms - start) / time), eased = s * s * (3 - 2 * s);
            t.SetTime(ms);
            for (int side = 0; side < 2; side++)
                if (by[side] != 0) { at[side] = from[side] + by[side] * eased; t.PointerMove(side + 1, X(side), Y(side)); }
        }
    }
};

static bool Near(float a, float b, float by = .02f) { return std::fabs(a - b) <= by; }

int main()
{
    {   // Resting is gas and straight, however far the thumbs creep.
        Drive drive;
        CHECK(drive.t.Input().accelerate == 0);
        drive.Down(0); drive.Down(1);
        CHECK(drive.t.Input().accelerate == 1 && drive.t.Input().steer == 0);
        for (int i = 0; i < 40; i++) {
            drive.Move(i % 2 ? .7f : 1.2f, i % 3 ? -.9f : .2f, 100);      // up to 12 mm/s
            const TouchInput in = drive.t.Input();
            CHECK(in.accelerate == 1 && in.steer == 0 && in.brake == 0 && !in.handbrake);
        }
        CHECK(drive.at[0] > 95 && drive.at[1] < 45);                      // they are far from where they landed by now
    }
    for (int side = 0; side < 2; side++) {   // A flick turns that way, a longer one more; it holds through creeping; a pull ends it.
        Drive drive;
        const float way = side ? 1.f : -1.f;
        auto flick = [&](float mm, double time) { drive.Move(side ? 0 : mm, side ? mm : 0, time); };
        drive.Down(0); drive.Down(1);
        flick(7, 90); drive.Wait(100);
        const float gentle = drive.t.Input().steer * way;
        CHECK(gentle > .03f && gentle < .35f && drive.t.Input().accelerate == 1);
        for (int i = 0; i < 20; i++) flick(i % 2 ? -1.5f : .8f, 120);
        CHECK(Near(drive.t.Input().steer * way, gentle, .03f));
        flick(6, 90); drive.Wait(100);
        CHECK(drive.t.Input().steer * way > .7f && drive.t.Input().brake == 0 && drive.t.Input().accelerate == 1);
        // The pull back is never exact: short of it and past it are both straight ahead, without a handbrake.
        for (float back : {-9.f, -13.f, -21.f}) {
            flick(back, 110); drive.Wait(100);
            CHECK(drive.t.Input().steer == 0 && !drive.t.Input().handbrake && drive.t.Input().accelerate == 1);
            flick(13, 110); drive.Wait(100);
            CHECK(drive.t.Input().steer * way > .7f);
        }
        flick(9, 90); drive.Wait(100);                                    // once more up: the brake as well
        CHECK(drive.t.Input().steer * way > .9f && drive.t.Input().brake == 1 && drive.t.Input().accelerate == 0);
        flick(-9, 90); drive.Wait(100);
        CHECK(drive.t.Input().brake == 0 && drive.t.Input().steer * way > .5f && drive.t.Input().accelerate == 1);
    }
    {   // Both thumbs up: brake, straight even when one goes a little farther. One of them back a little: turns the other way.
        Drive drive;
        drive.Down(0); drive.Down(1);
        drive.Move(12, 10, 110); drive.Wait(100);
        CHECK(drive.t.Input().brake == 1 && drive.t.Input().steer == 0 && drive.t.Input().accelerate == 0);
        drive.Move(-5, 0, 80); drive.Wait(100);
        CHECK(drive.t.Input().steer >= 0 && !drive.t.Input().handbrake);
        drive.Move(-14, -14, 120); drive.Wait(100);
        CHECK(drive.t.Input().brake == 0 && drive.t.Input().steer == 0 && drive.t.Input().accelerate == 1 && !drive.t.Input().handbrake);
    }
    {   // Handbrake turn: the other thumb pulled down; a push lets it go and does not turn.
        Drive drive;
        drive.Down(0); drive.Down(1);
        drive.Move(0, 14, 110); drive.Wait(60);
        drive.Move(-10, 0, 100);
        CHECK(drive.t.Input().handbrake && drive.t.Input().steer > .7f && drive.t.Input().accelerate == 0);
        drive.Wait(400);
        CHECK(drive.t.Input().handbrake);
        const float before = drive.t.Input().steer;
        drive.Move(12, 0, 110); drive.Wait(100);
        CHECK(!drive.t.Input().handbrake && Near(drive.t.Input().steer, before) && drive.t.Input().accelerate == 1);
    }
    {   // A new grip in a bend changes nothing, wherever the thumb lands. Letting go does.
        Drive drive;
        drive.Down(0); drive.Down(1);
        drive.Move(0, 13, 110); drive.Wait(100);
        const float turn = drive.t.Input().steer;
        CHECK(turn > .7f);
        drive.Up(1); drive.Wait(200);
        CHECK(drive.t.Input().steer == turn && drive.t.Input().accelerate == 1);
        drive.at[1] -= 25;
        drive.Down(1); drive.Wait(50);
        CHECK(drive.t.Input().steer == turn);
        drive.Up(1); drive.Wait(380);
        CHECK(drive.t.Input().steer < turn);
        drive.Wait(200);
        CHECK(drive.t.Input().steer == 0 && drive.t.Input().accelerate == 1);   // the left thumb still gives gas
        drive.Down(1);
        CHECK(drive.t.Input().steer == 0);
        drive.Up(0); drive.Up(1); drive.Wait(301);
        CHECK(drive.t.Input().accelerate == 0);                                 // both off: it rolls
    }
    {   // What the picture shows.
        Drive drive;
        drive.Down(0); drive.Down(1);
        CHECK(drive.t.FlickPad(0).active && drive.t.FlickPad(0).sector == TouchControls::FLICK_GAS && drive.t.FlickPad(1).cross == 0);
        CHECK(drive.t.FlickPad(0).anchorX > drive.X(0) && drive.t.FlickPad(1).anchorX < drive.X(1));   // beside the thumbs
        drive.Move(0, 13, 110); drive.Wait(100);
        CHECK(drive.t.FlickPad(1).cross > .8f && drive.t.FlickPad(0).cross == 0);
        drive.Move(-10, 0, 100);
        CHECK(drive.t.FlickPad(0).sector == TouchControls::FLICK_HANDBRAKE && drive.t.FlickPad(1).sector == 0);
    }
    std::puts("touch flicks ok");
    return 0;
}
