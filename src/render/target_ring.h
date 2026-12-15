#pragma once
#include <d3d9.h>

// BUG-018 fix (flag render.target_ring_depth, default on).
// The game draws its spell-target ring (and similar markers) in the HUD layer:
// after the 3D world is finished it clears the depth buffer and draws a flat
// ring about 0.9 game units in front of the camera, where it covers the target
// on a flat screen. In the headset the two eyes' rings meet far in front of the
// target (frame dumps 2026-12-14: they cross ~1.2 from the camera, the target
// is 2.45 away), so it floats near your face.
// In headset frames, a world matrix uploaded in the HUD layer at the ring's
// distance (0.905..0.926 in front of the camera) and then used for a flat square
// (2 triangles) is replaced, for that draw only: the ring goes on one line of
// sight shared by both eyes (from between the eyes through between their rings),
// at the distance of the world object on that line (within 3 degrees), enlarged
// so it covers the same angle. The objects are this frame's own world-matrix
// positions from the 3D pass. The distance glides (~30 ms) and is held while the
// ring stays up; until an object is found it is left as the game drew it.
namespace lhpvr::target_ring {

// Once, from CreateDevice, after recon and the HUD panel. Hooks Clear unless recon
// owns it (recon then calls NoteClear), and DrawIndexedPrimitive unless the HUD
// panel or recon owns it (they then call Before/AfterIndexedDraw around each draw).
void Install(IDirect3DDevice9* device, bool reconInstalled, bool drawHookedElsewhere);
void NoteClear(DWORD rects, DWORD flags);
void BeforeIndexedDraw(IDirect3DDevice9* device, UINT primitives);
void AfterIndexedDraw(IDirect3DDevice9* device);

// From motion_blur's SetVertexShaderConstantF hook (notes the camera, the 3D pass's
// objects and ring-like matrices; returns the data unchanged).
const float* OnUpload(UINT start, const float* data, UINT count);

void OnPresent();  // frame boundary

}  // namespace lhpvr::target_ring
