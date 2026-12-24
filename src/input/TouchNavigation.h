// iPad menu gestures. Pure logic; coordinates are normalized window space.
#ifndef OPENCMR2_TOUCH_NAVIGATION_H
#define OPENCMR2_TOUCH_NAVIGATION_H
#include <cmath>
#include <cstdint>
#include <map>

struct TouchPicture {
    int width = 0, height = 0;
    bool stretch = false;
    bool Outside(float x, float y, int windowW, int windowH) const {
        if (stretch || width <= 0 || height <= 0 || windowW <= 0 || windowH <= 0) return false;
        float scaleX = (float)windowW / width, scaleY = (float)windowH / height;
        float scale = scaleX < scaleY ? scaleX : scaleY;
        float marginX = (1.0f - width * scale / windowW) * 0.5f;
        float marginY = (1.0f - height * scale / windowH) * 0.5f;
        return x < marginX || x > 1.0f - marginX || y < marginY || y > 1.0f - marginY;
    }
    // Window fractions to picture fractions: without the black bars.
    void ToPicture(float *x, float *y, int windowW, int windowH) const {
        if (stretch || width <= 0 || height <= 0 || windowW <= 0 || windowH <= 0) return;
        float scaleX = (float)windowW / width, scaleY = (float)windowH / height;
        float scale = scaleX < scaleY ? scaleX : scaleY;
        *x = (*x - 0.5f) * windowW / (width * scale) + 0.5f;
        *y = (*y - 0.5f) * windowH / (height * scale) + 0.5f;
    }
};

struct TouchPictureRect {
    int x = 0, y = 0, width = 0, height = 0;
    // The screen the rectangle is given in; 0 = the picture's own pixels. The
    // game's screen is coarser than the picture on a dense display.
    int screenWidth = 0, screenHeight = 0;
    bool Outside(const TouchPicture &picture, float px, float py, int windowW, int windowH) const {
        if (width <= 0 || height <= 0 || picture.width <= 0 || picture.height <= 0 || windowW <= 0 || windowH <= 0)
            return true; // no presented movie yet
        float sx = (float)windowW / picture.width, sy = (float)windowH / picture.height;
        if (!picture.stretch) sx = sy = sx < sy ? sx : sy;
        float offsetX = (windowW - picture.width * sx) * .5f;
        float offsetY = (windowH - picture.height * sy) * .5f;
        float bx = (px * windowW - offsetX) / sx, by = (py * windowH - offsetY) / sy;
        if (screenWidth > 0 && screenHeight > 0) {
            bx *= (float)screenWidth / picture.width;
            by *= (float)screenHeight / picture.height;
        }
        return bx < x || bx > x + width || by < y || by > y + height;
    }
};

class TouchNavigation {
public:
    enum Action { None, Left, Right, Up, Down, Confirm, Back };
    // A context/page transition cancels the entire current gesture. Keep IDs
    // until they lift so an old finger cannot start a new screen's action.
    void Cancel() { cancelled = !fingers.empty(); }
    void Reset() { fingers.clear(); cancelled = false; }
    Action Event(int type, long long id, float x, float y, uint64_t now, float width, float height, bool outside = false)
    {
        if (type == 0) {
            if (fingers.empty()) {
                cancelled = false;
                moved = false;
                peak = 0;
                repeated = false;
                direction = None;
                started = now;
                fromEdge = x * width <= kEdge * (width < height ? width : height);
            }
            fingers.emplace(id, Finger{x, y});
            if (outside && !(fromEdge && fingers.size() == 1)) cancelled = true;
            outsideStart = outside;
            if ((int)fingers.size() > peak) peak = (int)fingers.size();
            if (peak > 2) cancelled = true;
            return None;
        }
        // Only where a finger lands matters: a swipe may end in a black bar.
        auto found = fingers.find(id);
        if (found == fingers.end()) return None;
        // Physical distance relative to the short edge, not different
        // normalized thresholds on each axis of a landscape iPad.
        float basis = width < height ? width : height;
        if (basis <= 0) { cancelled = true; basis = 1; }
        float dx = (x - found->second.x) * width / basis;
        float dy = (y - found->second.y) * height / basis;
        float distance = std::sqrt(dx * dx + dy * dy);
        if (distance > 0.025f) moved = true;
        if (direction == None && distance >= 0.08f) {
            // Lock the first qualifying dominant axis. Opposite finger
            // direction in all axes, as chosen by Olli for this sketch.
            direction = std::fabs(dx) >= std::fabs(dy)
                ? (dx < 0 ? Right : Left) : (dy < 0 ? Down : Up);
            // From the left edge inwards: back, as elsewhere on an iPad.
            if (fromEdge && direction == Left) direction = Back;
            directionAt = now;
        }
        if (type != 2) return None;
        fingers.erase(found);
        if (!fingers.empty()) return None;
        if (cancelled || now < started || repeated) return None;
        if (peak == 1 && direction != None) return outsideStart && direction != Back ? None : direction; // however slow
        if (now - started > 700 || (outsideStart && peak == 1)) return None;
        if (peak == 2) return moved ? None : Back;
        return moved ? None : Confirm;
    }
    // A swipe whose finger stays down holds its direction, so that sliders
    // and long lists keep moving at the game's own repeat rate.
    Action Held(uint64_t now)
    {
        if (cancelled || peak != 1 || fingers.size() != 1 || direction == None || direction == Back || outsideStart || now < directionAt + 350)
            return None;
        repeated = true;
        return direction;
    }
private:
    static constexpr float kEdge = 0.05f;   // of the short edge: 8 mm on an 11-inch iPad
    struct Finger { float x, y; };
    std::map<long long, Finger> fingers;
    bool cancelled = false, moved = false, repeated = false, fromEdge = false, outsideStart = false;
    int peak = 0;
    Action direction = None;
    uint64_t started = 0, directionAt = 0;
};
#endif
