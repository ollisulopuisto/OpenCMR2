#ifndef OPENCMR2_FLICK_LEVER_H
#define OPENCMR2_FLICK_LEVER_H
/*
 * The two thumbs of the keys pad style (input.touch_mode 3, first called flicks).
 *
 * The steering thumb has two arrow keys side by side, with nothing to see but the line between them: a touch steers at once,
 * for as long as it stays, harder the farther out it is. Swipes were tried for two days (26 and 27 December 2026) and are too
 * slow: lift, land and swipe again took 0.3 s, and the owner's turns came late and lasted twice as long as with keys.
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
    float Move(float at, double ms)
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
        if (fabsf(speed) < kQuick)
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

// The steering: millimetres right of the line between the two keys.
struct ThumbKeys {
    static constexpr float kLine = 1.5f;        // mm: on the line is straight ahead; rolled over, it is no stop
    static constexpr float kNear = 0.45f;       // the turn right beside the line, of all the speed allows; all of it at `full` mm
    static constexpr float kGrow = 0.5f;        // holding adds up to this share...
    static constexpr float kGrowMs = 800.0f;    // ...over so long
    static constexpr float kLeastMs = 80.0f;    // a touch lifted at once still turns the wheels for two steps

    void Reset() { *this = ThumbKeys(); }
    void Put(float at, double ms, float full)   // lands or moves
    {
        const float out = fabsf(at) - kLine;
        const float now = out < 0.0f ? 0.0f : copysignf(kNear + (1.0f - kNear) * fminf(1.0f, out / (full - kLine)), at);
        if (now != 0.0f && now * key <= 0.0f) {
            sinceMs = ms;
            tap = 0.0f;
        }
        key = now;
    }
    void Lift()
    {
        if (key != 0.0f)
            tap = key;
        key = 0.0f;
    }
    float Turn(double ms) const                 // -1..1
    {
        const float turn = key != 0.0f ? key : ms < sinceMs + kLeastMs ? tap : 0.0f;
        return fminf(fmaxf(turn * (1.0f + kGrow * fminf(1.0f, (float)(ms - sinceMs) / kGrowMs)), -1.0f), 1.0f);
    }

private:
    float key = 0.0f;                           // the key under the thumb, and how hard
    float tap = 0.0f;                           // the one just lifted
    double sinceMs = -1.0e9;                    // when it went down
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
