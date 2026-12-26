#ifndef OPENCMR2_FLICK_LEVER_H
#define OPENCMR2_FLICK_LEVER_H
/*
 * The two thumbs of the flicks pad style: only quick moves count.
 *
 * Nobody looks at their thumbs while driving, so they creep along the glass unnoticed; where a thumb is says little, a
 * sharp move says a lot. A swipe of the steering thumb turns the wheel that way, and lifting lets go of it: the longer the
 * touch and the longer the swipe, the farther ("not ONLY duration, also the touch range", the owner, 27 December 2026);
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

// The steering: right is plus. Both count, how far the thumb went and how long it stays: the distance says how hard, and
// holding adds up to half as much again. Once a swipe has turned the wheel, slow moves of the thumb adjust it too.
struct FlickLever {
    static constexpr float kRest = 3.0f;        // mm: nearer to the middle than this is straight ahead
    static constexpr float kOver = 5.0f;        // brought back and this little past the middle: straight too
    static constexpr float kUndo = 10.0f;       // mm of a quick move back that undo any turn, however large; the rest turns the other way
    static constexpr float kLeastMs = 80.0f;    // a swipe lifted at once is a tap of a key: two steps of the wheels
    static constexpr float kGrowMs = 800.0f;    // holding adds for so long...
    static constexpr float kGrow = 0.5f;        // ...this share of the turn

    float level = 0.0f;                         // mm from straight ahead, of the thumb on the glass

    void Reset() { *this = FlickLever(); }
    // A thumb lands: straight ahead is here. What the last tap still has to do goes on until this thumb turns.
    void Land(float at, double ms)
    {
        level = from = 0.0f;
        last = at;
        stroke.Land(at, ms);
    }
    void Lift(double)
    {
        End();
        if (level != 0.0f)
            tap = level;
        level = 0.0f;
        stroke.way = 0;
    }
    // The turn in mm, for a full turn of `full`: never more than that.
    float Turn(double ms, float full) const
    {
        const float turn = fabsf(level) >= kRest ? level : level == 0.0f && ms < sinceMs + kLeastMs ? tap : 0.0f;
        const float grown = turn * (1.0f + kGrow * fminf(1.0f, (float)(ms - sinceMs) / kGrowMs));
        return fminf(fmaxf(grown, -full), full);
    }
    // The lever goes no farther than full, so that the way back begins at once.
    void Move(float at, double ms, float full)
    {
        const int before = stroke.way;
        float d = at - last;
        last = at;
        const float quick = stroke.Move(at, ms);
        if (before != 0 && stroke.way != before)
            End();
        if (stroke.way != 0 && stroke.way != before)
            from = level;
        const float old = level;
        if (level == 0.0f && from == 0.0f)
            d = quick;                          // straight ahead only a quick move counts: thumbs creep
        else if (stroke.way != 0 && d * level < 0.0f && fabsf(from) > kUndo) {
            d *= fabsf(from) / kUndo;
            if (fabsf(d) > fabsf(level))
                d = -level + (d + level) * kUndo / fabsf(from);
        }
        level = fminf(fmaxf(level + d, -full), full);
        const bool on = fabsf(level) >= kRest;
        if (on && (fabsf(old) < kRest || old * level < 0.0f)) {
            sinceMs = ms;
            tap = 0.0f;
        }
        if (stroke.way == 0 && !on)
            level = from = 0.0f;
    }
    void Tick(double ms)
    {
        if (stroke.Over(ms)) {
            stroke.way = 0;
            End();
        }
    }

private:
    FlickStroke stroke;
    float last = 0.0f;                          // where the thumb was
    float from = 0.0f;                          // the lever when the quick move began
    float tap = 0.0f;                           // the turn of a lifted swipe
    double sinceMs = -1.0e9;                    // when the wheel last left the middle, or changed sides

    void End()
    {
        if (fabsf(level) < kRest || (from * level < 0.0f && fabsf(level) < kOver))
            level = 0.0f;
        from = level;
    }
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
