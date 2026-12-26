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
        if (m_config.mode == TOUCH_MODE_FLICKS)
            return x < 0.5f ? ROLE_FLICK_LEFT : ROLE_FLICK_RIGHT;
        // The screen halves pick the circle, mirrored for left-handed use.
        bool leftHalf = x < 0.5f;
        if (m_config.hand == TOUCH_HAND_LEFT)
            leftHalf = !leftHalf;
        if (m_config.mode == TOUCH_MODE_SECTORS)
            return leftHalf ? ROLE_STEER : ROLE_SECTORS;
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
    slot->sector = SECTOR_GAS;
    slot->frames = 0;
    slot->role = RoleFor(x, y);
    if (slot->role == ROLE_FLICK_LEFT || slot->role == ROLE_FLICK_RIGHT) {
        const int side = slot->role - ROLE_FLICK_LEFT;
        FlickThumb &thumb = m_flick[side];
        if (!thumb.held && m_ms - thumb.liftedMs > m_config.regripMs)
            side == FlickSteerSide() ? m_wheel.Reset() : m_pedal.Reset();
        LandFlick(side, x, y);                  // carries on from what it was, wherever the thumb lands
        thumb.held = true;
        thumb.y = y;
    }
}

void TouchControls::LandFlick(int side, float x, float y)
{
    if (side == FlickSteerSide())
        m_wheel.Land(RightMm(x), m_ms);
    else
        m_pedal.Land(UpMm(y), m_ms);
}

void TouchControls::SetTime(double ms)
{
    m_ms = ms;
    m_wheel.Tick(ms);
}

void TouchControls::PointerMove(int id, float x, float y)
{
    for (Pointer &p : m_pointers) {
        if (p.id != id)
            continue;
        p.x = x;
        p.y = y;
        if (p.role == ROLE_PEDALS)
            UpdateHandbrake(p);
        else if (p.role == ROLE_SECTORS)
            UpdateSector(p);
        else if ((p.role == ROLE_FLICK_LEFT || p.role == ROLE_FLICK_RIGHT) && Newest(p.role) == &p)
            p.role - ROLE_FLICK_LEFT == FlickSteerSide() ? m_wheel.Move(RightMm(x), m_ms, m_config.flickLock) : m_pedal.Move(UpMm(y), m_ms);
        return;
    }
}

void TouchControls::PointerUp(int id)
{
    for (Pointer &p : m_pointers) {
        if (p.id != id)
            continue;
        const Role was = p.role;
        p.id = -1;
        p.role = ROLE_NONE;
        if (was == ROLE_FLICK_LEFT || was == ROLE_FLICK_RIGHT) {
            FlickThumb &thumb = m_flick[was - ROLE_FLICK_LEFT];
            const Pointer *other = Newest(was);
            thumb.held = other != NULL;
            thumb.liftedMs = m_ms;
            if (other != NULL)
                LandFlick(was - ROLE_FLICK_LEFT, other->x, other->y);
        }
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

// Little at first, then more and more all the way to full lock.
float TouchControls::Steering(float amount) const
{
    float t = powf(Clamp01(amount < 0.0f ? -amount : amount), m_config.steerGentle);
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

// What the thumbs do now: a lifted one's stays while it may be taking a new grip. After that the wheel straightens and the gas goes.
TouchControls::Flicks TouchControls::ReadFlicks() const
{
    auto gone = [&](int side) { return m_flick[side].held ? 0.0f : (float)(m_ms - m_flick[side].liftedMs) - m_config.regripMs; };
    Flicks out;
    out.turn = m_wheel.level * Clamp01(1.0f - gone(FlickSteerSide()) / m_config.releaseMs);
    if (gone(1 - FlickSteerSide()) <= 0.0f) {
        out.gas = m_pedal.state == FlickPedal::GAS ||
                  (m_pedal.state == FlickPedal::BRAKE && m_ms - m_pedal.sinceMs < m_config.brakeGasMs);
        out.brake = m_pedal.state == FlickPedal::BRAKE;
        out.handbrake = m_pedal.state == FlickPedal::HANDBRAKE;
    }
    return out;
}

TouchInput TouchControls::Input() const
{
    TouchInput out;
    if (m_config.mode == TOUCH_MODE_FLICKS) {
        const Flicks now = ReadFlicks();
        out.steer = Steering(Gradual(now.turn, FlickLever::kRest, m_config.flickLock));
        out.accelerate = now.gas ? 1.0f : 0.0f;
        out.brake = now.brake ? 1.0f : 0.0f;
        out.handbrake = now.handbrake;
    }
    // Steering ownership: the most recent steering pointer (placeholder,
    // unsettled design). Accelerate/brake/handbrake aggregate across every
    // pointer: a held brake keeps braking while ANY pointer holds it, so
    // releasing one brake source never cancels another (settled invariant).
    const Pointer *driver = Newest(m_config.mode == TOUCH_MODE_SECTORS ? ROLE_STEER : ROLE_DRIVE);
    if (driver != NULL) {
        float dx = (driver->x - driver->anchorX) * m_unitsX;
        out.steer = Steering(Gradual(dx, m_config.steerDeadZone, m_config.steerFullDeflection));
    }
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

void TouchControls::RememberPlaces()
{
    for (Pointer &p : m_pointers) {
        if (p.id == -1 || (p.role != ROLE_STEER && p.role != ROLE_SECTORS) || ++p.frames < kHoldFrames)
            continue;
        (p.role == ROLE_STEER ? m_steerPlace : m_pedalPlace) = Place{true, p.anchorX, p.anchorY};
    }
}

void TouchControls::KeepPlaces(const TouchControls &other)
{
    m_steerPlace = other.m_steerPlace;
    m_pedalPlace = other.m_pedalPlace;
    for (int i = 0; i < 2; i++)
        m_flick[i].y = other.m_flick[i].y;
}

TouchPad TouchControls::SteerPad() const
{
    TouchPad pad;
    pad.radius = m_config.circleRadius;
    pad.travel = m_config.steerFullDeflection;
    const Pointer *p = Newest(ROLE_STEER);
    pad.active = p != NULL;
    float inset = m_config.padInset / m_unitsX;
    pad.anchorX = m_steerPlace.seen ? m_steerPlace.x : m_config.hand == TOUCH_HAND_RIGHT ? m_x0 + inset : m_x1 - inset;
    pad.anchorY = m_steerPlace.seen ? m_steerPlace.y : m_y1 - m_config.steerRaise / m_unitsY;
    if (p != NULL) {
        pad.anchorX = p->anchorX;
        pad.anchorY = p->anchorY;
    }
    // The knob keeps to its rail.
    pad.currentX = p == NULL ? pad.anchorX : p->anchorX + ClampSym((p->x - p->anchorX) * m_unitsX, m_config.steerFullDeflection) / m_unitsX;
    pad.currentY = pad.anchorY;
    return pad;
}

TouchPad TouchControls::SectorPad() const
{
    TouchPad pad;
    pad.radius = 0.15f;
    pad.travel = m_config.sectorIn;
    const Pointer *p = Newest(ROLE_SECTORS);
    pad.active = p != NULL;
    float inset = m_config.padInset / m_unitsX;
    pad.anchorX = m_pedalPlace.seen ? m_pedalPlace.x : m_config.hand == TOUCH_HAND_RIGHT ? m_x1 - inset : m_x0 + inset;
    pad.anchorY = m_pedalPlace.seen ? m_pedalPlace.y : m_y1 - m_config.pedalRaise / m_unitsY;
    if (p != NULL) {
        pad.anchorX = p->anchorX;
        pad.anchorY = p->anchorY;
    }
    pad.currentX = p != NULL ? p->x : pad.anchorX;
    pad.currentY = p != NULL ? p->y : pad.anchorY;
    pad.sector = p != NULL ? p->sector : SECTOR_GAS;
    return pad;
}

TouchPad TouchControls::FlickPad(int side) const
{
    TouchPad pad;
    const FlickThumb &thumb = m_flick[side];
    const Flicks now = ReadFlicks();
    pad.active = thumb.held;
    pad.radius = m_config.circleRadius;
    pad.travel = 0.13f;
    // Near the thumb, not under it, and whole on the picture: the turn above it, the pedals between it and the middle.
    const bool steers = side == FlickSteerSide();
    const float inset = (steers ? 0.20f : 0.33f) / m_unitsX, room = 0.20f / m_unitsY;
    pad.anchorX = pad.currentX = side == 0 ? m_x0 + inset : m_x1 - inset;
    pad.anchorY = fminf(fmaxf(thumb.y - (steers ? 0.20f / m_unitsY : 0.0f), m_y0 + room), m_y1 - room);
    pad.currentY = pad.anchorY;
    if (steers) {
        const float turn = now.turn / m_config.flickLock;
        pad.cross = turn < -1.0f ? -1.0f : turn > 1.0f ? 1.0f : turn;
        pad.sector = FLICK_STEER;
    } else {
        pad.sector = (now.brake ? FLICK_BRAKE : 0) | (now.gas ? FLICK_GAS : 0) | (now.handbrake ? FLICK_HANDBRAKE : 0);
    }
    return pad;
}
