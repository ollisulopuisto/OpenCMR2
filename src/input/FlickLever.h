#ifndef OPENCMR2_FLICK_LEVER_H
#define OPENCMR2_FLICK_LEVER_H
/*
 * The two thumbs of the flicks pad style: only quick moves count.
 *
 * Nobody looks at their thumbs while driving, so they creep along the glass unnoticed; where a thumb is says little, a
 * sharp move says a lot. A swipe of the steering thumb presses the arrow key of that way, and lifting lets go of it: the
 * longer the touch, the farther the wheels turn ("the key is DURATION OF TOUCH", the owner, 27 December 2026);
 * the other thumb gives gas while it rests, a quick pull down brakes, a quick push up pulls the handbrake. The owner's
 * idea, 26 December 2026 (first with both thumbs going up and down). Pure: millimetres and milliseconds in,
 * tests/touch_flicks.cpp runs exactly this. The speeds come from a recorded drive; the lengths are guesses.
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
    bool Over(double ms) const { return way != 0 && ms - lastMs > kStillMs; }   // stopped without an event to say so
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

// The steering: right is plus. Only the way of a swipe and the time the thumb stays count, not how far it went: the
// recorded swipes were all about as long, whatever the bend, and the time on the glass was that of the owner's key presses.
struct FlickLever {
    static constexpr float kPress = 3.0f;       // mm of a quick move that press the key of that way...
    static constexpr float kBack = 3.0f;        // ...or let go of the other one...
    static constexpr float kOver = 10.0f;       // ...and, going on this far, press this one instead
    static constexpr float kLeastMs = 80.0f;    // a swipe lifted at once is a tap of a key: two steps of the wheels

    int way = 0;                                // the key the thumb on the glass holds down: -1, 1 or 0

    void Reset() { *this = FlickLever(); }
    // A thumb lands: no way yet. What the last tap still has to do goes on until this thumb turns.
    void Land(float at, double ms)
    {
        way = from = 0;
        stroke.Land(at, ms);
    }
    void Lift(double)
    {
        if (way != 0)
            tap = way;
        way = 0;
        stroke.way = 0;
    }
    int Turn(double ms) const { return way != 0 ? way : ms < sinceMs + kLeastMs ? tap : 0; }
    double HeldMs(double ms) const { return Turn(ms) != 0 ? ms - sinceMs : 0.0; }
    void Move(float at, double ms)
    {
        const int before = stroke.way;
        stroke.Move(at, ms);
        if (stroke.way == 0)
            return;
        if (stroke.way != before)
            from = way;
        const float length = fabsf(stroke.length);
        const int now = from == -stroke.way ? (length >= kOver ? stroke.way : length >= kBack ? 0 : way)
                                            : (length >= kPress ? stroke.way : way);
        if (now == way)
            return;
        way = now;
        tap = 0;
        if (way != 0)
            sinceMs = ms;
    }
    void Tick(double ms)
    {
        if (stroke.Over(ms))
            stroke.way = 0;
    }

private:
    FlickStroke stroke;
    int from = 0;                               // the key held when the quick move began
    int tap = 0;                                // the key of a lifted swipe
    double sinceMs = -1.0e9;                    // when the last key went down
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
