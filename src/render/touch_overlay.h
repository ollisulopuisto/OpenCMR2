/*
 * Visible on-screen touch pads. Draws the shared touch layer's pad geometry
 * (src/input/TouchLayout.h) as generated ring + thumb-dot sprites, recorded
 * at the end of race frames from Gfx_Present (src/render/gfx_core.cpp), so
 * the pads ride the normal command stream on every backend.
 *
 * All sizes and colours here are placeholder visuals: the settled design
 * owns the final look (see TouchLayout.h's unsettled list). The texture
 * generators are pure functions so the shapes are unit-testable off device.
 */
#ifndef OPENCMR2_TOUCH_OVERLAY_H
#define OPENCMR2_TOUCH_OVERLAY_H

// Ring: transparent inside and outside, a soft opaque band at the rim.
// Dot: soft-edged filled disc. Both write BGRA white pixels; alpha carries
// the shape and vertex colour modulates the draw.
void TouchOverlay_FillRingBGRA(unsigned char *out, int size);
void TouchOverlay_FillDotBGRA(unsigned char *out, int size);

// The floating pads: a rail along the thumb's main direction, and an arrow on the knob for the other one, which works
// wherever the knob is. Rail: twice as wide as high (width = 2 * height), its two round ends side by side; whatever is
// between them is the middle column stretched. pedals: the signs are green at the first end and red at the other.
void TouchOverlay_FillRailBGRA(unsigned char *out, int height, bool pedals);
// A block arrow pointing to the right, filling the square.
void TouchOverlay_FillArrowBGRA(unsigned char *out, int size);

// The steering wheel: rim, three spokes, a red mark at the top. Its rim's middle is at 1 / 1.16 of the half-size.
void TouchOverlay_FillWheelBGRA(unsigned char *out, int size);
// A quarter of a ring, the one to the right of the middle, white with a brighter edge; the inner edge at 0.44 of the half-size.
void TouchOverlay_FillSectorBGRA(unsigned char *out, int size);
// A whole disc with a brighter edge.
void TouchOverlay_FillDiscBGRA(unsigned char *out, int size);

// A small button: a dark see-through disc, so that it shows on snow too, with
// a white sign. icon: 0 pause, 1 camera, 2 gear up, 3 gear down (TouchPadView
// kinds 6 to 9).
void TouchOverlay_FillButtonBGRA(unsigned char *out, int size, int icon);

// Maps a pad from drawable window pixels into offscreen content space
// through the same presentation rect the executor's final blit uses
// (GetPresentationRect over the render size, window pixels, stretch flag).
// Bar policy (PROVISIONAL design assumption, configurable): a finger in the
// letterbox bars still controls - input reads raw window coordinates - and
// the input.touch_bar_policy setting picks the visual: "clamp" (default)
// draws ring and dot at the nearest picture edge; "hide" skips the pad
// while the finger is in a bar. Radii scale with the presentation.
// out = {cx, cy, radiusX, radiusY} in content space; returns nonzero when
// the position was clamped (i.e. the finger is in a bar or off-picture).
int TouchOverlay_MapPadToContent(float px, float py, float rx, float ry, int winW, int winH, int contentW,
                                 int contentH, bool stretch, float out[4]);

// Records this frame's pads into the command stream. Called at the top of
// Present() while the frame's race-world flag still says whether this was a
// driving frame; no-op unless the shared touch layer is active.
void TouchOverlay_RecordFrame(int contentW, int contentH, bool stretch);

#endif // OPENCMR2_TOUCH_OVERLAY_H
