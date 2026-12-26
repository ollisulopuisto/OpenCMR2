/*
 * OpenCMR2 input interface, implemented in src/input on SDL3.
 *
 * Input is read as actions of the two local players: driving actions with
 * an analogue value, and menu actions. Each action is bound to keys,
 * controller buttons, axis halves or hat directions in controls.ini (user
 * directory); every connected device belongs to a player. game/Input.cpp
 * presents the result to the game as the device records it was written for.
 *
 * The raw keyboard stays available for text entry: key codes are
 * DirectInput scan codes (DIK_*), the codes the game stores and names.
 */
#ifndef OPENCMR2_PORT_INPUT_H
#define OPENCMR2_PORT_INPUT_H

#include "port/types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct InputDevice InputDevice;
typedef struct InputEffect InputEffect;

/* Touch: the shared touch controls (src/input/TouchLayout.h). The platform
   layer feeds SDL finger events in normalized window coordinates; the input
   layer merges the resulting driving inputs into the keyboard state the game
   already polls, under the default arrow/Space bindings. type: 0 down,
   1 move, 2 up. */
/* Returns a synthetic key-down for a completed navigation gesture, or 0.
 * Movie taps are events only, never held keyboard state. */
int Input_TouchEvent(int type, long long fingerId, float x, float y);
enum InputTouchContext { INPUT_TOUCH_MENU, INPUT_TOUCH_DRIVING, INPUT_TOUCH_MOVIE };
void Input_SetTouchContext(int context);
int Input_GetTouchContext(void);
void Input_SetTouchMenuPlayer(int player);
void Input_CancelTouchNavigation(void);
void Input_ResetTouchNavigation(void);
/* Shows the gear buttons: player one drives with the manual gearbox. */
void Input_SetTouchGears(BOOL manual);
/* The on-screen camera button is held (a replay cycles its cameras with it). */
BOOL Input_TouchCameraDown(void);
/* A screen with things to tap calls this each frame it is shown. Until then
   and for a moment after, a tap is kept with its place in the picture (0..1)
   instead of pressing Return on whatever is selected. */
void Input_WantTouchTaps(void);
BOOL Input_TakeTouchTap(float *x, float *y);
/* Return, as a tap elsewhere presses it, at the next Input_Update. */
void Input_PressTouchSelect(void);
void Input_SetTouchPicture(int width, int height, BOOL stretch);
/* The movie's rectangle, and the size of the screen it is given in. */
void Input_SetTouchMovieRect(int x, int y, int width, int height, int screenWidth, int screenHeight);

/* Visible touch pads: a pixel-space view of the shared touch layer's pad
 * geometry for the on-screen overlay (src/render/touch_overlay.cpp).
 * Positions and radii are in drawable pixels; the overlay maps them into the
 * frame with Gfx_SetVirtualScreen. Radius uses the smaller window dimension,
 * so radiusX == radiusY on square-pixel displays. */
typedef struct TouchPadView {
    int active;
    int pressed;              /* a live pointer holds this pad */
    int kind;                 /* 0 steering rail, 1 pedal rail,
                                 2 classic steering pad, 3 classic accelerate,
                                 4 classic brake, 5 classic handbrake,
                                 6 pause, 7 camera, 8 gear up, 9 gear down,
                                 10 steering rail without a brake, 11 gas with
                                 its four sectors (both shown always, pressed
                                 while held), 12 one thumb of the flicks */
    float anchorX, anchorY;   /* pad anchor (where the thumb landed); the
                                 region center for the fixed classic pads */
    float currentX, currentY; /* live finger position (center when idle) */
    float radiusX, radiusY;   /* drawn circle radius */
    float travel;             /* kinds 0 and 1: from the middle to full along the rail */
    int sector;               /* kind 11: 0 gas, 1 brake, 2 gas and brake,
                                 3 handbrake, 4 gas and handbrake; kind 12: the
                                 sum of 1 brake, 2 handbrake, 4 gas, or 8 for
                                 the steering thumb */
    float cross;              /* kind 0: brake 0..1; kind 1: handbrake pulled left -1 or right +1;
                                 kind 12: the steering thumb's turn, -1..1 */
} TouchPadView;

/* Nonzero when the shared touch layer feeds driving input (respects the
 * input.touch_controls setting); the overlay draws only then. */
int Input_TouchOverlayActive(void);

/* Re-reads the input.touch_* settings (the frontend touch menu writes them
 * as ints: mode 0 floating/1 classic, handed 0 right/1 left (default: steers with the right thumb), controls
 * 0 auto/1 on/2 off, bar policy 0 clamp/1 hide; the original string values
 * stay accepted). */
void Input_ReloadTouchConfig(void);

/* Fills up to maxPads pad views and the drawable size they are scaled to,
 * and returns the view count: 2 floating pads (drive, brake circle) or the
 * 4 fixed classic regions (always active; pressed tracks held buttons).
 * Classic rings inscribe their region; every size is placeholder geometry
 * pending the settled design. */
int Input_GetTouchPads(TouchPadView *pads, int maxPads, int *windowW, int *windowH);

/* Key codes: DirectInput scan codes (the ones the game names). */
#define INPUT_KEY_ESCAPE 0x01
#define INPUT_KEY_RETURN 0x1C
#define INPUT_KEY_NUMPADENTER 0x9C
#define INPUT_KEY_LSHIFT 0x2A
#define INPUT_KEY_SPACE 0x39
#define INPUT_KEY_RSHIFT 0x36
#define INPUT_KEY_F1 0x3B
#define INPUT_KEY_F2 0x3C
#define INPUT_KEY_F4 0x3E
#define INPUT_KEY_UP 0xC8
#define INPUT_KEY_LEFT 0xCB
#define INPUT_KEY_RIGHT 0xCD
#define INPUT_KEY_DOWN 0xD0

/* ---- players and actions ------------------------------------------------- */

#define INPUT_PLAYERS 2

/* The driving actions come first, in the order of ControllerData's action
   masks (bit 1 << action of a keyboard device). */
enum InputAction {
    INPUT_STEER_LEFT,
    INPUT_STEER_RIGHT,
    INPUT_THROTTLE,
    INPUT_BRAKE,
    INPUT_HANDBRAKE,
    INPUT_SHIFT_UP,
    INPUT_SHIFT_DOWN,
    INPUT_CAMERA,
    INPUT_LOOK_BACK,
    INPUT_PAUSE,
    INPUT_MENU_LEFT,
    INPUT_MENU_RIGHT,
    INPUT_MENU_UP,
    INPUT_MENU_DOWN,
    INPUT_MENU_CONFIRM,
    INPUT_MENU_BACK,
    INPUT_ACTION_COUNT
};

/* Full value of an action: an axis pushed to its saturation, or a key. */
#define INPUT_FULL 0x10000

/* Reads every device once; the values below hold until the next call. */
void Input_Update(void);
/* Local players racing (1 or 2): with one, player 1 also takes the devices
   of player 2. */
void Input_SetLocalPlayers(int count);

/* Value of an action of a player, 0..INPUT_FULL. */
int Input_GetAction(int player, int action);
/* Whether the player steers with an axis rather than keys or buttons, and
   whether the throttle and brake are axes: the last input of each came from
   an axis. */
BOOL Input_IsAnalogSteering(int player);
BOOL Input_IsAnalogPedals(int player);
/* Whether the game eases the steering towards the player's axis rather
   than following it directly: a gamepad's short stick is eased at the car
   setup's steering speed, about as fast as keys turn the wheels; a wheel's
   or joystick's axis is followed directly, as the original did. */
BOOL Input_IsSmoothSteering(int player);
/* Whether the middle of the steering's travel turns less the faster the car goes (StageObject_ShapeThumbstickSteering), full
   travel still being full lock: a gamepad's stick, which is eased as well, and the thumb of the flicks, which is not. */
BOOL Input_IsSteeringShapedBySpeed(int player);
/* Whether a joystick or controller was connected or disconnected since the
   previous call. */
BOOL Input_DevicesChanged(void);
/* The device the game sends a player's force feedback to: the controller
   the player last used, if it has force feedback or rumble (NULL if not).
   Before one is used, a wheel or joystick with force feedback, else a
   gamepad that can rumble; NULL without either. When the player then uses
   another, Input_DevicesChanged reports it, for the menus to set it up. */
InputDevice *Input_GetFeedbackDevice(int player);
/* Rumble of the gamepad the player last used (all of the player's before
   one is used), 0..INPUT_FULL for the low and the high frequency motor,
   scaled by the rumble setting of each. Fades out unless it is set again
   within a quarter of a second. */
void Input_SetRumble(int player, int low, int high);

/* Keyboard keys (DIK_*) of the nine driving actions of the two keyboard
   players, from an older configuration (Controller.rcf): used only while
   controls.ini does not exist yet. */
void Input_ImportKeyboardKeys(int player, const BYTE keys[9]);
/* Writes controls.ini when the bindings changed since it was read. */
void Input_SaveBindings(void);

/* ---- controls pages ------------------------------------------------------- */

/* The bindings the controls pages edit: player 1's keys, player 2's keys,
   gamepads, then each connected joystick or wheel. */
enum InputProfileKind {
    INPUT_PROFILE_KEYBOARD,
    INPUT_PROFILE_KEYBOARD2,
    INPUT_PROFILE_GAMEPAD,
    INPUT_PROFILE_JOYSTICK,
    INPUT_PROFILE_TOUCH         /* Android's on-screen controls: nothing to edit here */
};

enum InputSetting {
    INPUT_SETTING_DEADZONE,     /* percent */
    INPUT_SETTING_CURVE,        /* percent */
    INPUT_SETTING_RUMBLE        /* percent */
};

/* Listed: the touch controls (Android), the keyboard players while a
   physical keyboard is connected, gamepads while one is, then each connected
   joystick or wheel. The touch controls are edited in the launcher: each of
   their buttons shows the action it presses. */
int Input_GetProfileCount(void);
int Input_GetProfileKind(int profile);
/* The profile whose keys or controller gave the last input, -1 before any
   or when it is not listed. */
int Input_GetLastUsedProfile(void);
/* The device's name for a joystick or wheel, in the game's character set. */
const char *Input_GetProfileName(int profile);
/* The inputs bound to an action, named as on the device (A or Cross, a key
   in the keyboard's layout), in the game's character set. */
void Input_GetBindingText(int profile, int action, char *text, int size);
int Input_GetSetting(int profile, int setting);
void Input_SetSetting(int profile, int setting, int value);
void Input_RestoreDefaults(int profile);
/* Waits for the next key, button, axis or hat of the profile's devices and
   binds it to the action; an input bound to another driving action of the
   profile trades places with the action's own. */
void Input_BeginCapture(int profile, int action);
/* 1 once bound, -1 if given up (Escape for a controller, or ten seconds),
   0 while waiting. */
int Input_UpdateCapture(void);
/* Reads controls.ini again, dropping the changes not saved. */
void Input_ReloadBindings(void);

/* ---- raw keyboard and mouse ------------------------------------------------ */

typedef struct InputMouseState {
    LONG lX, lY, lZ;            /* movement since the last read */
    BYTE rgbButtons[8];
} InputMouseState;

InputDevice *Input_OpenKeyboard(void);
InputDevice *Input_OpenMouse(void);
void Input_CloseDevice(InputDevice *device);
/* Mouse capture: exclusive (relative, hidden) or shared. */
void Input_SetMouseExclusive(InputDevice *device, BOOL exclusive);

BOOL Input_ReadKeyboard(InputDevice *device, BYTE keys[256]);
BOOL Input_ReadMouse(InputDevice *device, InputMouseState *state);
/* Whether a key is held right now (GetAsyncKeyState). */
BOOL Input_IsKeyDown(int key);

/* Keyboard auto-repeat of the system, in milliseconds. */
void Input_GetKeyRepeat(DWORD *delay, DWORD *interval);
/* Name of a key (DIK_*) in the current keyboard layout. */
const char *Input_GetKeyName(int key);

/* ---- force feedback --------------------------------------------------------- */

enum InputEffectType {
    INPUT_EFFECT_CONSTANT,
    INPUT_EFFECT_SPRING,
    INPUT_EFFECT_DAMPER,
    INPUT_EFFECT_INERTIA,
    INPUT_EFFECT_FRICTION
};

#define INPUT_EFFECT_INFINITE 0xffffffff
#define INPUT_EFFECT_NO_TRIGGER 0xffffffff

/* DirectInput's DIEFFECT with its type-specific parameters folded in.
   Times in microseconds, levels and gains in 0..10000. */
typedef struct InputEffectParams {
    int type;
    DWORD duration;
    DWORD gain;
    DWORD triggerButton;        /* DIJOFS_BUTTON(n) or INPUT_EFFECT_NO_TRIGGER */
    LONG direction;             /* constant force: polar, hundredths of a degree */
    LONG magnitude;             /* constant force */
    DWORD attackTime, attackLevel, fadeTime, fadeLevel;   /* constant force envelope */
    LONG coefficient;           /* conditions (spring, damper, ...) */
    LONG offset;
    DWORD saturation;
    LONG deadBand;
} InputEffectParams;

/* Effects outlive a disconnection: they do nothing until the device is
   connected again. */
InputEffect *Input_CreateEffect(InputDevice *device, const InputEffectParams *params);
void Input_UpdateEffect(InputEffect *effect, const InputEffectParams *params);
void Input_StartEffect(InputEffect *effect);
BOOL Input_IsEffectPlaying(InputEffect *effect);
void Input_DestroyEffect(InputEffect *effect);
void Input_StopAllEffects(InputDevice *device);
void Input_SetAutocenter(InputDevice *device, BOOL enable);

#ifdef __cplusplus
}
#endif

#endif
