#include "TouchLayout.h"

#include <cstddef>
#include <math.h>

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
    if (m_config.mode != TOUCH_MODE_CLASSIC) {
        // The screen halves pick the circle, mirrored for left-handed use.
        bool leftHalf = x < 0.5f;
        if (m_config.hand == TOUCH_HAND_LEFT)
            leftHalf = !leftHalf;
        if (m_config.mode == TOUCH_MODE_WHEEL)
            return leftHalf ? ROLE_WHEEL : ROLE_SECTORS;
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
    slot->turned = 0.0f;
    slot->sector = SECTOR_GAS;
    slot->role = RoleFor(x, y);
    if (slot->role == ROLE_SECTORS) {
        m_pedalsSeen = true;
        m_pedalX = x;
        m_pedalY = y;
    }
}

void TouchControls::PointerMove(int id, float x, float y)
{
    for (Pointer &p : m_pointers) {
        if (p.id != id)
            continue;
        if (p.role == ROLE_WHEEL)
            TurnWheel(p, x, y);
        p.x = x;
        p.y = y;
        if (p.role == ROLE_PEDALS)
            UpdateHandbrake(p);
        else if (p.role == ROLE_SECTORS)
            UpdateSector(p);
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

// The pad stays where the thumb landed. The handbrake lets go a little nearer than it came on, so it does not flutter.
void TouchControls::UpdateHandbrake(Pointer &p) const
{
    float dx = (p.x - p.anchorX) * m_unitsX, size = dx < 0.0f ? -dx : dx;
    if (size >= m_config.handbrakeOn)
        p.handbrake = true;
    else if (size <= m_config.handbrakeOff)
        p.handbrake = false;
}

void TouchControls::WheelMiddle(float *x, float *y) const
{
    float inset = m_config.wheelInset / m_unitsX;
    // The steering thumb is the left one in the right-handed layout.
    *x = m_config.hand == TOUCH_HAND_RIGHT ? m_x0 + inset : m_x1 - inset;
    *y = m_y1 - m_config.wheelRaise / m_unitsY;
}

// Turned by the way the thumb goes round the middle. Out at the rim that is
// the angle itself, so a place on the screen is a place of the wheel; close
// to the middle, where a millimetre is a large angle, it counts for less.
void TouchControls::TurnWheel(Pointer &p, float x, float y) const
{
    float mx, my;
    WheelMiddle(&mx, &my);
    float ax = (p.x - mx) * m_unitsX, ay = (p.y - my) * m_unitsY;
    float bx = (x - mx) * m_unitsX, by = (y - my) * m_unitsY;
    float degrees = atan2f(ax * by - ay * bx, ax * bx + ay * by) * 57.29578f;
    float a = ax * ax + ay * ay, b = bx * bx + by * by, near = a < b ? a : b;
    float firm = 0.5f * m_config.wheelRadius;
    if (near < firm * firm)
        degrees *= near / (firm * firm);
    p.turned = ClampSym(p.turned + degrees, 180.0f);
}

void TouchControls::UpdateSector(Pointer &p) const
{
    float dx = (p.x - p.anchorX) * m_unitsX, dy = (p.y - p.anchorY) * m_unitsY;
    float distance = sqrtf(dx * dx + dy * dy);
    if (distance < (p.sector == SECTOR_GAS ? m_config.sectorIn : m_config.sectorOut)) {
        p.sector = SECTOR_GAS;
        return;
    }
    // Each sector's middle, and how far from it the thumb is.
    static const struct { Sector sector; float x, y; } middles[4] = {
        {SECTOR_BRAKE, 0.0f, 1.0f}, {SECTOR_GAS_BRAKE, -1.0f, 0.0f},
        {SECTOR_HANDBRAKE, 0.0f, -1.0f}, {SECTOR_GAS_HANDBRAKE, 1.0f, 0.0f}};
    float stay = cosf((45.0f + m_config.sectorStick) / 57.29578f);
    int best = 0;
    for (int i = 0; i < 4; i++) {
        float along = (dx * middles[i].x + dy * middles[i].y) / distance;
        if (middles[i].sector == p.sector && along >= stay)
            return;
        if (along > (dx * middles[best].x + dy * middles[best].y) / distance)
            best = i;
    }
    p.sector = middles[best].sector;
}

// Little at first, most in the middle, little again towards full lock.
float TouchControls::Steering(float amount) const
{
    float t = powf(Clamp01(amount < 0.0f ? -amount : amount), m_config.steerGentle);
    t = t * t * (3.0f - 2.0f * t);
    return amount < 0.0f ? -t : t;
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
        out.steer = Steering(Gradual(dx, m_config.steerDeadZone, m_config.steerFullDeflection));
    }
    if (const Pointer *wheel = Newest(ROLE_WHEEL))
        out.steer = Steering(Gradual(wheel->turned, m_config.wheelDead, m_config.wheelFull));
    for (const Pointer &p : m_pointers) {
        if (p.id == -1)
            continue;
        switch (p.role) {
        case ROLE_SECTORS:
            if (p.sector == SECTOR_GAS || p.sector == SECTOR_GAS_BRAKE || p.sector == SECTOR_GAS_HANDBRAKE)
                out.accelerate = 1.0f;
            if (p.sector == SECTOR_BRAKE || p.sector == SECTOR_GAS_BRAKE)
                out.brake = 1.0f;
            if (p.sector == SECTOR_HANDBRAKE || p.sector == SECTOR_GAS_HANDBRAKE)
                out.handbrake = true;
            break;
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

TouchPad TouchControls::WheelPad() const
{
    TouchPad pad;
    WheelMiddle(&pad.anchorX, &pad.anchorY);
    pad.currentX = pad.anchorX;
    pad.currentY = pad.anchorY;
    pad.radius = m_config.wheelRadius;
    if (const Pointer *p = Newest(ROLE_WHEEL)) {
        pad.active = true;
        pad.currentX = p->x;
        pad.currentY = p->y;
        pad.angle = ClampSym(p->turned, m_config.wheelFull);
    }
    return pad;
}

TouchPad TouchControls::SectorPad() const
{
    TouchPad pad;
    pad.radius = 0.15f;
    pad.travel = m_config.sectorIn;
    const Pointer *p = Newest(ROLE_SECTORS);
    pad.active = p != NULL;
    if (m_pedalsSeen) {
        pad.anchorX = m_pedalX;
        pad.anchorY = m_pedalY;
    } else {
        float inset = m_config.wheelInset / m_unitsX;
        pad.anchorX = m_config.hand == TOUCH_HAND_RIGHT ? m_x1 - inset : m_x0 + inset;
        pad.anchorY = m_y1 - m_config.wheelRaise / m_unitsY;
    }
    pad.currentX = p != NULL ? p->x : pad.anchorX;
    pad.currentY = p != NULL ? p->y : pad.anchorY;
    pad.sector = p != NULL ? p->sector : SECTOR_GAS;
    return pad;
}
