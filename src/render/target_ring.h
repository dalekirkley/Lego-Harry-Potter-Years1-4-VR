#pragma once
#include <d3d9.h>

// BUG-018 fix (flag render.target_ring_depth, default on).
// The game draws its spell-target rings (a big one and a small one that shrinks as
// it locks on) in the HUD layer: after the 3D world is finished it clears the depth
// buffer and draws flat spinning squares 0.92..0.99 in front of the camera, where
// they cover the target on a flat screen. In the headset both eyes' rings sit at
// one point about 1 unit away while the target is 2..6 away, so the ring floats.
// In headset frames, a HUD-layer flat square (2 triangles) of ring size that has
// spun steadily for 6 frames is followed as a ring (the level-start counters do not
// spin; a square that stops turning is dropped). Its line of sight is rebuilt the
// way the game made it (D-044): the game finds the target's screen spot with the
// previous frame's camera (the other eye, headset lens) and draws the ring at that
// spot in front of its own camera through its own narrower lens; undoing that gives
// the line from the previous eye through the target, whatever the head does. The
// depth on that line is measured on the GPU: just before the HUD-layer clear, small
// invisible squares along it are depth-tested against the scene with occlusion
// queries; the first hidden one is the visible surface, scenery included. That draw is then moved to that distance on the line, enlarged to cover
// the same angle and turned to face the eye, so both eyes see it on the target. The distance glides (~30 ms)
// and is held through short gaps; with no measurement yet, a world object on the
// line is used, else the ring is left as the game drew it.
namespace lhpvr::target_ring {

// Once, from CreateDevice, after recon and the HUD panel. Hooks Clear unless recon
// owns it (recon then calls NoteClear), and DrawIndexedPrimitive unless the HUD
// panel or recon owns it (they then call Before/AfterIndexedDraw around each draw).
void Install(IDirect3DDevice9* device, bool reconInstalled, bool drawHookedElsewhere);
void NoteClear(IDirect3DDevice9* d, DWORD rects, DWORD flags);
void BeforeIndexedDraw(IDirect3DDevice9* device, UINT primitives);
void AfterIndexedDraw(IDirect3DDevice9* device);

// From motion_blur's SetVertexShaderConstantF hook (notes the camera, the 3D pass's
// objects and ring-like matrices; returns the data unchanged).
const float* OnUpload(UINT start, const float* data, UINT count);

void OnPresent();  // frame boundary
void DebugBurst();
bool DebugOn();  // dev.ring_log on (or a snapshot was just taken)
void NoteHudDraw(const char* kind, unsigned prims, int route);  // dev.ring_log: one line per HUD-layer draw  // log every ring of the next 12 frames (called with each snapshot)

}  // namespace lhpvr::target_ring
