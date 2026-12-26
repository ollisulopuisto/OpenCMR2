#ifndef OPENCMR2_FLICK_LEVER_H
#define OPENCMR2_FLICK_LEVER_H
/*
 * The two thumbs of the flicks pad style: only quick moves count.
 *
 * Nobody looks at their thumbs while driving, so they creep along the glass unnoticed; where a thumb is says little, a
 * sharp move says a lot. The steering thumb's quick moves to the side turn the wheel by their length and it stays there;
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

// The steering: right is plus.
struct FlickLever {
    static constexpr float kRest = 2.0f;        // mm: nearer to the middle than this is straight ahead
    static constexpr float kHome = 0.35f;       // brought back to less than this share: meant to be straight
    static constexpr float kOver = 5.0f;        // brought back and this little past the middle: straight too

    float level = 0.0f;                         // mm from straight ahead

    void Reset() { *this = FlickLever(); }
    void Land(float at, double ms) { End(); stroke.Land(at, ms); }   // the wheel stays as it was
    // farthest: full lock. The lever goes no farther, so that the way back begins at once.
    void Move(float at, double ms, float farthest)
    {
        const int before = stroke.way;
        const float d = stroke.Move(at, ms);
        if (before != 0 && stroke.way != before)
            End();
        if (stroke.way != 0 && !turning) {
            turning = true;
            from = level;
        }
        level = fminf(fmaxf(level + d, -farthest), farthest);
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
    bool turning = false;
    float from = 0.0f;                          // the lever when the quick move began

    void End()
    {
        if (!turning)
            return;
        turning = false;
        const bool back = from * level > 0.0f && fabsf(level) < fabsf(from) * kHome;
        const bool past = from * level < 0.0f && fabsf(level) < kOver;
        if (back || past || fabsf(level) < kRest)
            level = 0.0f;
    }
};

// The other thumb: up is plus.
struct FlickPedal {
    static constexpr float kPress = 6.0f;       // mm of a quick move that brake or pull the handbrake
    static constexpr float kRelease = 4.0f;     // mm back that let go

    enum State { GAS, BRAKE, HANDBRAKE } state = GAS;
    double sinceMs = 0.0;                       // when the state last changed

    void Reset() { *this = FlickPedal(); }
    void Land(float at, double ms) { stroke.Land(at, ms); done = false; }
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
};
#endif
