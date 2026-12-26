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
    explicit Drive(bool mirrored = false)
    {
        TouchConfig c;
        c.mode = TOUCH_MODE_FLICKS;
        c.flickFull = 35;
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
    for (float way : {-1.f, 1.f}) {   // The farther the swipe, the harder the turn; creeping never starts one; one short move back ends any.
        float before = 0;
        for (float mm : {8.f, 15.f, 25.f, 34.f}) {
            Drive drive(mirrored);
            auto turn = [&] { return drive.t.Input().steer * way; };
            drive.Down(Drive::STEER); drive.Down(Drive::PEDAL);
            drive.Steer(mm * way, 60 + mm * 4);
            const float now = turn();
            CHECK(now > before + .1f && now > mm / 35 - .05f && now <= 1 && drive.t.Input().accelerate == 1 && drive.t.Input().brake == 0);
            before = now;
            drive.Steer(-11 * way);
            CHECK(turn() == 0);
            drive.Wait(500);
            CHECK(turn() == 0);
            drive.Steer(-8 * way);
            CHECK(turn() < -.1f && turn() > -.4f);                        // and from there a short one is a small turn
            drive.Steer(34 * way, 180);
            CHECK(turn() > .5f);                                          // an S-bend in one long move
        }
        {   // Holding adds up to half as much again, to the end and no farther; then slow moves adjust it.
            Drive drive(mirrored);
            auto turn = [&] { return drive.t.Input().steer * way; };
            drive.Down(Drive::STEER); drive.Down(Drive::PEDAL);
            drive.Steer(12 * way);
            const float first = turn();
            drive.Wait(300);
            const float later = turn();
            CHECK(later > first * 1.1f);
            drive.Wait(2000);
            const float held = turn();
            CHECK(held > later && held > .48f && held < .54f);            // 12 mm and half of it, of 35
            drive.Wait(2000);
            CHECK(turn() == held);
            drive.Move(8 * way, 0, 900);                                  // 9 mm/s: never a quick move
            CHECK(turn() > held + .25f);
            drive.Move(-8 * way, 0, 900);
            CHECK(turn() < held + .03f && turn() > held - .03f);
            drive.Steer(40 * way, 200);
            CHECK(turn() == 1);
        }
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
        drive.Steer(30);
        CHECK(drive.t.Input().brake == 1 && drive.t.Input().steer > .8f); // and the other thumb steers meanwhile
        drive.Pedal(24, 140);
        CHECK(drive.t.Input().brake == 0 && drive.t.Input().accelerate == 1 && !drive.t.Input().handbrake);
        drive.Pedal(9);
        CHECK(drive.t.Input().handbrake && drive.t.Input().accelerate == 0 && drive.t.Input().brake == 0 && drive.t.Input().steer > .8f);
        drive.Pedal(-20, 140);
        CHECK(!drive.t.Input().handbrake && drive.t.Input().brake == 0 && drive.t.Input().accelerate == 1);
    }
    for (float way : {-1.f, 1.f}) {   // Lifting lets go; a swipe lifted at once is still a tap of two steps.
        for (double swipe : {60., 200.}) {
            Drive drive(mirrored);
            drive.Down(Drive::STEER); drive.Down(Drive::PEDAL);
            double on = 0;
            auto count = [&](double time) { for (double i = 0; i < time; i += 5) { drive.Wait(5); on += drive.t.Input().steer * way > 0 ? 5 : 0; } };
            for (double at = 5; at <= swipe; at += 5) {           // eased in and out, an event every 5 ms
                const float part = (float)(at / swipe);
                drive.at[0] = 12 * way * part * part * (3 - 2 * part);
                count(5);
                drive.t.PointerMove(1, drive.X(0), drive.Y(0));
            }
            drive.Up(Drive::STEER);
            const double lifted = on;
            count(400);
            CHECK(drive.t.Input().steer == 0);
            if (swipe < 100) CHECK(on >= 70 && on <= 95 && on > lifted);
            else CHECK(on > 110 && on == lifted);
        }
        Drive drive(mirrored);
        drive.Down(Drive::STEER); drive.Down(Drive::PEDAL);
        drive.Move(8 * way, 0, 90);
        drive.Up(Drive::STEER); drive.Wait(20); drive.Down(Drive::STEER);
        drive.Move(-8 * way, 0, 90);
        CHECK(drive.t.Input().steer * way < 0);                   // one the other way turns at once
    }
    {   // A thumb that stays holds the turn. Letting go lets go.
        Drive drive(mirrored);
        drive.Down(Drive::STEER); drive.Down(Drive::PEDAL);
        drive.Steer(30);
        CHECK(drive.t.Input().steer > .8f);
        drive.Wait(1500);
        CHECK(drive.t.Input().steer == 1 && drive.t.Input().accelerate == 1);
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
        const float first = drive.t.FlickPad(steer).cross;
        CHECK(first < -.1f && first > -.3f && drive.t.FlickPad(pedal).cross == 0);
        drive.Wait(300);
        CHECK(drive.t.FlickPad(steer).cross < first * 1.1f);      // it grows while the thumb stays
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
