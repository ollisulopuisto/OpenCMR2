#include "TouchLayout.h"

#include <cstddef>

namespace {

float Clamp01(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }
float ClampSym(float v, float limit) { return v < -limit ? -limit : v > limit ? limit : v; }

// 0 inside the dead zone, then evenly up to 1 at full deflection.
float Gradual(float v, float dead, float full)
{
    float size = v < 0.0f ? -v : v;
    if (size <= dead || full <= dead)
        return 0.0f;
    float amount = Clamp01((size - dead) / (full - dead));
    return v < 0.0f ? -amount : amount;
}

bool InRect(float x, float y, float x0, float y0, float x1, float y1)
{
    return x >= x0 && x < x1 && y >= y0 && y < y1;
}

} // namespace

void TouchControls::SetConfig(const TouchConfig &config)
{
    m_config = config;
}

void TouchControls::SetScreen(float width, float height, float x0, float y0, float x1, float y1)
{
    if (width <= 0.0f || height <= 0.0f || x1 <= x0 || y1 <= y0)
        return;
    float edge = width < height ? width : height;
    m_unitsX = width / edge;
    m_unitsY = height / edge;
    m_x0 = x0;
    m_y0 = y0;
    m_x1 = x1;
    m_y1 = y1;
}

bool TouchControls::HasPointers() const
{
    for (const Pointer &p : m_pointers)
        if (p.id != -1)
            return true;
    return false;
}

int TouchControls::Buttons(ButtonView out[BUTTON_COUNT]) const
{
    if (!m_config.buttons || out == NULL)
        return 0;
    // Pause above the steering thumb and camera above the pedal one, in the
    // corners; the gears in reach of the pedal thumb.
    float inset = m_config.buttonReach;
    float left = m_x0 + inset / m_unitsX, right = m_x1 - inset / m_unitsX;
    float top = m_y0 + inset / m_unitsY;
    if (m_config.hand == TOUCH_HAND_LEFT) {
        float swap = left;
        left = right;
        right = swap;
    }
    float step = 2.0f * m_config.buttonReach / m_unitsY;
    const ButtonView all[BUTTON_COUNT] = {
        {BUTTON_PAUSE, left, top, m_config.buttonRadius, false},
        {BUTTON_CAMERA, right, top, m_config.buttonRadius, false},
        {BUTTON_GEAR_UP, right, top + 2.0f * step, m_config.buttonRadius, false},
        {BUTTON_GEAR_DOWN, right, top + 3.0f * step, m_config.buttonRadius, false},
    };
    int count = m_gears ? BUTTON_COUNT : BUTTON_GEAR_UP;
    for (int i = 0; i < count; i++) {
        out[i] = all[i];
        out[i].pressed = Newest((Role)(ROLE_FIRST_SMALL_BUTTON + i)) != NULL;
    }
    return count;
}

TouchControls::Role TouchControls::RoleFor(float x, float y) const
{
    ButtonView buttons[BUTTON_COUNT];
    int count = Buttons(buttons);
    for (int i = 0; i < count; i++) {
        float dx = (x - buttons[i].x) * m_unitsX, dy = (y - buttons[i].y) * m_unitsY;
        if (dx * dx + dy * dy <= m_config.buttonReach * m_config.buttonReach)
            return (Role)(ROLE_FIRST_SMALL_BUTTON + buttons[i].button);
    }
    if (m_config.mode == TOUCH_MODE_FLOATING) {
        // The screen halves pick the circle, mirrored for left-handed use.
        bool leftHalf = x < 0.5f;
        if (m_config.hand == TOUCH_HAND_LEFT)
            leftHalf = !leftHalf;
        return leftHalf ? ROLE_DRIVE : ROLE_PEDALS;
    }
    // Classic fixed pads (placeholder regions pending the settled design):
    // steering pad on the driving side's lower half, accelerate/brake/
    // handbrake buttons on the other side, mirrored by handedness.
    TouchRegion regions[4];
    ClassicRegions(regions);
    for (const TouchRegion &r : regions)
        if (InRect(x, y, r.x0, r.y0, r.x1, r.y1))
            return (Role)r.role;
    return ROLE_NONE;
}

// Right-handed fixed layout; left-handed mirrors x. The ordering matches
// Role: steering pad, accelerate, brake, handbrake.
static const TouchControls::TouchRegion kClassicRight[4] = {
    {0.0f, 0.5f, 0.5f, 1.0f, 1, false, 0.0f, 0.0f},
    {0.5f, 0.08f, 1.0f, 0.38f, 3, false, 0.0f, 0.0f},
    {0.66f, 0.42f, 1.0f, 0.72f, 4, false, 0.0f, 0.0f},
    {0.5f, 0.42f, 0.66f, 0.72f, 5, false, 0.0f, 0.0f},
};

int TouchControls::ClassicRegions(TouchRegion out[4]) const
{
    if (m_config.mode != TOUCH_MODE_CLASSIC || out == NULL)
        return 0;
    bool mirror = m_config.hand == TOUCH_HAND_LEFT;
    for (int i = 0; i < 4; i++) {
        TouchRegion r = kClassicRight[i];
        if (mirror) {
            float x0 = r.x0;
            r.x0 = 1.0f - r.x1;
            r.x1 = 1.0f - x0;
        }
        const Pointer *p = Newest((Role)r.role);
        if (p != NULL) {
            r.pressed = true;
            r.pressX = p->x;
            r.pressY = p->y;
        }
        out[i] = r;
    }
    return 4;
}

void TouchControls::PointerDown(int id, float x, float y)
{
    Pointer *slot = NULL;
    for (Pointer &p : m_pointers) {
        if (p.id == id)
            return; // a platform repeating a down for a live pointer: ignore
        if (slot == NULL && p.id == -1)
            slot = &p;
    }
    if (slot == NULL)
        return;
    slot->id = id;
    slot->sequence = m_nextSequence++;
    slot->anchorX = x;
    slot->anchorY = y;
    slot->x = x;
    slot->y = y;
    slot->handbrake = false;
    slot->role = RoleFor(x, y);
}

void TouchControls::PointerMove(int id, float x, float y)
{
    for (Pointer &p : m_pointers) {
        if (p.id != id)
            continue;
        p.x = x;
        p.y = y;
        if (p.role == ROLE_DRIVE || p.role == ROLE_PEDALS)
            FollowThumb(p);
        return;
    }
}

void TouchControls::PointerUp(int id)
{
    for (Pointer &p : m_pointers) {
        if (p.id != id)
            continue;
        p.id = -1;
        p.role = ROLE_NONE;
        p.handbrake = false;
        return;
    }
}

// Past full deflection the circle comes along, each axis on its own: turning
// back works at once, however far the thumb slid.
void TouchControls::FollowThumb(Pointer &p) const
{
    float dx = (p.x - p.anchorX) * m_unitsX, dy = (p.y - p.anchorY) * m_unitsY;
    if (p.role == ROLE_DRIVE) {
        dx = ClampSym(dx, m_config.steerFullDeflection);
        // Up means nothing to this thumb, so the brake starts from its highest point.
        float full = m_config.steerBrakeDeadZone + m_config.driveFullDeflection;
        dy = dy < 0.0f ? 0.0f : dy > full ? full : dy;
    } else {
        dy = ClampSym(dy, m_config.driveDeadZone + m_config.driveFullDeflection);
        float size = dx < 0.0f ? -dx : dx;
        if (size >= m_config.handbrakeOn)
            p.handbrake = true;
        else if (size <= m_config.handbrakeOff)
            p.handbrake = false;
        dx = ClampSym(dx, m_config.handbrakeOn);
    }
    p.anchorX = p.x - dx / m_unitsX;
    if (m_config.mode == TOUCH_MODE_FLOATING)
        p.anchorY = p.y - dy / m_unitsY;
}

const TouchControls::Pointer *TouchControls::Newest(Role role) const
{
    const Pointer *found = NULL;
    for (const Pointer &p : m_pointers)
        if (p.id != -1 && p.role == role && (found == NULL || p.sequence > found->sequence))
            found = &p;
    return found;
}

TouchInput TouchControls::Input() const
{
    TouchInput out;
    // Steering ownership: the most recent steering pointer (placeholder,
    // unsettled design). Accelerate/brake/handbrake aggregate across every
    // pointer: a held brake keeps braking while ANY pointer holds it, so
    // releasing one brake source never cancels another (settled invariant).
    const Pointer *driver = Newest(ROLE_DRIVE);
    if (driver != NULL) {
        float dx = (driver->x - driver->anchorX) * m_unitsX;
        float x = Gradual(dx, m_config.steerDeadZone, m_config.steerFullDeflection);
        // Finer around the middle, still the full lock at the end.
        out.steer = x * (1.0f - m_config.steerEase + m_config.steerEase * (x < 0.0f ? -x : x));
    }
    for (const Pointer &p : m_pointers) {
        if (p.id == -1)
            continue;
        switch (p.role) {
        case ROLE_DRIVE:
        case ROLE_PEDALS: {
            if (m_config.mode != TOUCH_MODE_FLOATING)
                break;
            float dead = p.role == ROLE_DRIVE ? m_config.steerBrakeDeadZone : m_config.driveDeadZone;
            float dy = Gradual((p.y - p.anchorY) * m_unitsY, dead, dead + m_config.driveFullDeflection);
            if (dy > out.brake)
                out.brake = dy;
            if (p.role == ROLE_PEDALS) {
                if (-dy > out.accelerate)
                    out.accelerate = -dy;
                out.handbrake = out.handbrake || p.handbrake;
            }
            break;
        }
        case ROLE_BUTTON_ACCEL:
            out.accelerate = 1.0f;
            break;
        case ROLE_BUTTON_BRAKE:
            out.brake = 1.0f;
            break;
        case ROLE_BUTTON_HANDBRAKE:
            out.handbrake = true;
            break;
        default:
            break;
        }
        switch ((int)p.role - ROLE_FIRST_SMALL_BUTTON) {
        case BUTTON_PAUSE: out.pause = true; break;
        case BUTTON_CAMERA: out.camera = true; break;
        case BUTTON_GEAR_UP: out.gearUp = true; break;
        case BUTTON_GEAR_DOWN: out.gearDown = true; break;
        default: break;
        }
    }
    return out;
}

TouchPad TouchControls::DrivePad() const
{
    TouchPad pad;
    const Pointer *p = Newest(ROLE_DRIVE);
    if (p != NULL) {
        pad.active = true;
        pad.anchorX = p->anchorX;
        pad.anchorY = p->anchorY;
        pad.currentX = p->x;
        pad.currentY = p->y;
        pad.radius = m_config.circleRadius;
        pad.travel = m_config.steerFullDeflection;
        pad.cross = Gradual((p->y - p->anchorY) * m_unitsY, m_config.steerBrakeDeadZone,
                            m_config.steerBrakeDeadZone + m_config.driveFullDeflection);
        if (pad.cross < 0.0f)
            pad.cross = 0.0f;
    }
    return pad;
}

TouchPad TouchControls::PedalPad() const
{
    TouchPad pad;
    const Pointer *p = Newest(ROLE_PEDALS);
    if (p != NULL) {
        pad.active = true;
        pad.anchorX = p->anchorX;
        pad.anchorY = p->anchorY;
        pad.currentX = p->x;
        pad.currentY = p->y;
        pad.radius = m_config.circleRadius;
        pad.travel = m_config.driveDeadZone + m_config.driveFullDeflection;
        pad.cross = !p->handbrake ? 0.0f : p->x < p->anchorX ? -1.0f : 1.0f;
    }
    return pad;
}
