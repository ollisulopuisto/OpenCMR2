# iOS touch navigation

Menus follow the approved touch sketch; driving follows the layout agreed on 23 December 2026.

- A completed single tap inside the game picture skips the current movie.
- In menus, tap accepts the highlighted item, not the row under the finger.
- Finger right-to-left sends Right; left-to-right sends Left.
- Finger top-to-bottom sends Up; bottom-to-top sends Down.
- A stationary two-finger tap sends Escape only after both fingers lift.
- Two-finger swipes, three fingers, resting taps over 700 ms and ambiguous small drags do nothing.
- One swipe sends one step, on release, using its first qualifying dominant axis. Kept down for
  350 ms more it holds that direction instead, so sliders and long lists keep moving.
- A gesture must start on the picture; it may end in a black bar.
- Fresh input is required across movie/context/menu transitions. Focus loss resets lost fingers.
- Driving pads are hidden and inactive in iOS menus/movies. See Driving below.
- Android retains its existing Kotlin overlay; desktop keyboard/controller input is unchanged.

The first thresholds are provisional: tap travel is at most 2.5% of the short window edge;
swipe travel starts at 8%; both use physical window proportions, not unequal normalized axes.

## Driving

- Left thumb: steering sideways, throttle up, brake down. Right thumb: brake down, handbrake up,
  both far down. Handedness mirrors everything.
- Steering, throttle and brake are gradual, read as a gamepad's stick (smoothed steering too). Dead
  zone 2-3 mm; full deflection just inside the drawn circle. Distances count the same on both axes.
- The driving circle follows a thumb that slides past its edge, so turning back works at once.
- Pause (what Escape gives) top left, camera top right; in a replay the camera button cycles the
  replay cameras. Gear up/down below the camera, only with the manual gearbox. No look back yet.
- `input.touch_buttons` auto/on/off; auto shows the small buttons on iPhone and iPad only.

## Verification and remaining device trial

Host checks exercise pure gestures and the actual Menu.cpp machine for a language-style
vertical menu, confirm, Back and horizontal slider steps. The existing driving-layout
regression suite still passes. Source syntax checks cover the iOS-gated input path using
SDL 3.4.18 headers, the platform event pump, menu and movie/context source.

These are not an Apple SDK build, a simulator run, or an iPad run. The new app's pixels,
keyboard interaction, tap thresholds, two-finger timing, pause menus and movie-to-menu
carryover still need the real iPad. There are no new on-screen buttons or menu artwork
in this first pass; the sketch's labels describe gestures rather than a replacement menu.

The PR is stacked on the iOS platform-prep branch (#359), which must land first. Preserve
local Xcode Team and bundle ID, and do not delete the app or its Documents/Data during
this trial. Regenerating the project can overwrite manual signing edits.
