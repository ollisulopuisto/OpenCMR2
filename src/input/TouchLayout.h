/*
 * Shared touch controls: one implementation for every SDL platform
 * (Android first, iPhone/iPad and a browser build later). A platform layer
 * feeds pointer positions in normalized window coordinates (SDL finger
 * coordinates, y down) and reads the aggregated driving inputs; rendering
 * reads the pad geometry to draw. No SDL or game dependencies, so the
 * behavior is unit-testable off device.
 *
 * Two modes:
 *  - TOUCH_MODE_FLICKS: one thumb has two arrow keys with a line between them, the other rests for gas (FlickLever.h).
 *  - TOUCH_MODE_SECTORS (the standard): one thumb only steers, dragged left
 *    or right from wherever it lands; up and down mean nothing. For the
 *    other thumb the gas, on for as long as it is down, and four sectors
 *    around where it landed: down only the brake, left gas and brake, right
 *    gas and handbrake, up only the handbrake. On or off, no aiming.
 *  - TOUCH_MODE_FLOATING: two rails that anchor where the thumbs land.
 *    The steering thumb steers left/right and brakes when pulled down. The
 *    pedal thumb accelerates up, brakes down and pulls the handbrake
 *    sideways, either way. So steering, throttle, brake and handbrake all
 *    work at the same time.
 *  - TOUCH_MODE_CLASSIC: fixed pads mirroring the traditional layout
 *    (steering pad, accelerate/brake buttons, handbrake button), retained
 *    as a selectable alternative.
 *
 * Settled semantics:
 *  - steering alone and the sectors: the owner's design, 2026-12-24, after
 *    finding two directions on both rails difficult. A steering wheel to
 *    turn round was tried the same day and dropped: it was reached for;
 *  - the rails' layout (user, 2026-12-24, after driving on an iPad; it
 *    replaces the driving circle that did everything and the brake circle);
 *    drawn as a rail along the main direction with an arrow on the knob for
 *    the other one, steering with the right thumb unless chosen otherwise;
 *  - brake is available on BOTH pads and the brake inputs aggregate:
 *    releasing one pointer never cancels another pointer's brake (only the
 *    last release ends braking);
 *  - all four inputs (steer, accelerate, brake, handbrake) combine freely;
 *  - the layout mirrors for left-handed use;
 *  - the classic pads stay available as a selectable mode;
 *  - steering, throttle and brake are gradual with a small dead zone;
 *    steering is gentle at first and grows all the way to lock (levelling
 *    off there was tried and felt dead, user, 2026-12-24);
 *  - a pad stays where the thumb landed until it lifts (user, 2026-12-24:
 *    one that followed a sliding thumb spoiled the muscle memory);
 *  - small pause and camera buttons sit in the picture's top corners, gear
 *    buttons beside the pedal thumb with a manual gearbox.
 *
 * NOT settled (user-owned design choices): every size/threshold in
 * TouchConfig is a placeholder default pending the user's design, and so
 * is multi-pointer steering ownership (currently: the most recent driving
 * pointer steers). Do not read these as final.
 */
#ifndef OPENCMR2_TOUCH_LAYOUT_H
#define OPENCMR2_TOUCH_LAYOUT_H

#include "FlickLever.h"

enum TouchMode {
    TOUCH_MODE_CLASSIC,
    TOUCH_MODE_FLOATING,
    TOUCH_MODE_SECTORS,
    TOUCH_MODE_FLICKS,
};

enum TouchHand {
    TOUCH_HAND_RIGHT,
    TOUCH_HAND_LEFT,
};

struct TouchConfig {
    TouchMode mode = TOUCH_MODE_FLOATING;
    TouchHand hand = TOUCH_HAND_RIGHT;

    // Fractions of the window's short edge on both axes, so a millimetre
    // counts the same either way: 0.0064 is 1 mm on an 11-inch iPad.
    float circleRadius = 0.09f;         // size of the drawn pad, floating mode
    float steerFullDeflection = 0.114f; // |dx| for full steering lock (17.5 mm)
    float steerDeadZone = 0.006f;       // |dx| that does not steer yet (1 mm)
    float steerGentle = 2.2f;           // 1 = evenly; more = gentler at first and stronger at the end (input.touch_curve)
    float steerBrakeDeadZone = 0.028f;  // steering thumb: a sweeping thumb drops a few mm without braking
    float driveFullDeflection = 0.055f; // |dy| for full accelerate/brake beyond the dead zone's edge
    float driveDeadZone = 0.008f;       // pedal thumb: |dy| that neither accelerates nor brakes yet
    float handbrakeOn = 0.045f;         // pedal thumb: |dx| that pulls the handbrake (7 mm)...
    float handbrakeOff = 0.028f;        // ...and that lets it go again
    // Shown here before the first touch, from the picture's side and bottom: the steering just above the rev counter.
    float padInset = 0.215f, pedalRaise = 0.42f, steerRaise = 0.30f;
    float sectorIn = 0.055f;            // pedal thumb: this far out a sector begins (9 mm)...
    float sectorOut = 0.043f;           // ...and this near the middle it is only gas again
    float sectorStick = 8.0f;           // degrees past a border before the next sector takes over

    // Flicks mode (FlickLever.h). The steering thumb's half of the screen follows `hand`.
    float millimetre = 0.0064f;         // in short edges
    float keysLine = 31.0f;             // mm from the edge of the screen to the line between the arrow keys: where the owner's thumb lands
    float keysFull = 18.0f;             // mm from that line for all the turn the speed allows (input.touch_travel)
    float brakeGasMs = 600.0f;          // the brake leaves the gas on for so long: with keys the owner never lets go for a short one

    float buttonRadius = 0.045f;       // drawn pause/camera/gear buttons
    float buttonReach = 0.065f;        // how near a touch must land to press one
    bool buttons = false;              // pause and camera buttons shown
};

// Aggregated driving inputs from all live pointers.
struct TouchInput {
    float steer = 0.0f;      // -1 left .. +1 right
    float accelerate = 0.0f; // 0..1
    float brake = 0.0f;      // 0..1 (see the aggregation invariant above)
    bool handbrake = false;
    bool pause = false, camera = false, gearUp = false, gearDown = false;
};

// What a renderer draws for one active or anchored pad.
struct TouchPad {
    bool active = false;
    float anchorX = 0.0f, anchorY = 0.0f;
    float currentX = 0.0f, currentY = 0.0f;
    float radius = 0.0f;
    float travel = 0.0f; // from the middle to full along the pad's rail, in short edges
    int sector = 0;      // sectors mode's pedals: TouchControls::Sector
    float cross = 0.0f;  // the other direction in use: steering thumb's brake 0..1, handbrake -1 left or +1 right
};

class TouchControls {
public:
    explicit TouchControls(const TouchConfig &config = TouchConfig()) { m_config = config; }

    const TouchConfig &Config() const { return m_config; }
    void SetConfig(const TouchConfig &config); // re-anchors nothing; live pointers keep their anchors

    // The window's size, and the picture's edges in normalized window
    // coordinates: the buttons stay on the picture, not in its black bars.
    void SetScreen(float width, float height, float x0, float y0, float x1, float y1);
    void SetGears(bool manual) { m_gears = manual; }
    bool HasPointers() const;

    // Milliseconds, before the pointer calls and Input(): the flicks go by speed.
    void SetTime(double ms);
    void PointerDown(int id, float x, float y);
    void PointerMove(int id, float x, float y);
    void PointerUp(int id);

    TouchInput Input() const;

    // Rendering support: the steering pad, the pedal pad (floating mode) or
    // the fixed classic pads. Inactive pads return active == false.
    TouchPad DrivePad() const;
    TouchPad PedalPad() const;

    // Sectors mode. Both pads are shown always, held or not, at the place of
    // the last touch: a helper that is where the thumb goes anyway.
    enum Sector { SECTOR_GAS, SECTOR_BRAKE, SECTOR_GAS_BRAKE, SECTOR_HANDBRAKE, SECTOR_GAS_HANDBRAKE };
    TouchPad SteerPad() const;
    // Called for each frame the pads are drawn in: the place they stay at is
    // that of a thumb held down for a moment, not of a tap that skips a
    // loading screen or the look round before the start.
    static const int kHoldFrames = 20;
    void RememberPlaces();
    // Takes over where the other's pads were touched last.
    void KeepPlaces(const TouchControls &other);
    TouchPad SectorPad() const;
    // Flicks mode, side 0 left and 1 right. The steering thumb's has FLICK_STEER and cross = the turn, -1..1;
    // the other's says what it does now.
    enum FlickLight { FLICK_BRAKE = 1, FLICK_HANDBRAKE = 2, FLICK_GAS = 4, FLICK_STEER = 8 };
    TouchPad FlickPad(int side) const;

    // Fixed classic-mode regions in normalized window coordinates (already
    // mirrored for the configured hand), each with its pressed state and
    // the pressing pointer's live position when held. Placeholder geometry
    // pending the settled design. Returns the region count (4) or 0 in
    // floating mode.
    struct TouchRegion {
        float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
        int role = 0; // matches the input roles: 1 steering pad, 3 accelerate, 4 brake, 5 handbrake
        bool pressed = false;
        float pressX = 0.0f, pressY = 0.0f;
    };
    int ClassicRegions(TouchRegion out[4]) const;

    // The small round buttons shown now: centers in normalized window
    // coordinates, radius in fractions of the short edge.
    enum Button { BUTTON_PAUSE, BUTTON_CAMERA, BUTTON_GEAR_UP, BUTTON_GEAR_DOWN, BUTTON_COUNT };
    struct ButtonView {
        Button button = BUTTON_PAUSE;
        float x = 0.0f, y = 0.0f, radius = 0.0f;
        bool pressed = false;
    };
    int Buttons(ButtonView out[BUTTON_COUNT]) const;

private:
    enum Role {
        ROLE_NONE,
        ROLE_DRIVE,          // floating steering rail; steering pad in classic mode
        ROLE_PEDALS,         // floating accelerate/brake/handbrake rail
        ROLE_BUTTON_ACCEL,   // classic fixed buttons
        ROLE_BUTTON_BRAKE,
        ROLE_BUTTON_HANDBRAKE,
        ROLE_STEER,          // sectors mode: steers and nothing else
        ROLE_SECTORS,
        ROLE_FLICK_LEFT,     // flicks mode: either half of the screen
        ROLE_FLICK_RIGHT,
        ROLE_FIRST_SMALL_BUTTON, // + Button
    };

    struct Pointer {
        int id = -1;
        Role role = ROLE_NONE;
        int sequence = 0;             // touch-down order; steering ownership placeholder
        float anchorX = 0.0f, anchorY = 0.0f;
        float x = 0.0f, y = 0.0f;
        bool handbrake = false;
        int sector = SECTOR_GAS;
        int frames = 0;               // drawn while it was down
    };

    Role RoleFor(float x, float y) const;
    void UpdateHandbrake(Pointer &p) const;
    void UpdateSector(Pointer &p) const;
    struct Flicks { float turn = 0.0f; bool gas = false, brake = false, handbrake = false; };   // turn: -1..1
    int FlickSteerSide() const { return m_config.hand == TOUCH_HAND_LEFT ? 1 : 0; }
    Flicks ReadFlicks() const;
    float Steering(float amount) const; // 0..1 of the way to full lock, either sign
    const Pointer *Newest(Role role) const;

    TouchConfig m_config;
    Pointer m_pointers[8];
    int m_nextSequence = 1;
    bool m_gears = false;
    // Where each thumb landed last.
    struct Place { bool seen = false; float x = 0.0f, y = 0.0f; } m_steerPlace, m_pedalPlace;
    struct FlickThumb { bool held = false; float y = 0.60f; } m_flick[2];
    ThumbKeys m_wheel;
    FlickPedal m_pedal;
    void LandFlick(int side, float x, float y);
    double m_ms = 0.0;
    // The line between the arrow keys, and how far right of it a thumb is. By the screen, not the picture: that is where hands hold it.
    float KeysLine() const { const float in = m_config.keysLine * m_config.millimetre / m_unitsX; return FlickSteerSide() == 0 ? in : 1.0f - in; }
    float KeysMm(float x) const { return (x - KeysLine()) * m_unitsX / m_config.millimetre; }
    float UpMm(float y) const { return -y * m_unitsY / m_config.millimetre; }
    // Window sides in short edges, and the picture inside the window.
    float m_unitsX = 1.0f, m_unitsY = 1.0f;
    float m_x0 = 0.0f, m_y0 = 0.0f, m_x1 = 1.0f, m_y1 = 1.0f;
};

#endif // OPENCMR2_TOUCH_LAYOUT_H
