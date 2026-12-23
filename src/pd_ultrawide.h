#pragma once
// Ultrawide pictures (issue #47; ULTRAWIDE-NOTES.md): 21:9 and 32:9 drawn at their own width.
//
// The game is told its screen is 640 x k units wide instead of 640 (k = ScaleX16() / 16: 21/16 at
// 21:9, 2 at 32:9), so its 3D views get a wider field of view with the same vertical view (Hor+)
// and its HUD reaches the screen edges, while menus stay centred. The guest still draws a
// 1280 x 720 (or 1920 x 1080) frame; Plume renders it k times wider (x Render Scale), so the
// picture has its own resolution and nothing is stretched. Plume only; fixed for the run when the
// game starts (pd_aspect_ratio "21:9" / "32:9"), like Render Scale.
#include <cstdint>

namespace pd::uw {

// Reads pd_aspect_ratio once, before the GPU starts (PerfectDarkApp::OnPreSetup). Ultrawide needs
// the native renderer (gpu_native); with the Classic renderer the run stays 16:9.
void InitAtStart();

// 16 = no widening (16:9 or 4:3), 21 = 21:9, 32 = 32:9. Fixed for the run.
int ScaleX16();
inline bool Active() { return ScaleX16() != 16; }
inline float ScaleX() { return float(ScaleX16()) / 16.0f; }

// The game's screen width in its own 2D units (640 at 16:9, 840 at 21:9, 1280 at 32:9).
inline int UnitsWidth() { return 640 * ScaleX16() / 16; }

// The shown picture's width over its height (16/9 x ScaleX()).
inline float FrameAspect() { return (16.0f / 9.0f) * ScaleX(); }

// Rectangle commands' x per unit (the display list's fill and texture rectangles): quarter units
// (10.2 fixed point in 12 bits, so up to 1023 units), or half units at 32:9 so its 1280-unit screen
// fits (pd_ultrawide.cpp; the interpreter's rect matrix then reads them as before). Anything that
// writes a rectangle command itself encodes x times this.
inline int RectXPerUnit() { return ScaleX16() == 32 ? 2 : 4; }

// The game-side changes (pd_ultrawide.cpp): applied once, when the guest image is loaded (the
// constants and the vi row stay set for the run). No-op when !Active().
void ApplyGameSide(uint8_t* base);

// Narrow frames (the start-up logos, the Product Identification screen; ULTRAWIDE-NOTES.md "Narrow
// frames"): the game sets its own 640-unit screen for them each frame, so their stock layout would
// land at the left of the wide screen. The units to move such a frame's x by so it sits in the middle
// ((W - 640) / 2, the rest of the screen black: the 16:9 picture pillarboxed), or 0 for a frame on the
// wide screen or when !Active(). For the frame being built now: game thread only (the display-list
// encoders), read from the vi being built.
int NarrowShift();

// Plume could not start (pd_native_gpu.cpp ensure_device): the Classic renderer draws the game's
// 16:9 frame, so the game side is put back as it was and the run is 16:9.
void PlumeFailed();

}  // namespace pd::uw
