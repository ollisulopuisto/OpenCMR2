#ifndef OPENCMR2_FLICK_LEVER_H
#define OPENCMR2_FLICK_LEVER_H
/*
 * The two thumbs of the flicks pad style (input.touch_mode 3).
 *
 * The steering thumb stays on the glass. A quick move to the side is a tap of an arrow key: the wheels turn, the farther it
 * went the more, and straighten by themselves although the thumb stays where it is. See ThumbTaps.
 * The other thumb gives gas while it rests, a quick pull down brakes, a quick push up pulls the handbrake. There only
 * quick moves count: nobody looks at their thumbs while driving, so they creep. Pure: millimetres and milliseconds in,
 * tests/touch_flicks.cpp runs exactly this.
 */
#include <math.h>

// Finds the quick moves of a thumb along one line.
struct FlickStroke {
    static constexpr float kQuick = 30.0f;      // mm/s that make a move a quick one...
    static constexpr float kSlow = 15.0f;       // ...until it is slower than this
    static constexpr float kSmoothMs = 20.0f;   // the speed is smoothed over about this long
    static constexpr float kStillMs = 70.0f;    // no event for so long: the thumb stood still

    int way = 0;                                // the quick move going on: 1, -1, or 0 for none
    float length = 0.0f;                        // how far it has come, signed

    void Land(float at, double ms)
    {
        last = at;
        lastMs = ms;
        way = 0;
        speed = pending = 0.0f;
    }
    // How much of this event belongs to a quick move; 0 while the thumb only drifts. way changes when one begins or ends.
    float Move(float at, double ms, float quickRight = kQuick, float quickLeft = kQuick)
    {
        const float d = at - last;
        float dt = (float)(ms - lastMs);
        last = at;
        lastMs = ms;
        if (dt > kStillMs) {                    // it stood still, and this is where it starts again
            way = 0;
            speed = pending = 0.0f;
            dt = kStillMs;
        }
        if (dt < 1.0f)
            dt = 1.0f;                          // several events of one frame
        speed += dt / (dt + kSmoothMs) * (d / dt * 1000.0f - speed);
        const int now = speed > 0.0f ? 1 : -1;
        if (way != 0 && (now != way || fabsf(speed) < kSlow))
            way = 0;
        if (way != 0) {
            length += d;
            return d;
        }
        // The start of a quick move is slow too: it counts once the move is known to be one.
        pending = pending * expf(-dt / 60.0f) + d;
        if (fabsf(speed) < (now > 0 ? quickRight : quickLeft))
            return 0.0f;
        way = now;
        length = pending * now > 0.0f ? pending : d;
        pending = 0.0f;
        return length;
    }

private:
    float last = 0.0f, speed = 0.0f, pending = 0.0f;
    double lastMs = 0.0;
};

// The steering. What it asks for is how far the thumb has flicked lately: it is kept a moment after the last quick move,
// then fades. A flick back at once takes its own turn away; a later one steers the other way.
struct ThumbTaps {
    static constexpr float kFlick = 45.0f;      // mm/s that make a move a flick. The owner's: 50 to 90 on average, 7 to 35 mm...
    static constexpr float kBack = 80.0f;       // ...and against the last one, while it is recent: the thumb going back for more room is no flick
    static constexpr double kRecentMs = 900.0;
    static constexpr float kDead = 1.0f;        // mm that do nothing
    static constexpr double kKeepMs = 120.0;    // how long the turn stays after a flick...
    static constexpr double kAgainMs = 400.0;   // ...and after a second one the same way: a long bend is flick after flick
    static constexpr float kFadeMs = 200.0f;

    void Reset() { *this = ThumbTaps(); }
    void Land(float at, double ms)
    {
        stroke.Land(at, ms);
        lifted = true;                          // it went back through the air: any way counts now
    }
    void Move(float at, double ms, float full)
    {
        const bool recent = ms - lastMs < kRecentMs;
        const float back = recent && !lifted ? kBack : kFlick;
        const int before = stroke.way;
        const float d = stroke.Move(at, ms, way < 0 ? back : kFlick, way > 0 ? back : kFlick);
        if (stroke.way == 0)
            return;
        push = fminf(fmaxf(Left(ms) + d, -1.2f * full), 1.2f * full);
        if (stroke.way != before) {
            keepMs = stroke.way == way && recent ? kAgainMs : kKeepMs;
            way = stroke.way;
            lifted = false;
        }
        lastMs = ms;
    }
    float Turn(double ms, float full) const     // -1..1, of all the speed allows
    {
        const float left = Left(ms);
        return copysignf(fminf(1.0f, fmaxf(0.0f, fabsf(left) - kDead) / (full - kDead)), left);
    }

private:
    float Left(double ms) const { return push * expf(-(float)fmax(0.0, ms - lastMs - keepMs) / kFadeMs); }
    FlickStroke stroke;
    float push = 0.0f;                          // mm to the right, at the last quick move
    double lastMs = -1.0e9, keepMs = 0.0;       // when that was, and how long it stays
    int way = 0;                                // the last flick's
    bool lifted = false;
};

// The other thumb: up is plus.
struct FlickPedal {
    static constexpr float kPress = 6.0f;       // mm of a quick move that brake or pull the handbrake
    static constexpr float kRelease = 4.0f;     // mm back that let go

    enum State { GAS, BRAKE, HANDBRAKE } state = GAS;
    double sinceMs = 0.0;                       // when the state last changed

    static constexpr float kPressMs = 200.0f;   // a pull lifted at once still brakes for so long since it began, as a tapped key

    // A thumb on the glass is gas, a lifted one is nothing: like a key, without waiting whether it comes back.
    void Land(float at, double ms) { stroke.Land(at, ms); state = GAS; done = false; }
    void Lift(double ms)
    {
        if (state != GAS) {
            swipe = state;
            swipeUntil = sinceMs + kPressMs;
        }
        state = GAS;
        stroke.way = 0;
    }
    bool Pulled(State what, bool held, double ms) const { return (held && state == what) || (swipe == what && ms < swipeUntil); }
    void Move(float at, double ms)
    {
        const int before = stroke.way;
        stroke.Move(at, ms);
        if (stroke.way != before)
            done = false;
        if (stroke.way == 0 || done)
            return;
        const float up = stroke.length;
        const State was = state;
        if (state == GAS)
            state = up <= -kPress ? BRAKE : up >= kPress ? HANDBRAKE : GAS;
        else if (state == BRAKE ? up >= kRelease : up <= -kRelease)
            state = GAS;
        if (state != was)
            sinceMs = ms;
        done = state != was;                    // one move does one thing: letting go of the brake never pulls the handbrake
    }

private:
    FlickStroke stroke;
    bool done = false;
    State swipe = GAS;                          // what a lifted pull still does...
    double swipeUntil = 0.0;                    // ...until then
};
#endif
