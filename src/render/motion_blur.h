#pragma once
#include <d3d9.h>

// Stage 2 fix (flag render.no_motion_blur, default on; BUG-002).
// The game blurs characters along the camera's motion: its shaders get the
// previous frame's camera as the constant `prevView` (c64..c66). With the
// headset the game draws alternate eyes, so "previous frame" is the other eye
// and every character gets a sideways smear. Motion blur is unwanted in VR,
// so while the tabletop view is on, a prevView upload that equals last frame's
// main camera view is replaced with this frame's view (zero camera motion).
// Owns the SetVertexShaderConstantF hook; recon taps it through OnVSConstants.
namespace lhpvr::motion_blur {

void Install(IDirect3DDevice9* device);  // once, from CreateDevice

// From the camera hook: the main scene camera's view matrix (row-major, as
// BuildView wrote it) for the frame being drawn.
void NoteMainView(const float view[16]);
void OnPresent();  // frame boundary: this frame's view becomes "previous"

// Called for every constant upload (before the fix is applied), for recon.
using Tap = void (*)(UINT start, const float* data, UINT count);
void SetTap(Tap tap);

}  // namespace lhpvr::motion_blur
