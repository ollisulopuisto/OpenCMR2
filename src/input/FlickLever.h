#ifndef OPENCMR2_FLICK_LEVER_H
#define OPENCMR2_FLICK_LEVER_H
/*
 * One thumb of the flicks pad style: a lever that only quick moves work.
 *
 * Nobody looks at their thumbs while driving, so they creep along the glass unnoticed; where a thumb is says little, a
 * sharp move says a lot. A quick push up raises the lever by its length, a quick pull lowers it, and slow movement does
 * nothing at all, at rest or in a bend. The owner's idea, 26 December 2026. Pure: millimetres and milliseconds in,
 * tests/touch_flicks.cpp runs exactly this. The speeds come from a recorded drive; the rest is a guess.
 */
#include <math.h>

struct FlickLever {
    static constexpr float kQuick = 30.0f;      // mm/s that make a move a quick one...
    static constexpr float kSlow = 15.0f;       // ...until it is slower than this
    static constexpr float kSmoothMs = 20.0f;   // the speed is smoothed over about this long
    static constexpr float kStillMs = 70.0f;    // no event for so long: the thumb stood still
    static constexpr float kRest = 3.0f;        // mm: below this the lever is down
    static constexpr float kTop = 22.0f;        // mm: as far as it goes up
    static constexpr float kPull = 6.0f;        // mm down from rest that pull the handbrake
    static constexpr float kRelease = 4.0f;     // mm up that let it go
    static constexpr float kHome = 0.35f;       // pulled back to less than this share: meant to be all the way

    float level = 0.0f;                         // mm up, 0 at rest
    bool handbrake = false;

    void Reset() { *this = FlickLever(); }
    void Land(float upMm, double ms)            // a thumb is put down: what the lever was stays
    {
        last = upMm;
        lastMs = ms;
        EndStroke();
        speed = pending = 0.0f;
    }
    void Move(float upMm, double ms)
    {
        const float d = upMm - last;
        float dt = (float)(ms - lastMs);
        last = upMm;
        lastMs = ms;
        if (dt > kStillMs) {                    // it stood still, and this is where it starts again
            EndStroke();
            speed = pending = 0.0f;
            dt = kStillMs;
        }
        if (dt < 1.0f)
            dt = 1.0f;                          // several events of one frame
        speed += dt / (dt + kSmoothMs) * (d / dt * 1000.0f - speed);
        const int way = speed > 0.0f ? 1 : -1;
        if (stroke != 0 && (way != stroke || fabsf(speed) < kSlow))
            EndStroke();
        if (stroke == 0) {
            // The start of a flick is slow too: it counts once the flick is known to be one.
            pending = pending * expf(-dt / 60.0f) + d;
            if (fabsf(speed) < kQuick)
                return;
            stroke = way;
            from = level;
            length = 0.0f;
            spent = false;
            const float start = pending * way > 0.0f ? pending : d;
            pending = 0.0f;
            Push(start);
            return;
        }
        Push(d);
    }

    void Tick(double ms)                        // also without events: a thumb that stopped has ended its stroke
    {
        if (stroke != 0 && ms - lastMs > kStillMs)
            EndStroke();
    }

private:
    float last = 0.0f, speed = 0.0f, pending = 0.0f;
    double lastMs = 0.0;
    int stroke = 0;                             // 1 up, -1 down, 0: only drifting
    float from = 0.0f, length = 0.0f;           // the lever when the stroke began, and its length since
    bool spent = false;                         // did its job: the rest of it does nothing

    void Push(float d)
    {
        length += d;
        if (spent)
            return;
        if (handbrake) {
            if (length >= kRelease) {
                handbrake = false;
                spent = true;                   // back to rest, not straight on into a turn
            }
        } else if (from < kRest && stroke < 0) {
            if (length <= -kPull)
                handbrake = spent = true;       // only from rest: straightening too far must not pull it
        } else {
            level = fminf(fmaxf(level + d, 0.0f), kTop);
        }
    }
    void EndStroke()
    {
        if (level < kRest || (stroke < 0 && level < kHome * from))
            level = 0.0f;
        stroke = 0;
    }
};

#endif // OPENCMR2_FLICK_LEVER_H
