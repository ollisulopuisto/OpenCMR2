// The flicks pad style with thumbs as they are: jumpy event times, creeping, a new grip in the middle of a bend. Runs the
// real TouchControls; millimetres on an 11-inch iPad.
#include "input/TouchLayout.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s (steer %.2f gas %.0f brake %.0f hand %d)\n", __LINE__, #x, \
    drive.t.Input().steer, drive.t.Input().accelerate, drive.t.Input().brake, (int)drive.t.Input().handbrake); std::exit(1); } } while (0)

// The usual hand: the right thumb steers. Left-handed mirrors it, so that the tests below run both ways.
struct Drive {
    TouchControls t;
    double ms = 1000;
    float at[2] = {0, 0};          // mm from where it started: the steering thumb to the right, the pedal thumb up
    float slip[2] = {0, 0};        // the same thumbs in the direction that means nothing for them
    int steerSide;
    explicit Drive(bool mirrored = false, float lock = 13)
    {
        TouchConfig c;
        c.mode = TOUCH_MODE_FLICKS;
        c.flickLock = lock;        // most moves below are written for 13
        c.hand = mirrored ? TOUCH_HAND_RIGHT : TOUCH_HAND_LEFT;
        steerSide = mirrored ? 0 : 1;
        t.SetConfig(c);
        t.SetScreen(1180, 820, 0, 0, 1, 1);
        t.SetTime(ms);
    }
    float X(int thumb) const { return ((thumb == 0) == (steerSide == 1) ? .87f : .13f) + (thumb == 0 ? at[0] : slip[1]) * .0064f * 820 / 1180; }
    float Y(int thumb) const { return .6f - (thumb == 1 ? at[1] : slip[0]) * .0064f; }
    enum { STEER, PEDAL };
    void Down(int thumb) { t.SetTime(ms); t.PointerDown(thumb + 1, X(thumb), Y(thumb)); }
    void Up(int thumb) { t.SetTime(ms); t.PointerUp(thumb + 1); }
    void Wait(double time) { ms += time; t.SetTime(ms); }
    // Both thumbs at once, eased in and out as a hand moves, an event every 8 or 17 ms. Fingers never go quite straight.
    void Move(float right, float up, double time, float across = .25f)
    {
        const float from[2] = {at[0], at[1]}, side[2] = {slip[0], slip[1]}, by[2] = {right, up};
        const double start = ms;
        for (int i = 0; ms < start + time; i++) {
            ms = std::fmin(start + time, ms + (i % 3 ? 8 : 17));
            const float s = (float)((ms - start) / time), eased = s * s * (3 - 2 * s);
            t.SetTime(ms);
            for (int k = 0; k < 2; k++)
                if (by[k] != 0) { at[k] = from[k] + by[k] * eased; slip[k] = side[k] + by[k] * across * eased; t.PointerMove(k + 1, X(k), Y(k)); }
        }
    }
    void Steer(float mm, double time = 110) { Move(mm, 0, time); Wait(100); }
    void Pedal(float mm, double time = 100) { Move(0, mm, time); Wait(100); }
};

static bool Near(float a, float b, float by = .02f) { return std::fabs(a - b) <= by; }

static void Run(bool mirrored)
{
    {   // Resting is gas and straight, however far the thumbs creep.
        Drive drive(mirrored);
        CHECK(drive.t.Input().accelerate == 0);
        drive.Down(Drive::STEER); drive.Down(Drive::PEDAL);
        CHECK(drive.t.Input().accelerate == 1 && drive.t.Input().steer == 0);
        for (int i = 0; i < 40; i++) {
            drive.Move(i % 2 ? .7f : 1.0f, i % 3 ? -.9f : .2f, 100);      // up to 15 mm/s for a moment
            const TouchInput in = drive.t.Input();
            CHECK(in.accelerate == 1 && in.steer == 0 && in.brake == 0 && !in.handbrake);
        }
        CHECK(drive.at[0] > 25 && drive.at[1] < -15);                     // they are far from where they landed by now
    }
    for (float way : {-1.f, 1.f}) {   // A quick move turns that way, a longer one more; it holds through creeping; one back ends it.
        Drive drive(mirrored);
        auto turn = [&] { return drive.t.Input().steer * way; };
        drive.Down(Drive::STEER); drive.Down(Drive::PEDAL);
        drive.Steer(6 * way, 90);
        const float gentle = turn();
        CHECK(gentle > .02f && gentle < .35f && drive.t.Input().accelerate == 1);
        for (int i = 0; i < 20; i++) drive.Steer(i % 2 ? -1.0f : .6f, 120);
        CHECK(Near(turn(), gentle, .001f));
        drive.Steer(7 * way);
        CHECK(turn() > .8f && drive.t.Input().accelerate == 1 && drive.t.Input().brake == 0);
        drive.Steer(12 * way);
        CHECK(turn() == 1);                                               // no farther than full lock...
        drive.Steer(-5 * way);
        CHECK(turn() < .6f && turn() > .1f);                              // ...so the way back begins at once
        drive.Steer(5 * way);
        // The move back is never exact: short of the middle and a little past it are both straight ahead.
        for (float back : {-9.5f, -13.f, -16.5f}) {
            CHECK(turn() > .8f);
            drive.Steer(back * way);
            CHECK(drive.t.Input().steer == 0 && drive.t.Input().accelerate == 1);
            drive.Steer(13 * way);
        }
        // An S-bend in one long move: straight from one side to the other.
        drive.Steer(-25 * way, 160);
        CHECK(turn() < -.7f);
        // Up and down mean nothing to this thumb.
        Drive other(mirrored);
        other.Down(Drive::STEER);
        for (int i = 0; i < 12; i++) { other.ms += 8; other.slip[0] += 2 * way; other.t.SetTime(other.ms); other.t.PointerMove(1, other.X(0), other.Y(0)); }
        other.Wait(100);
        if (other.t.Input().steer != 0 || other.t.Input().brake != 0) { std::fprintf(stderr, "the steering thumb went up or down and did something\n"); std::exit(1); }
    }
    {   // The other thumb: down brakes (and reverses once the car stands), a push up lets go and never pulls the handbrake on the way.
        Drive drive(mirrored);
        drive.Down(Drive::STEER); drive.Down(Drive::PEDAL);
        drive.Pedal(-4, 70);
        CHECK(drive.t.Input().accelerate == 1);                           // too short to mean it
        drive.Pedal(-10);
        CHECK(drive.t.Input().brake == 1 && drive.t.Input().accelerate == 1 && !drive.t.Input().handbrake);   // a short one keeps the gas
        drive.t.SetTime(drive.ms + 700);
        CHECK(drive.t.Input().brake == 1 && drive.t.Input().accelerate == 0 && !drive.t.Input().handbrake);   // a long one does not
        drive.Wait(3000);
        CHECK(drive.t.Input().brake == 1);                                // for as long as it takes to back out of the trees
        drive.Steer(13);
        CHECK(drive.t.Input().brake == 1 && drive.t.Input().steer > .8f); // and the other thumb steers meanwhile
        drive.Pedal(24, 140);
        CHECK(drive.t.Input().brake == 0 && drive.t.Input().accelerate == 1 && !drive.t.Input().handbrake);
        drive.Pedal(9);
        CHECK(drive.t.Input().handbrake && drive.t.Input().accelerate == 0 && drive.t.Input().brake == 0 && drive.t.Input().steer > .8f);
        drive.Pedal(-20, 140);
        CHECK(!drive.t.Input().handbrake && drive.t.Input().brake == 0 && drive.t.Input().accelerate == 1);
    }
    for (float way : {-1.f, 1.f}) {   // A swipe is a key press: it turns the wheel for as long as it is long, then lets go, and the next one starts anew.
        float before = 0;
        for (float mm : {8.f, 12.f, 20.f}) {
            Drive drive(mirrored, 22);
            drive.Down(Drive::STEER); drive.Down(Drive::PEDAL);
            drive.Move(mm * way, 0, 100);
            drive.Up(Drive::STEER);
            float on = 0, most = 0;
            for (int i = 0; i < 100; i++) {
                const float turn = drive.t.Input().steer * way;
                CHECK(turn >= 0);
                if (turn > 0) on += 10;
                most = std::fmax(most, turn);
                drive.Wait(10);
            }
            CHECK(most > .05f && on > before && on < 200);        // the swipe itself took up to 100 ms more
            before = on;
        }
        Drive drive(mirrored);
        drive.Down(Drive::STEER); drive.Down(Drive::PEDAL);
        for (int i = 0; i < 4; i++) {                             // four short ones in a row, as the owner takes a bend
            drive.Move(6 * way, 0, 90);
            CHECK(drive.t.Input().steer * way > 0 && drive.t.Input().steer * way < .5f);   // never more than one of them
            drive.Up(Drive::STEER); drive.Wait(60); drive.Down(Drive::STEER);
        }
        drive.Wait(20);
        drive.Move(-8 * way, 0, 90);
        CHECK(drive.t.Input().steer * way < 0);                   // and one back turns back at once
    }
    {   // A thumb that stays holds the turn. Letting go lets go.
        Drive drive(mirrored);
        drive.Down(Drive::STEER); drive.Down(Drive::PEDAL);
        drive.Steer(13);
        const float turn = drive.t.Input().steer;
        CHECK(turn > .8f);
        drive.Wait(1500);
        CHECK(drive.t.Input().steer == turn && drive.t.Input().accelerate == 1);
        drive.Up(Drive::STEER);
        CHECK(drive.t.Input().steer == 0 && drive.t.Input().accelerate == 1);   // the other thumb still gives gas
        drive.Down(Drive::STEER);
        CHECK(drive.t.Input().steer == 0);
        drive.Up(Drive::PEDAL);
        CHECK(drive.t.Input().accelerate == 0);                   // off the glass is off the gas, at once
        drive.Down(Drive::PEDAL);
        drive.Move(0, -10, 80); drive.Up(Drive::PEDAL);
        CHECK(drive.t.Input().brake == 1 && drive.t.Input().accelerate == 0);   // a pull lifted at once brakes for a moment
        drive.Wait(200);
        CHECK(drive.t.Input().brake == 0 && drive.t.Input().accelerate == 0);   // then it rolls
        drive.Down(Drive::PEDAL); drive.Pedal(-10); drive.Wait(900); drive.Up(Drive::PEDAL);
        CHECK(drive.t.Input().brake == 0);                        // a long one ends with the thumb
        drive.Down(Drive::PEDAL);
        CHECK(drive.t.Input().brake == 0 && drive.t.Input().accelerate == 1);   // and back on it is gas again
    }
    {   // What the picture shows.
        Drive drive(mirrored);
        const int steer = drive.steerSide, pedal = 1 - steer;
        drive.Down(Drive::STEER); drive.Down(Drive::PEDAL);
        CHECK(drive.t.FlickPad(steer).active && drive.t.FlickPad(steer).sector == TouchControls::FLICK_STEER && drive.t.FlickPad(steer).cross == 0);
        CHECK(drive.t.FlickPad(pedal).active && drive.t.FlickPad(pedal).sector == TouchControls::FLICK_GAS);
        CHECK(drive.t.FlickPad(steer).anchorY < drive.Y(Drive::STEER) - .1f);   // above the thumb, not under it
        drive.Steer(-7);
        CHECK(drive.t.FlickPad(steer).cross < -.4f && drive.t.FlickPad(steer).cross > -.7f && drive.t.FlickPad(pedal).cross == 0);
        drive.Pedal(-9);
        CHECK(drive.t.FlickPad(pedal).sector == (TouchControls::FLICK_BRAKE | TouchControls::FLICK_GAS));   // both, while both are on
        drive.t.SetTime(drive.ms + 700);
        CHECK(drive.t.FlickPad(pedal).sector == TouchControls::FLICK_BRAKE);
        drive.Pedal(9); drive.Pedal(9);
        CHECK(drive.t.FlickPad(pedal).sector == TouchControls::FLICK_HANDBRAKE);
    }
}

int main()
{
    Run(false);
    Run(true);
    std::puts("touch flicks ok");
    return 0;
}
